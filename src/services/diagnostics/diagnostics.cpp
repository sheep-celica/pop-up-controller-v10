#include "services/diagnostics/diagnostics.h"
#include "services/diagnostics/event_buffer.h"
#include "config.h"
#include <Preferences.h>
#include "services/inputs/light_switch_service.h"
#include "services/inputs/logic/rh_button.h"
#include "services/inputs/logic/lh_button.h"
#include "services/inputs/logic/bh_button.h"
#include "services/inputs/logic/toggle_button.h"
#include "services/inputs/logic/sleepy_eye_button.h"
#include "services/inputs/logic/debug_button.h"
#include "services/inputs/logic/light_switch_up.h"
#include "services/inputs/logic/light_switch_hold.h"
#include "services/inputs/logic/remote_input_1.h"
#include "services/inputs/logic/remote_input_2.h"
#include "services/inputs/logic/remote_input_3.h"
#include "services/inputs/logic/remote_input_4.h"
#include "services/io/io_expanders.h"
#include "services/io/remote_module.h"
#include "services/io/leds.h"
#include "services/logging/logging.h"
#include "services/logging/error_code.h"
#include "services/pop_up_control/pop_up_control.h"
#include "services/wifi/wifi_service.h"

namespace {
    using namespace config::utilities::diagnostics;
    Input* const inputs[] = {
        &rh_button, &lh_button, &bh_button, &toggle_button, &sleepy_eye_button, &debug_button,
        &light_switch_up, &light_switch_hold, &remote_input_1, &remote_input_2, &remote_input_3, &remote_input_4
    };
    constexpr unsigned N = sizeof(inputs) / sizeof(*inputs);
    constexpr unsigned Light = 2*N, Radio = Light+1, Expander = Radio+1;
    constexpr unsigned PairRaw = Expander+1, Pair = PairRaw+1, Motor = Pair+1;
    constexpr unsigned Fault = Motor+10, Channels = Fault+5;
    const char* const names[] = {
        "RH_BUTTON","LH_BUTTON","BH_BUTTON","TOGGLE","SLEEPY_BUTTON","DEBUG","UP","HOLD",
        "REMOTE_1","REMOTE_2","REMOTE_3","REMOTE_4","LIGHT_SWITCH","RADIO","EXPANDER","PAIR_RAW","PAIR",
        "RH_TARGET","LH_TARGET","RH_POSITION","LH_POSITION","RH_DRIVE","LH_DRIVE",
        "RH_SLEEPY","LH_SLEEPY","RH_DISABLED","LH_DISABLED",
        "RH_MOTOR_FAULT","LH_MOTOR_FAULT","RH_SENSE_FAULT","LH_SENSE_FAULT","ILLUMINATION_FAULT"
    };
    static_assert(sizeof(names)/sizeof(*names) == Channels-N, "Missing channel name");

    // Boards without a portal cannot start recordings.
    EventBuffer<config::features::HAS_WIFI ? MAX_EVENTS : 1, Channels> buffer;
    RecorderStatus status{};
    uint32_t ended, rh_timeout, lh_timeout, rh_filter, lh_filter;
    char identity[40];
    bool pending_start, pending_stop, reading;
    portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
    struct Guard {
        Guard() { portENTER_CRITICAL(&mux); }
        ~Guard() { portEXIT_CRITICAL(&mux); }
    };

    void observe(uint8_t source, uint8_t value) {
        if (!config::features::HAS_WIFI) return;
        Guard lock;
        const auto& current = buffer.signals[source];
        if (current.known && current.value == value) return;
        unsigned before = buffer.count;
        buffer.observe(source, value, millis());
        if (buffer.count != before && buffer.events[before].kind == EventKind::Change) {
            if (source <= Light || source == Pair || source == PairRaw) ++status.inputs;
            if (source >= Motor && source < Fault) ++status.motors;
        }
    }

    void mark(EventKind kind, uint8_t value) {
        if (!config::features::HAS_WIFI) return;
        Guard lock;
        unsigned before = buffer.count;
        buffer.mark(kind, value, millis());
        if (buffer.count != before && kind == EventKind::Press) ++status.inputs;
    }

    const char* label(unsigned channel, uint8_t value) {
        if (channel == Light) return value == 0 ? "HEAD" : value == 1 ? "HOLD" : "OFF";
        if (channel >= Motor && channel < Motor+4) return pop_up_state_name(static_cast<PopUpState>(value));
        if (channel == Motor+4 || channel == Motor+5) return value == 0 ? "COAST" : value == 1 ? "RUN" : "BRAKE";
        return value ? "1" : "0";
    }
}

void diagnostic_motor(PopUpId side, MotorSignal signal, uint8_t value) {
    observe(Motor + 2*static_cast<unsigned>(signal) + (side == PopUpId::LH), value);
}
void diagnostic_pair(bool raw, bool stable) {
    observe(PairRaw, raw);
    observe(Pair, stable);
}
void diagnostic_fault(uint8_t signal, bool active) { observe(Fault + signal, active); }
void diagnostic_error(uint8_t code) { mark(EventKind::Error, code); }
void diagnostic_remote(uint8_t button) { mark(EventKind::Press, button); }
void diagnostic_wink(PopUpId side) { mark(EventKind::Wink, side == PopUpId::LH); }

RecorderStatus diagnostics_status() {
    Guard lock;
    return status;
}

bool diagnostics_request(bool start) {
    Guard lock;
    if (!config::features::HAS_WIFI || reading || pending_start || pending_stop || start == status.active) return false;
    pending_start = start;
    pending_stop = !start;
    return true;
}

bool diagnostics_hold_wifi() {
    Guard lock;
    return pending_start || status.active || status.grace_ms || reading;
}

void diagnostics_update() {
    if (!config::features::HAS_WIFI) return;
    // All registered inputs have just been sampled. Do not read the pins again.
    for (unsigned i = 0; i < N; ++i) {
        if (!inputs[i]->has_sample()) continue;
        observe(i, inputs[i]->raw_high());
        observe(N+i, inputs[i]->is_high());
    }
    observe(Light, static_cast<uint8_t>(get_light_switch_state()));
    observe(Radio, is_remote_module_connected());
    observe(Expander, is_external_expander_connected());

    bool starting;
    {
        Guard lock;
        starting = pending_start;
    }
    if (starting) {
        rh_timeout = RH_POP_UP.get_timeout_ms();
        lh_timeout = LH_POP_UP.get_timeout_ms();
        rh_filter = RH_POP_UP.get_min_state_persist_ms();
        lh_filter = LH_POP_UP.get_min_state_persist_ms();
        strlcpy(identity, get_wifi_service_status().unique_id, sizeof(identity));
    }

    bool override_light = false, on = false;
    {
        Guard lock;
        const uint32_t now = millis();
        if (starting) {
            pending_start = false;
            const uint32_t id = status.id + 1;
            status = {};
            status.id = id;
            status.active = true;
            buffer.start(now, RECORD_MS);
        }
        if (status.active) {
            status.duration = now - buffer.started;
            if (pending_stop || status.duration >= RECORD_MS) {
                status.stopped = status.duration < RECORD_MS;
                status.duration = buffer.finish(now);
                pending_stop = status.active = false;
                status.complete = true;
                ended = now;
                status.grace_ms = GRACE_MS;
            }
            status.count = buffer.count;
            status.dropped = buffer.dropped;
        }
        if (status.active) {
            override_light = true;
            on = (status.duration / BLINK_MS) % 2 == 0;
        } else if (status.grace_ms) {
            const uint32_t age = now - ended;
            status.grace_ms = age < GRACE_MS ? GRACE_MS - age : 0;
            override_light = age < FEEDBACK_MS;
            const unsigned pulse = (age % (2*BLINK_MS)) / FLASH_MS;
            on = !status.dropped || (pulse < 8 && pulse % 2 == 0);
        }
    }
    set_diagnostic_illumination_override(override_light, on);
}

bool diagnostics_acquire(RecorderStatus& result) {
    Guard lock;
    if (!status.complete || pending_start || reading) return false;
    reading = true;
    result = status;
    return true;
}

void diagnostics_release() {
    Guard lock;
    reading = false;
}

bool diagnostics_clear() {
    Guard lock;
    if (status.active || pending_start || reading) return false;
    const uint32_t id = status.id;
    status = {};
    status.id = id;
    return true;
}

// Shipment finalization must still remove test data from older firmware.
bool diagnostics_clear_legacy() {
    Preferences prefs;
    if (!prefs.begin(config::utilities::diagnostics::NAMESPACE, false)) return false;
    return prefs.clear();
}

void diagnostics_csv(unsigned line, char* out, size_t size) {
    if (!line) {
        strlcpy(out, "sequence,time_ms,category,source,previous_value,new_value,previous_duration_ms", size);
        return;
    }
    // Retain a rectangular CSV. Metadata rows have no sequence or timestamp.
    if (line > buffer.count) {
        struct Field { const char* key; const char* text; uint32_t number; };
        const Field fields[] = {
            {"recording_id", nullptr, status.id}, {"controller", identity, 0},
            {"board", config::board::ID, 0}, {"firmware", get_current_build_version(), 0},
            {"start_uptime_ms", nullptr, buffer.started}, {"duration_ms", nullptr, status.duration},
            {"reason", status.stopped ? "stopped" : "elapsed", 0}, {"events", nullptr, status.count},
            {"dropped", nullptr, status.dropped}, {"rh_timeout_ms", nullptr, rh_timeout},
            {"lh_timeout_ms", nullptr, lh_timeout}, {"rh_filter_ms", nullptr, rh_filter},
            {"lh_filter_ms", nullptr, lh_filter}
        };
        static_assert(sizeof(fields)/sizeof(*fields) == DIAGNOSTIC_METADATA_ROWS, "Metadata row count");
        const auto& field = fields[line - buffer.count - 1];
        if (field.text) snprintf(out, size, ",,METADATA,%s,,%s,", field.key, field.text);
        else snprintf(out, size, ",,METADATA,%s,,%u,", field.key, unsigned(field.number));
        return;
    }
    const auto& e = buffer.events[line-1];
    const unsigned c = e.source;
    const char* source = names[c < N ? c : c-N];
    const char* category = c < N ? "RAW" : c < Light ? "INPUT" : c < Motor ? "STATE" : c < Fault ? "MOTOR" : "FAULT";
    const char* next = label(c, e.after);
    const char* previous = "";
    char duration[16]{};
    char snapshot[32];
    switch (e.kind) {
        case EventKind::Change:
            previous = label(c, e.before);
            snprintf(duration, sizeof(duration), "%lu", (unsigned long)e.previous_ms);
            break;
        case EventKind::Initial:
        case EventKind::Final:
            snprintf(snapshot, sizeof(snapshot), "%s_%s", e.kind == EventKind::Initial ? "INITIAL" : "FINAL", category);
            category = snapshot;
            break;
        case EventKind::Press: category = "PRESS"; source = names[7+e.after]; next = "PRESSED"; break;
        case EventKind::Wink: category = "REQUEST"; source = e.after ? "LH" : "RH"; next = "WINK"; break;
        case EventKind::Error: category = "ERROR"; source = "CONTROLLER"; next = error_code_to_string(static_cast<ErrorCode>(e.after)); break;
    }
    snprintf(out, size, "%u,%u,%s,%s,%s,%s,%s",
        line, unsigned(e.ms), category, source, previous, next, duration);
}

void diagnostics_print() {
    RecorderStatus result;
    if (!diagnostics_acquire(result)) { LOG("No completed recording available or recorder busy."); return; }
    char line[384];
    for (unsigned i = 0; i <= result.count + DIAGNOSTIC_METADATA_ROWS; ++i) {
        diagnostics_csv(i, line, sizeof(line));
        Serial.println(line);
    }
    diagnostics_release();
}
