#include <cstdint>
#include <initializer_list>
#include <limits>

#include <unity.h>

#include "config/wifi_config.h"
#include "services/wifi/wifi_activation_policy.h"

namespace
{
    void test_recorder_holds_only_a_running_portal()
    {
        WifiActivationPolicy policy;
        TEST_ASSERT_FALSE(policy.update(true, false, false, false, LightSwitchState::HEAD, 9000, true));
        TEST_ASSERT_TRUE(policy.update(true, false, false, false, LightSwitchState::OFF, 5000));
        TEST_ASSERT_TRUE(policy.update(true, false, false, false, LightSwitchState::HEAD, 30000, true));
        TEST_ASSERT_TRUE(policy.update(true, false, false, false, LightSwitchState::HOLD, 60000, true));
        TEST_ASSERT_FALSE(policy.update(true, false, false, false, LightSwitchState::HOLD, 60001));
        TEST_ASSERT_TRUE(policy.update(true, false, false, false, LightSwitchState::OFF, 5000));
        TEST_ASSERT_FALSE(policy.update(false, false, false, false, LightSwitchState::OFF, 5000, true));
    }

    void test_normal_mode_starts_only_after_off_qualification()
    {
        WifiActivationPolicy policy;

        TEST_ASSERT_FALSE(policy.update(true, false, false, false, LightSwitchState::OFF,
                                        config::wifi::NORMAL_MODE_START_DELAY_MS - 1));
        TEST_ASSERT_TRUE(policy.update(true, false, false, false, LightSwitchState::OFF,
                                       config::wifi::NORMAL_MODE_START_DELAY_MS));
    }

    void test_active_switch_prevents_start_and_short_activity_does_not_stop()
    {
        WifiActivationPolicy policy;

        TEST_ASSERT_FALSE(policy.update(true, false, false, false, LightSwitchState::HEAD, 10000));
        TEST_ASSERT_FALSE(policy.update(true, false, false, false, LightSwitchState::HOLD, 10000));
        TEST_ASSERT_TRUE(policy.update(true, false, false, false, LightSwitchState::OFF, 5000));
        TEST_ASSERT_TRUE(policy.update(true, false, false, false, LightSwitchState::HEAD,
                                       config::wifi::NORMAL_MODE_STOP_DELAY_MS - 1));
    }

    void test_sustained_head_or_hold_stops_wifi()
    {
        for (const LightSwitchState active_state : {LightSwitchState::HEAD, LightSwitchState::HOLD})
        {
            WifiActivationPolicy policy;
            TEST_ASSERT_TRUE(policy.update(true, false, false, false, LightSwitchState::OFF, 5000));
            TEST_ASSERT_FALSE(policy.update(true, false, false, false, active_state,
                                            config::wifi::NORMAL_MODE_STOP_DELAY_MS));
        }
    }

    void test_restart_requires_a_fresh_off_qualification()
    {
        WifiActivationPolicy policy;
        TEST_ASSERT_TRUE(policy.update(true, false, false, false, LightSwitchState::OFF, 5000));
        TEST_ASSERT_FALSE(policy.update(true, false, false, false, LightSwitchState::HEAD, 3000));
        TEST_ASSERT_FALSE(policy.update(true, false, false, false, LightSwitchState::OFF, 4999));
        TEST_ASSERT_TRUE(policy.update(true, false, false, false, LightSwitchState::OFF, 5000));
    }

    void test_head_to_hold_transition_cannot_qualify_as_off()
    {
        WifiActivationPolicy policy;
        TEST_ASSERT_FALSE(policy.update(true, false, false, false, LightSwitchState::HEAD, 6000));
        TEST_ASSERT_FALSE(policy.update(true, false, false, false, LightSwitchState::HOLD, 6000));
        TEST_ASSERT_FALSE(policy.update(true, false, false, false, LightSwitchState::OFF, 0));
    }

    void test_priority_order()
    {
        WifiActivationPolicy policy;

        TEST_ASSERT_TRUE(policy.update(true, true, false, false, LightSwitchState::HEAD, 0));
        TEST_ASSERT_TRUE(policy.update(true, true, true, true, LightSwitchState::OFF, 10000));
        TEST_ASSERT_FALSE(policy.update(false, true, false, true, LightSwitchState::OFF, 10000));
    }

    void test_wrapped_elapsed_duration_keeps_transition_timing_valid()
    {
        const uint32_t started_at = std::numeric_limits<uint32_t>::max() - 2000u;
        const uint32_t now = 2999u;
        const uint32_t elapsed = now - started_at;
        TEST_ASSERT_EQUAL_UINT32(5000u, elapsed);

        WifiActivationPolicy policy;
        TEST_ASSERT_TRUE(policy.update(true, false, false, false, LightSwitchState::OFF, elapsed));
    }

    void test_manufacturing_override_ignores_light_switch_until_disabled()
    {
        WifiActivationPolicy policy;

        TEST_ASSERT_TRUE(policy.update(true, false, false, true, LightSwitchState::HEAD, 10000));
        TEST_ASSERT_TRUE(policy.update(true, false, false, true, LightSwitchState::HOLD, 10000));
        TEST_ASSERT_FALSE(policy.update(true, false, false, false, LightSwitchState::HOLD,
                                        config::wifi::NORMAL_MODE_STOP_DELAY_MS));
    }
}

int main(int, char**)
{
    UNITY_BEGIN();
    RUN_TEST(test_recorder_holds_only_a_running_portal);
    RUN_TEST(test_normal_mode_starts_only_after_off_qualification);
    RUN_TEST(test_active_switch_prevents_start_and_short_activity_does_not_stop);
    RUN_TEST(test_sustained_head_or_hold_stops_wifi);
    RUN_TEST(test_restart_requires_a_fresh_off_qualification);
    RUN_TEST(test_head_to_hold_transition_cannot_qualify_as_off);
    RUN_TEST(test_priority_order);
    RUN_TEST(test_wrapped_elapsed_duration_keeps_transition_timing_valid);
    RUN_TEST(test_manufacturing_override_ignores_light_switch_until_disabled);
    return UNITY_END();
}
