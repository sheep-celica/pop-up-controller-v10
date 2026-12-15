#include <unity.h>
#include "types/pop_up_id.h"
#include "services/logging/logging.h"

void setUp() { test_clock() = 0; }
void tearDown() {}

void test_burst_waits_for_both_motors()
{
    Preferences p;
    StatisticsManager stats(p);
    stats.initialize();
    stats.record_pop_up_cycle(PopUpId::RH, 500);
    test_clock() = 100;
    stats.record_pop_up_cycle(PopUpId::LH, 600);
    test_clock() = 29999;
    stats.record_pop_up_move_time(PopUpId::RH, 250);
    stats.record_pop_up_cycle(PopUpId::RH, 350);
    stats.update_runtime(true);
    TEST_ASSERT_TRUE(p.writes.empty());
    test_clock() = 30000;
    stats.update_runtime(false);
    TEST_ASSERT_TRUE(p.writes.empty());
    stats.update_runtime(true);
    TEST_ASSERT_EQUAL(4, p.writes.size());
    TEST_ASSERT_EQUAL(2, p.getUInt("rh_cyc", 0));
    TEST_ASSERT_EQUAL(1100, p.getUInt("rh_mvm", 0));
    TEST_ASSERT_EQUAL(600, p.getUInt("lh_mvm", 0));
    test_clock() += 30000;
    stats.update_runtime(true);
    TEST_ASSERT_EQUAL(1, p.writes["rh_mvm"]);
    test_clock() = 600000;
    stats.update_runtime(false);
    TEST_ASSERT_FALSE(p.isKey("run_s"));
    stats.update_runtime(true);
    TEST_ASSERT_EQUAL(600, p.getUInt("run_s", 0));
}

void test_retry_across_wrap_and_force_flush()
{
    Preferences p;
    StatisticsManager stats(p);
    test_clock() = UINT32_MAX - 100;
    stats.initialize();
    stats.record_pop_up_cycle(PopUpId::RH, 100);
    stats.record_pop_up_error(PopUpId::LH);
    TEST_ASSERT_EQUAL(1, p.getUInt("lh_err", 0));
    TEST_ASSERT_FALSE(p.isKey("rh_cyc"));
    p.fail = "rh_mvm";
    test_clock() += 30000;
    stats.update_runtime(true);
    p.fail.clear();
    test_clock() += 4999;
    stats.update_runtime(true);
    TEST_ASSERT_EQUAL(1, p.writes["rh_mvm"]);
    ++test_clock();
    stats.update_runtime(true);
    TEST_ASSERT_EQUAL(2, p.writes["rh_mvm"]);
    TEST_ASSERT_EQUAL(1, p.writes["rh_cyc"]);
    stats.record_pop_up_cycle(PopUpId::LH, 120);
    stats.flush_deferred_counters();
    TEST_ASSERT_EQUAL(120, p.getUInt("lh_mvm", 0));
    stats.record_pop_up_cycle(PopUpId::RH, 50);
    TEST_ASSERT_TRUE(stats.clear_all_statistics());
    stats.flush_deferred_counters();
    TEST_ASSERT_TRUE(p.data.empty());
}

void check_history(ErrorLogManager& logs, unsigned newest, unsigned count)
{
    TEST_ASSERT_EQUAL(count, logs.get_error_count());
    ErrorLog log{};
    for (unsigned i = 0; i < count; ++i) {
        TEST_ASSERT_TRUE(logs.get_error_newest_first(i, log));
        TEST_ASSERT_EQUAL(newest - i, log.timestamp_ms);
    }
    TEST_ASSERT_FALSE(logs.get_error_newest_first(count, log));
}

void test_groups_wrap_and_recover()
{
    Preferences p;
    ErrorLogManager logs(p);
    logs.initialize();
    ErrorLog log{};
    for (unsigned i = 1; i <= 141; ++i) {
        log.timestamp_ms = i;
        logs.add_error_log_entry(log);
        ErrorLogManager reboot(p);
        reboot.initialize();
        check_history(reboot, i, i < 64 ? i : 64);
    }
    TEST_ASSERT_EQUAL(8, p.data.size());
    TEST_ASSERT_EQUAL(21, p.writes["grp1"]);
    p.data["grp4"].resize(2);
    logs.initialize();
    TEST_ASSERT_EQUAL(56, logs.get_error_count());
    for (unsigned i = 142; i <= 210; ++i) {
        log.timestamp_ms = i;
        logs.add_error_log_entry(log);
    }
    logs.initialize();
    check_history(logs, 210, 64);
    TEST_ASSERT_TRUE(logs.clear_error_log_entries());
    logs.initialize();
    check_history(logs, 0, 0);
}

void test_legacy_migration_and_write_failure()
{
    Preferences p;
    ErrorLog legacy[64]{};
    for (unsigned i = 0; i < 69; ++i) legacy[i % 64].timestamp_ms = i + 1;
    p.putBytes("logs", legacy, sizeof(legacy));
    p.putUChar("count", 64);
    p.putUChar("index", 5);
    p.fail = "grouped";
    ErrorLogManager logs(p);
    logs.initialize();
    check_history(logs, 69, 64);
    TEST_ASSERT_TRUE(p.isKey("logs"));
    ErrorLog log{};
    log.timestamp_ms = 70;
    logs.add_error_log_entry(log);
    p.fail.clear();
    logs.initialize();
    TEST_ASSERT_FALSE(p.isKey("logs"));
    logs.initialize();
    check_history(logs, 70, 64);
    p.fail = "grp0";
    log.timestamp_ms = 71;
    logs.add_error_log_entry(log);
    p.fail.clear();
    logs.flush_pending();
    logs.initialize();
    check_history(logs, 71, 64);
}

void test_partial_history_after_interrupted_migration()
{
    Preferences p;
    ErrorLog legacy[64]{};
    for (unsigned i = 0; i < 10; ++i) legacy[i].timestamp_ms = i + 1;
    p.putBytes("logs", legacy, sizeof(legacy));
    p.putUChar("count", 10);
    p.putUChar("index", 10);

    // Interrupted before the commit marker with stale staged data.
    ErrorLogManager logs(p);
    p.putBytes("grp0", legacy, sizeof(ErrorLog));
    p.putBytes("grp7", legacy, sizeof(ErrorLog));
    logs.initialize();
    TEST_ASSERT_FALSE(p.isKey("grp7"));
    TEST_ASSERT_FALSE(p.isKey("logs"));
    logs.initialize();
    check_history(logs, 10, 10);
    ErrorLog log{};
    log.timestamp_ms = 11;
    logs.add_error_log_entry(log);
    logs.initialize();
    check_history(logs, 11, 11);
}

void test_empty_history_and_failed_group_migration()
{
    Preferences p;
    ErrorLogManager logs(p);
    logs.initialize();
    logs.flush_pending();
    TEST_ASSERT_TRUE(p.writes.empty());
    ErrorLog legacy[64]{};
    for (unsigned i = 0; i < 16; ++i) legacy[i].timestamp_ms = i + 1;
    p.putBytes("logs", legacy, sizeof(legacy));
    p.putUChar("count", 16);
    p.putUChar("index", 16);
    p.fail = "grp1";
    logs.initialize();
    TEST_ASSERT_FALSE(p.isKey("grp0"));
    TEST_ASSERT_TRUE(p.isKey("logs"));
    check_history(logs, 16, 16);
    p.fail.clear();
    logs.initialize();
    logs.initialize();
    check_history(logs, 16, 16);
}

void test_restore_snapshot_replaces_pending_counters()
{
    Preferences p;
    StatisticsManager stats(p);
    stats.initialize();
    stats.record_pop_up_cycle(PopUpId::LH, 200);
    const auto snapshot = stats.counters();
    stats.record_pop_up_cycle(PopUpId::LH, 400);
    p.clear();
    TEST_ASSERT_TRUE(stats.restore_after_nvs_erase(snapshot));
    p.writes.clear();
    test_clock() = 30000;
    stats.update_runtime(true);
    TEST_ASSERT_TRUE(p.writes.empty());
    TEST_ASSERT_EQUAL(1, p.getUInt("lh_cyc", 0));
    TEST_ASSERT_EQUAL(200, p.getUInt("lh_mvm", 0));
}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(test_burst_waits_for_both_motors);
    RUN_TEST(test_retry_across_wrap_and_force_flush);
    RUN_TEST(test_groups_wrap_and_recover);
    RUN_TEST(test_legacy_migration_and_write_failure);
    RUN_TEST(test_partial_history_after_interrupted_migration);
    RUN_TEST(test_empty_history_and_failed_group_migration);
    RUN_TEST(test_restore_snapshot_replaces_pending_counters);
    return UNITY_END();
}
