#pragma once
#include <cstdint>

enum class EventKind : uint8_t { Initial, Change, Final, Press, Wink, Error };

struct DiagnosticEvent {
    uint32_t ms, previous_ms;
    EventKind kind;
    uint8_t source, before, after;
};

// Only the control loop writes events. Keep tracking state between recordings
// so the first transition can include time spent in the state before Start.
template<unsigned Capacity, unsigned Channels>
struct EventBuffer {
    struct Signal {
        uint32_t since;
        uint8_t value;
        bool known;
    };
    Signal signals[Channels]{};
    DiagnosticEvent events[Capacity];
    uint32_t started = 0, dropped = 0, limit = 0;
    unsigned count = 0;
    bool running = false;

    // Freeze the final values at the deadline, even when the loop finishes late.
    void check_deadline(uint32_t now) {
        if (running && now - started >= limit) finish(now);
    }

    void append(DiagnosticEvent event) {
        if (count < Capacity) events[count++] = event;
        else ++dropped;
    }

    void snapshot(EventKind kind, uint32_t elapsed) {
        for (uint8_t i = 0; i < Channels; ++i) {
            if (signals[i].known) append({elapsed, 0, kind, i, 0, signals[i].value});
        }
    }

    void start(uint32_t now, uint32_t duration) {
        started = now;
        limit = duration;
        count = dropped = 0;
        running = true;
        snapshot(EventKind::Initial, 0);
    }

    void observe(uint8_t source, uint8_t value, uint32_t now) {
        auto& s = signals[source];
        if (s.known && value == s.value) return;
        check_deadline(now);
        if (running) {
            append({now - started, now - s.since, s.known ? EventKind::Change : EventKind::Initial,
                    source, s.value, value});
        }
        s = {now, value, true};
    }

    void mark(EventKind kind, uint8_t value, uint32_t now) {
        if (running && now - started < limit) append({now - started, 0, kind, 0, 0, value});
    }

    uint32_t finish(uint32_t now) {
        if (!running) return limit;
        running = false;
        const uint32_t elapsed = now - started < limit ? now - started : limit;
        snapshot(EventKind::Final, elapsed);
        return elapsed;
    }
};
