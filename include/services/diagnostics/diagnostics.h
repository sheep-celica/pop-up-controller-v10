#pragma once
#include "types/pop_up_id.h"
#include <cstddef>

enum class MotorSignal : uint8_t { Target, Position, Drive, Sleepy, Disabled };
void diagnostic_motor(PopUpId side, MotorSignal signal, uint8_t value);
void diagnostic_pair(bool raw, bool stable);
void diagnostic_fault(uint8_t signal, bool active);
void diagnostic_error(uint8_t code);
void diagnostic_remote(uint8_t button);
void diagnostic_wink(PopUpId side);

struct RecorderStatus {
    bool active, complete, stopped;
    uint32_t id, duration, count, dropped, inputs, motors, grace_ms;
};
RecorderStatus diagnostics_status();
bool diagnostics_request(bool start);
bool diagnostics_hold_wifi();
void diagnostics_update();
void diagnostics_print();
bool diagnostics_clear();
bool diagnostics_clear_legacy();

// Pin the completed recording while streaming it from the portal task.
bool diagnostics_acquire(RecorderStatus& status);
void diagnostics_release();
constexpr unsigned DIAGNOSTIC_METADATA_ROWS = 13;
void diagnostics_csv(unsigned line, char* out, size_t size);
