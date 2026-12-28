#include <unity.h>
#include "config.h"
#include "services/inputs/types/knob_thresholds.h"

using config::shipment_test::REMOTE_WAKE_US;
#include "services/inputs/shipment_checks.h"

void setUp() {}
void tearDown() {}

namespace {
    ShipmentChecks s;
    uint32_t now;

    void hold(uint16_t inputs, bool wake, uint8_t knob = 0, unsigned duration = 100)
    {
        s.sample(++now, inputs, wake, knob, 100, 200);
        now += duration;
        s.sample(now, inputs, wake, knob, 100, 200);
    }

    void prepare()
    {
        s = ShipmentChecks{};
        hold(1, false);
        hold(2, true);
        hold(4, true);
        hold(1, false);
        TEST_ASSERT_TRUE(s.ready);
    }
}

void light_gate_and_stuck_wake()
{
    s = ShipmentChecks{};
    hold(1, true);
    hold(2, true);
    hold(4, true);
    hold(1, true);
    TEST_ASSERT_FALSE(s.ready);
    TEST_ASSERT_EQUAL(0, s.wake);
    hold(1, false);
    hold(2, false);
    hold(4, true);
    hold(1, false);
    hold(9, true);
    TEST_ASSERT_EQUAL(7, s.detected);
    TEST_ASSERT_EQUAL(4, s.wake);
}

void buttons_require_release_and_allow_retry()
{
    prepare();
    hold(9, false);
    TEST_ASSERT_EQUAL(15, s.detected);
    TEST_ASSERT_EQUAL(6, s.wake);
    hold(17, true);
    hold(25, true);
    TEST_ASSERT_EQUAL(15, s.detected);
    hold(1, false);
    hold(9, true);
    TEST_ASSERT_EQUAL(14, s.wake);
    hold(2, true);
    TEST_ASSERT_FALSE(s.ready);
}

void remote_wake_at_decode()
{
    prepare();
    hold(1, true, 0, 250);
    s.paired(0, true, 0, REMOTE_WAKE_US);
    s.paired(5, true, 0, REMOTE_WAKE_US);
    s.paired(4, false, 0, REMOTE_WAKE_US);
    TEST_ASSERT_EQUAL(0x807, s.detected);
    TEST_ASSERT_EQUAL(6, s.wake);
    for (int i = 1; i <= 4; ++i) s.paired(i, true, 0, REMOTE_WAKE_US);
    TEST_ASSERT_EQUAL(0xf06, s.wake);
    prepare();
    hold(4, true);
    s.paired(2, true, 0, REMOTE_WAKE_US);
    TEST_ASSERT_EQUAL(7, s.detected);
}

void remote_pulse_window()
{
    prepare();
    s.pending_wake = true;
    s.wake_us = 1139726;
    s.paired(1, false, 1261977, REMOTE_WAKE_US);
    s.paired(2, false, 1262000, REMOTE_WAKE_US);
    TEST_ASSERT_EQUAL(0x106, s.wake);
    TEST_ASSERT_EQUAL(0x307, s.detected);

    s.pending_wake = true;
    s.wake_us = 989831;
    s.paired(3, false, 2460133, REMOTE_WAKE_US);
    TEST_ASSERT_EQUAL(0x106, s.wake);

    s.pending_wake = true;
    s.wake_us = UINT32_MAX - 99;
    s.paired(4, false, REMOTE_WAKE_US - 100, REMOTE_WAKE_US);
    TEST_ASSERT_EQUAL(0x906, s.wake);
}

void remote_pulse_cleared_by_local_input_and_restart()
{
    prepare();
    s.pending_wake = true;
    hold(9, false);
    hold(1, false);
    s.paired(1, false, 202000, REMOTE_WAKE_US);
    TEST_ASSERT_EQUAL(6, s.wake);
    s.pending_wake = true;
    prepare();
    TEST_ASSERT_FALSE(s.pending_wake);
}

void knob_ranges()
{
    using namespace config::sleepy_knob;
    const int ranges[][2] = {{4095,4095}, {1883,1890}, {1231,1238}, {913,922},
                             {724,731}, {596,606}, {499,515}};
    for (int i = 0; i < 7; ++i)
        for (int raw = ranges[i][0]; raw <= ranges[i][1]; ++raw)
            TEST_ASSERT_EQUAL(i, classify_knob(raw, S3_THRESHOLDS));
    for (int i = 0; i < 6; ++i) {
        TEST_ASSERT_EQUAL(i, classify_knob(S3_THRESHOLDS[i] + 1, S3_THRESHOLDS));
        TEST_ASSERT_EQUAL(i + 1, classify_knob(S3_THRESHOLDS[i], S3_THRESHOLDS));
    }
    TEST_ASSERT_EQUAL(4, classify_knob(599, CLASSIC_THRESHOLDS));
    TEST_ASSERT_EQUAL(5, classify_knob(507, CLASSIC_THRESHOLDS));
}

void stable_knob_only()
{
    prepare();
    hold(1, false, 5, 199);
    TEST_ASSERT_EQUAL(0, s.positions);
    for (int i = 0; i < 7; ++i) hold(1, false, i, 200);
    TEST_ASSERT_EQUAL(127, s.positions);
}

int main(int, char**)
{
    UNITY_BEGIN();
    RUN_TEST(light_gate_and_stuck_wake);
    RUN_TEST(buttons_require_release_and_allow_retry);
    RUN_TEST(remote_wake_at_decode);
    RUN_TEST(remote_pulse_window);
    RUN_TEST(remote_pulse_cleared_by_local_input_and_restart);
    RUN_TEST(knob_ranges);
    RUN_TEST(stable_knob_only);
    return UNITY_END();
}
