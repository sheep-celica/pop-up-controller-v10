#pragma once
#include <cstdint>
#include "services/io/remote_module.h"

struct PowerConfiguration {
    uint32_t idle_timeout_s = 10;
    bool two_stage_remote_sleep_enabled = true;
    uint32_t initial_stage_duration_s = 12u * 60u * 60u;
    uint32_t wake_evaluation_s = 30;
    RemoteSleepRadioConfig remote_radio{};
};

void setup_power();
void power_on();
void power_off();
bool is_deep_sleep_supported();
bool force_deep_sleep();
void reboot_controller();
void reset_idle_time();
void check_idle_time();
bool is_idle_power_off_supported();
const char* get_idle_power_action_name();
bool is_valid_idle_time_to_power_off_seconds(uint32_t idle_time_to_power_off_s);
uint32_t get_idle_time_to_power_off_seconds();
uint32_t get_idle_time_remaining_seconds();
uint32_t get_deep_sleep_wake_count();
bool is_two_stage_remote_sleep_supported();
bool is_two_stage_remote_sleep_enabled();
const char* get_remote_sleep_stage_name();
uint32_t get_initial_remote_sleep_remaining_seconds();
uint32_t get_unqualified_remote_wake_count();
bool is_remote_wake_evaluation_active();
bool set_idle_time_to_power_off_seconds(uint32_t idle_time_to_power_off_s);
PowerConfiguration get_power_configuration();
bool is_valid_power_configuration(const PowerConfiguration& configuration);
bool save_power_configuration(const PowerConfiguration& configuration);
bool reset_power_configuration_to_default();
