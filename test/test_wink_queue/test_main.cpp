#include <unity.h>
#include "helpers/wink_queue.h"

void setUp() {}
void tearDown() {}

void test_rh_then_both_twice_during_both_wink()
{
    WinkQueue rh, lh;
    TEST_ASSERT_TRUE(rh.enqueue());
    // Each BOTH press requests both sides, even if RH is full.
    for (int i = 0; i < 2; ++i) {
        rh.enqueue();
        lh.enqueue();
    }
    for (int i = 0; i < 2; ++i) {
        TEST_ASSERT_TRUE(rh.take());
        TEST_ASSERT_TRUE(lh.take());
    }
    TEST_ASSERT_FALSE(rh.take());
    TEST_ASSERT_FALSE(lh.take());
}

void test_capacity_reopens_after_completion()
{
    WinkQueue queue;
    TEST_ASSERT_TRUE(queue.enqueue());
    TEST_ASSERT_TRUE(queue.enqueue());
    TEST_ASSERT_FALSE(queue.enqueue());
    TEST_ASSERT_TRUE(queue.take());
    TEST_ASSERT_TRUE(queue.enqueue());
    TEST_ASSERT_FALSE(queue.enqueue());
}

void test_cancel_is_per_side()
{
    WinkQueue rh, lh;
    rh.enqueue();
    rh.enqueue();
    lh.enqueue();
    rh.clear();
    TEST_ASSERT_FALSE(rh.take());
    TEST_ASSERT_TRUE(lh.take());
    TEST_ASSERT_FALSE(lh.take());
}

void test_settings_round_trip_and_capacity()
{
    for (uint8_t limit = 0; limit <= 5; ++limit) {
        for (int enabled = 0; enabled <= 1; ++enabled) {
            WinkQueueSettings settings;
            settings.enabled = enabled;
            settings.maximum = limit;
            const auto restored = WinkQueueSettings::decode(settings.encode());
            TEST_ASSERT_EQUAL(enabled, restored.enabled);
            TEST_ASSERT_EQUAL(limit, restored.maximum);
            WinkQueue queue;
            queue.configure(restored);
            for (int i = 0; i < 6; ++i)
                TEST_ASSERT_EQUAL(enabled && i < limit, queue.enqueue());
        }
    }
    const auto fallback = WinkQueueSettings::decode(0xff);
    TEST_ASSERT_TRUE(fallback.enabled);
    TEST_ASSERT_EQUAL(2, fallback.maximum);
}

void test_lowering_limit_and_disabling_drop_pending_winks()
{
    WinkQueue queue;
    WinkQueueSettings settings;
    queue.enqueue();
    queue.enqueue();
    settings.maximum = 1;
    queue.configure(settings);
    TEST_ASSERT_EQUAL(1, queue.pending());
    TEST_ASSERT_FALSE(queue.enqueue());
    settings.enabled = false;
    queue.configure(settings);
    TEST_ASSERT_FALSE(queue.take());
    TEST_ASSERT_FALSE(queue.enqueue());
    settings.enabled = true;
    queue.configure(settings);
    TEST_ASSERT_FALSE(queue.take());
    TEST_ASSERT_TRUE(queue.enqueue());
}

int main(int, char**)
{
    UNITY_BEGIN();
    RUN_TEST(test_settings_round_trip_and_capacity);
    RUN_TEST(test_lowering_limit_and_disabling_drop_pending_winks);
    RUN_TEST(test_rh_then_both_twice_during_both_wink);
    RUN_TEST(test_capacity_reopens_after_completion);
    RUN_TEST(test_cancel_is_per_side);
    return UNITY_END();
}
