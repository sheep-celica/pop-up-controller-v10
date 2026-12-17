#include <unity.h>
#include "services/io/bench_driver_power.h"

void setUp() {}
void tearDown() {}

void test_usb_start_and_noisy_rise()
{
    BenchDriverPower power;
    TEST_ASSERT_FALSE(power.sample(0));
    TEST_ASSERT_FALSE(power.sample(12));
    TEST_ASSERT_FALSE(power.sample(6));
    TEST_ASSERT_FALSE(power.sample(12));
    TEST_ASSERT_FALSE(power.ready());
    TEST_ASSERT_TRUE(power.sample(12));
    TEST_ASSERT_TRUE(power.ready());
}

void test_rearm_only_after_sustained_power_loss()
{
    BenchDriverPower power;
    power.sample(12);
    TEST_ASSERT_TRUE(power.sample(12));
    TEST_ASSERT_FALSE(power.sample(12));
    TEST_ASSERT_FALSE(power.sample(6));
    TEST_ASSERT_FALSE(power.sample(0));
    TEST_ASSERT_FALSE(power.ready());
    TEST_ASSERT_FALSE(power.sample(12));
    TEST_ASSERT_TRUE(power.ready());
    TEST_ASSERT_FALSE(power.sample(0));
    TEST_ASSERT_FALSE(power.sample(0));
    TEST_ASSERT_FALSE(power.sample(12));
    TEST_ASSERT_FALSE(power.ready());
    TEST_ASSERT_TRUE(power.sample(12));
}

void test_usb_driver_fault_does_not_accumulate_unpowered_time()
{
    uint32_t since = 388;
    TEST_ASSERT_TRUE(defer_driver_fault(true, 2.536f, since));
    TEST_ASSERT_EQUAL_UINT32(0, since);
    since = 800;
    TEST_ASSERT_FALSE(defer_driver_fault(true, 12.0f, since));
    TEST_ASSERT_FALSE(defer_driver_fault(true, config::motors::drv8243::BENCH_POWER_OFF_V, since));
    TEST_ASSERT_FALSE(defer_driver_fault(false, 2.536f, since));
    TEST_ASSERT_EQUAL_UINT32(800, since);
}

int main(int, char**)
{
    UNITY_BEGIN();
    RUN_TEST(test_usb_driver_fault_does_not_accumulate_unpowered_time);
    RUN_TEST(test_usb_start_and_noisy_rise);
    RUN_TEST(test_rearm_only_after_sustained_power_loss);
    return UNITY_END();
}
