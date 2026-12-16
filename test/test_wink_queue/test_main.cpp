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

int main(int, char**)
{
    UNITY_BEGIN();
    RUN_TEST(test_rh_then_both_twice_during_both_wink);
    RUN_TEST(test_capacity_reopens_after_completion);
    RUN_TEST(test_cancel_is_per_side);
    return UNITY_END();
}
