#pragma once

#include <cstdint>

inline uint8_t classify_knob(int raw, const int (&thresholds)[6])
{
    uint8_t position = 0;
    for (int threshold : thresholds) {
        if (raw > threshold) break;
        ++position;
    }
    return position;
}
