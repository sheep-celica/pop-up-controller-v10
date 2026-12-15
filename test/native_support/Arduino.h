#pragma once
#include <cstdint>
#include <cstdlib>
#include <cstring>

inline uint32_t& test_clock() { static uint32_t now; return now; }
inline uint32_t millis() { return test_clock(); }
struct TestSerial {
    void println(const char*) {}
    void printf(const char*, ...) {}
};
static TestSerial Serial;
inline void log_message(const char*, ...) {}
