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

int main(int, char**)
{
    UNITY_BEGIN();
    RUN_TEST(test_usb_start_and_noisy_rise);
    RUN_TEST(test_rearm_only_after_sustained_power_loss);
    return UNITY_END();
}
