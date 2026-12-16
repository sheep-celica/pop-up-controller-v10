#include "services/commands/command_definitions.h"

#include <cerrno>
#include <cstdlib>

#include "config.h"
#include "services/adjustments/adjustments.h"
#include "services/logging/logging.h"

namespace {
    char* next_token(char*& cursor)
    {
        if (!cursor) return nullptr;
        while (*cursor == ' ' || *cursor == '\t') ++cursor;
        if (*cursor == '\0') return nullptr;
        char* token = cursor;
        while (*cursor && *cursor != ' ' && *cursor != '\t') ++cursor;
        if (*cursor) *cursor++ = '\0';
        return token;
    }

    bool parse_integer(const char* token, long& value)
    {
        if (!token) return false;
        errno = 0;
        char* end = nullptr;
        value = strtol(token, &end, 10);
        return errno == 0 && end != token && *end == '\0';
    }

    void print_adjustments()
    {
        const AdjustmentsConfiguration value = get_adjustments_configuration();
        LOG("ADJUSTMENTS brightness_percent=%u rh_offset_ms=%d lh_offset_ms=%d",
            static_cast<unsigned>(value.illumination_brightness_percent),
            static_cast<int>(value.rh_sleepy_eye_offset_ms),
            static_cast<int>(value.lh_sleepy_eye_offset_ms));
    }

    void handle_print_adjustments(char* remaining_args)
    {
        char* cursor = remaining_args;
        if (next_token(cursor)) {
            LOG("printAdjustments rejected: this command takes no arguments.");
            LOG("Usage: printAdjustments");
            return;
        }
        print_adjustments();
    }

    void handle_write_adjustments(char* remaining_args)
    {
        char* cursor = remaining_args;
        char* brightness_token = next_token(cursor);
        char* rh_token = next_token(cursor);
        char* lh_token = next_token(cursor);
        char* extra_token = next_token(cursor);
        long brightness = 0;
        long rh_offset = 0;
        long lh_offset = 0;
        if (extra_token || !parse_integer(brightness_token, brightness) ||
            !parse_integer(rh_token, rh_offset) || !parse_integer(lh_token, lh_offset) ||
            brightness < 0 || brightness > 100 ||
            rh_offset < -config::pop_up::SLEEPY_EYE_OFFSET_MAX_MS || rh_offset > config::pop_up::SLEEPY_EYE_OFFSET_MAX_MS ||
            lh_offset < -config::pop_up::SLEEPY_EYE_OFFSET_MAX_MS || lh_offset > config::pop_up::SLEEPY_EYE_OFFSET_MAX_MS) {
            LOG("writeAdjustments rejected: brightness must be 0-100 and offsets must be -50 to 50.");
            LOG("Usage: writeAdjustments <brightness_percent> <rh_offset_ms> <lh_offset_ms>");
            return;
        }
        const AdjustmentsConfiguration value{
            static_cast<uint8_t>(brightness),
            static_cast<int16_t>(rh_offset),
            static_cast<int16_t>(lh_offset),
            get_adjustments_configuration().led_software,
            get_adjustments_configuration().rh_software,
        };
        if (!save_adjustments_configuration(value)) {
            LOG("writeAdjustments failed: could not persist configuration to NVS.");
            return;
        }
        print_adjustments();
    }
}

extern const CommandDefinition kPrintAdjustmentsCommandDefinition = {
    "printAdjustments", "printAdjustments", handle_print_adjustments
};

extern const CommandDefinition kWriteAdjustmentsCommandDefinition = {
    "writeAdjustments",
    "writeAdjustments <brightness_percent> <rh_offset_ms> <lh_offset_ms>",
    handle_write_adjustments
};
