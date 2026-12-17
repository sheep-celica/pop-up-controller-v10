#include <unity.h>
#include "services/diagnostics/event_buffer.h"

void test_snapshots_and_independent_durations()
{
    EventBuffer<16, 2> b{};
    b.observe(0, 0, 11);
    b.observe(1, 1, 20);
    b.start(100, 30000);
    b.observe(0, 0, 110);
    b.observe(1, 0, 120);
    b.observe(0, 1, 120);
    b.observe(1, 1, 132);
    TEST_ASSERT_EQUAL(32, b.finish(132));
    TEST_ASSERT_EQUAL(7, b.count);
    TEST_ASSERT_TRUE(b.events[0].kind == EventKind::Initial);
    TEST_ASSERT_EQUAL(20, b.events[2].ms);
    TEST_ASSERT_EQUAL(100, b.events[2].previous_ms);
    TEST_ASSERT_EQUAL(109, b.events[3].previous_ms);
    TEST_ASSERT_EQUAL(12, b.events[4].previous_ms);
    TEST_ASSERT_EQUAL(0, b.events[4].before);
    TEST_ASSERT_EQUAL(1, b.events[4].after);
    TEST_ASSERT_TRUE(b.events[6].kind == EventKind::Final);
    b.observe(0, 0, 200);
    TEST_ASSERT_EQUAL(7, b.count);
    b.start(210, 30000);
    TEST_ASSERT_EQUAL(2, b.count);
    TEST_ASSERT_EQUAL(0, b.events[0].after);
}

void test_rollover_and_deadline()
{
    EventBuffer<8, 1> b{};
    b.start(UINT32_MAX-9, 30000);
    b.mark(EventKind::Wink, 1, 0);
    b.mark(EventKind::Press, 2, 29989);
    b.mark(EventKind::Error, 3, 29990);
    TEST_ASSERT_EQUAL(30000, b.finish(30001));
    TEST_ASSERT_EQUAL(2, b.count);
    TEST_ASSERT_EQUAL(10, b.events[0].ms);
    TEST_ASSERT_EQUAL(29999, b.events[1].ms);
}

void test_deadline_snapshot_excludes_late_change()
{
    EventBuffer<4, 1> b{};
    b.observe(0, 1, 0);
    b.start(10, 30000);
    b.observe(0, 0, 30010);
    TEST_ASSERT_EQUAL(30000, b.finish(30012));
    TEST_ASSERT_EQUAL(2, b.count);
    TEST_ASSERT_EQUAL(1, b.events[1].after);
    b.start(30020, 30000);
    TEST_ASSERT_EQUAL(0, b.events[0].after);
}

void test_overflow_preserves_earliest_events()
{
    EventBuffer<2, 1> b{};
    b.observe(0, 0, 0);
    b.start(1, 30000);
    b.observe(0, 1, 2);
    b.observe(0, 0, 3);
    b.mark(EventKind::Error, 1, 4);
    b.finish(5);
    TEST_ASSERT_EQUAL(2, b.count);
    TEST_ASSERT_EQUAL(3, b.dropped);
    TEST_ASSERT_EQUAL(1, b.events[1].after);
    b.start(10, 30000);
    TEST_ASSERT_EQUAL(0, b.dropped);
}

int main(int, char**)
{
    UNITY_BEGIN();
    RUN_TEST(test_snapshots_and_independent_durations);
    RUN_TEST(test_rollover_and_deadline);
    RUN_TEST(test_deadline_snapshot_excludes_late_change);
    RUN_TEST(test_overflow_preserves_earliest_events);
    return UNITY_END();
}
