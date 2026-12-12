#pragma once

#include <cstdint>

enum class RemoteSleepProfile : uint8_t {
    Standard,
    InitialRange,
    LongTerm
};

enum class RemoteSleepReceiverMode : uint8_t {
    Continuous = 0,
    WakeOnRadio = 1
};

struct RemoteSleepRadioConfig {
    RemoteSleepReceiverMode receiver_mode = RemoteSleepReceiverMode::WakeOnRadio;
    uint32_t polling_interval_ms = 1000;
    uint8_t rx_time = 0;
    bool calibrate_every_fourth_wake = true;
    int8_t initial_carrier_threshold_dbm = -60;
    int8_t long_term_carrier_threshold_dbm = -54;
};

enum class RemotePairingResult : uint8_t { Idle, Waiting, Success, TimedOut };

void setup_remote_module();
void disable_remote_module();
void update_remote_module();
bool is_remote_module_supported();
bool is_remote_module_io_connected();
bool is_remote_module_radio_connected();
bool is_remote_module_connected();
bool is_remote_module_installed();
bool set_remote_module_installed(bool installed);
uint8_t get_remote_module_radio_part_number();
uint8_t get_remote_module_radio_version();
bool read_remote_module_pair_button();
bool set_remote_module_pair_led(bool on);
bool set_remote_module_status_led(bool on);
bool set_remote_module_debug_led(bool on);
void log_remote_module_status();
bool start_remote_module_pairing();
bool is_remote_module_pairing();
bool has_paired_remote();
uint32_t get_paired_remote_id();
uint32_t get_paired_remote_frame_count();
RemotePairingResult get_remote_module_pairing_result();
uint32_t get_remote_module_pairing_remaining_ms();
uint32_t get_remote_module_received_frame_sequence();
uint32_t get_remote_module_pairing_attempt_sequence();
uint8_t get_remote_module_last_received_button();
bool was_remote_module_last_frame_paired();
bool consume_remote_module_button_press(uint8_t& physical_button_1_to_4);
uint32_t get_remote_module_last_frame_processing_us();
uint32_t get_remote_module_max_frame_processing_us();
uint32_t get_remote_module_average_frame_processing_us();
bool test_remote_module_communication_timing(uint16_t samples);
bool test_remote_wake_signal(uint8_t duration_seconds);
bool test_remote_carrier_sense(uint8_t duration_seconds);
bool test_remote_wor(uint16_t duration_seconds);
bool prepare_remote_module_for_deep_sleep(
    RemoteSleepProfile profile,
    const RemoteSleepRadioConfig& config);
