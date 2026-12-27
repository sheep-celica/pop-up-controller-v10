#include <unity.h>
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
    s.paired(0, true);
    s.paired(5, true);
    s.paired(4, false);
    TEST_ASSERT_EQUAL(0x807, s.detected);
    TEST_ASSERT_EQUAL(6, s.wake);
    for (int i = 1; i <= 4; ++i) s.paired(i, true);
    TEST_ASSERT_EQUAL(0xf06, s.wake);
    prepare();
    hold(4, true);
    s.paired(2, true);
    TEST_ASSERT_EQUAL(7, s.detected);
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
    RUN_TEST(stable_knob_only);
    return UNITY_END();
}
