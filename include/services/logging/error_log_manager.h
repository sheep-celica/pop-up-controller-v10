#pragma once

#include <Preferences.h>
#include "services/logging/error_log.h"


class ErrorLogManager
{
public:
    explicit ErrorLogManager(Preferences& prefs);

    // Initialize NVS preferences (must be called from setup(), not global init)
    void initialize();

    void flush_pending();

    void add_error_log_entry(const ErrorLog& log);
    void print_error_log_entries() const;
    bool clear_error_log_entries();
    uint8_t get_error_count() const;
    bool get_error_newest_first(uint8_t index, ErrorLog& result) const;

private:
    static constexpr uint8_t MAX_LOGS = 64;

    Preferences& preferences_;

    ErrorLog logs_[MAX_LOGS];
    uint32_t next_sequence_ = 0;
    uint64_t valid_ = 0;
    uint8_t pending_ = 0;
    bool legacy_ = false;
    void load_error_log_entries();
    bool save_group(uint8_t group, bool verify);
    bool migrate_legacy();
    uint8_t count_;

    void reset_runtime_state();
};
