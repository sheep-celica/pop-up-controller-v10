#include "services/logging/error_log_manager.h"
#include <Arduino.h>
#include "config.h"


namespace {
    constexpr const char* KEY_LOGS      = "logs";
    constexpr const char* KEY_INDEX     = "index";
    constexpr const char* KEY_COUNT     = "count";
    using namespace config::utilities::error_history;
    constexpr uint8_t GROUP_SIZE = 8;
    constexpr uint8_t GROUP_COUNT = sizeof(GROUP_KEYS) / sizeof(GROUP_KEYS[0]);
    struct Group {
        uint32_t last_sequence;
        uint8_t valid;
        uint8_t reserved[3];
        ErrorLog records[GROUP_SIZE];
    };
    static_assert(GROUP_COUNT * GROUP_SIZE == 64, "History must fit the validity mask");
}

ErrorLogManager::ErrorLogManager(Preferences& prefs) : preferences_(prefs)
{
    reset_runtime_state();
}

void ErrorLogManager::initialize()
{
    preferences_.begin(config::utilities::ERROR_LOG_NAMESPACE, false);
    load_error_log_entries();
}

void ErrorLogManager::reset_runtime_state()
{
    memset(logs_, 0, sizeof(logs_));
    next_sequence_ = 0;
    valid_ = 0;
    pending_ = 0;
    legacy_ = false;
    count_ = 0;
}

void ErrorLogManager::load_error_log_entries()
{
    reset_runtime_state();
    if (preferences_.isKey(KEY_LOGS) && !preferences_.getBool(FORMAT_KEY, false)) {
        const uint8_t count = preferences_.getUChar(KEY_COUNT, 255);
        const uint8_t index = preferences_.getUChar(KEY_INDEX, 255);
        if (count > MAX_LOGS || index >= MAX_LOGS ||
            preferences_.getBytes(KEY_LOGS, logs_, sizeof(logs_)) != sizeof(logs_)) {
            legacy_ = true;
            return;
        }

        count_ = count;
        next_sequence_ = MAX_LOGS + index;
        for (uint8_t i = 1; i <= count_; ++i)
            valid_ |= uint64_t{1} << ((next_sequence_ - i) % MAX_LOGS);
        legacy_ = !migrate_legacy();
        return;
    }

    // Sequence numbers advance once per fault. Their low six bits identify
    // the physical slot, even across uint32_t rollover.
    uint32_t newest = 0;
    uint32_t last[GROUP_COUNT]{};
    for (uint8_t g = 0; g < GROUP_COUNT; ++g) {
        Group group{};
        if (!preferences_.isKey(GROUP_KEYS[g]) ||
            preferences_.getBytes(GROUP_KEYS[g], &group, sizeof(group)) != sizeof(group)) continue;
        const uint32_t seq = group.last_sequence;
        if ((seq % MAX_LOGS) / GROUP_SIZE != g ||
            !(group.valid & (1u << (seq % GROUP_SIZE)))) continue;
        if (!valid_ || static_cast<int32_t>(seq - newest) > 0) newest = seq;
        last[g] = seq;
        const uint8_t offset = g * GROUP_SIZE;
        memcpy(logs_ + offset, group.records, sizeof(group.records));
        valid_ |= uint64_t{group.valid} << offset;
    }
    if (!valid_) return;
    next_sequence_ = newest + 1;
    for (uint8_t i = 0; i < MAX_LOGS; ++i) {
        const uint64_t bit = uint64_t{1} << i;
        if (!(valid_ & bit)) continue;
        const uint32_t seq = last[i / GROUP_SIZE];
        const uint32_t slot_sequence = seq - ((seq - i) % MAX_LOGS);
        if (newest - slot_sequence >= MAX_LOGS) valid_ &= ~bit;
        else ++count_;
    }
}

bool ErrorLogManager::save_group(uint8_t g, bool verify)
{
    const char* key = GROUP_KEYS[g];
    const uint8_t offset = g * GROUP_SIZE;
    Group group{};
    group.valid = static_cast<uint8_t>(valid_ >> offset);
    if (!group.valid) return false;
    // A group can straddle the end of the ring. Find its latest occupied slot.
    for (uint8_t age = 0; age < MAX_LOGS; ++age) {
        const uint32_t seq = next_sequence_ - 1 - age;
        if ((seq % MAX_LOGS) / GROUP_SIZE == g && (group.valid & (1u << (seq % GROUP_SIZE)))) {
            group.last_sequence = seq;
            break;
        }
    }
    memcpy(group.records, logs_ + offset, sizeof(group.records));
    if (preferences_.putBytes(key, &group, sizeof(group)) != sizeof(group)) return false;
    if (!verify) return true;
    Group check{};
    return preferences_.getBytes(key, &check, sizeof(check)) == sizeof(check) &&
           memcmp(&check, &group, sizeof(group)) == 0;
}

bool ErrorLogManager::migrate_legacy()
{
    // Until the marker commits, the legacy keys remain authoritative.
    bool ok = true;
    for (uint8_t g = 0; g < GROUP_COUNT && ok; ++g) {
        const uint8_t mask = static_cast<uint8_t>(valid_ >> (g * GROUP_SIZE));
        if (!mask) {
            if (preferences_.isKey(GROUP_KEYS[g])) ok = preferences_.remove(GROUP_KEYS[g]);
            continue;
        }
        ok = save_group(g, true);
    }
    if (!ok || !preferences_.putBool(FORMAT_KEY, true)) {
        for (const char* key : GROUP_KEYS)
            if (preferences_.isKey(key)) preferences_.remove(key);
        Serial.println("Error log migration deferred. Keeping legacy storage.");
        return false;
    }
    preferences_.remove(KEY_LOGS);
    preferences_.remove(KEY_COUNT);
    preferences_.remove(KEY_INDEX);
    return true;
}

void ErrorLogManager::flush_pending()
{
    if (!pending_) return;
    if (legacy_) {
        if (preferences_.putBytes(KEY_LOGS, logs_, sizeof(logs_)) == sizeof(logs_) &&
            preferences_.putUChar(KEY_COUNT, count_) &&
            preferences_.putUChar(KEY_INDEX, next_sequence_ % MAX_LOGS)) pending_ = 0;
    } else {
        for (uint8_t g = 0; g < GROUP_COUNT; ++g) {
            if (!(pending_ & (1u << g))) continue;
            if (save_group(g, false)) pending_ &= ~(1u << g);
        }
    }
    if (pending_) Serial.println("Error log save failed. Retrying on next error or shutdown.");
}

void ErrorLogManager::add_error_log_entry(const ErrorLog& log)
{
    const uint8_t index = next_sequence_++ % MAX_LOGS;
    const uint64_t bit = uint64_t{1} << index;
    if (!(valid_ & bit)) ++count_;
    valid_ |= bit;
    logs_[index] = log;
    pending_ |= 1u << (index / GROUP_SIZE);
    flush_pending();
}

void ErrorLogManager::print_error_log_entries() const
{
    Serial.println("---- Error Log ----");

    for (uint8_t i = 0; i < count_; ++i) {
        ErrorLog log{};
        if (!get_error_newest_first(count_ - 1 - i, log)) continue;

        Serial.printf(
            "[%lu] Boot=%lu Code=%s Vbat=%u mV Temp=%d.%d C\n",
            log.timestamp_ms,
            log.boot_count,
            error_code_to_string(log.error_code),
            log.battery_voltage_mv,
            log.temperature_decic / 10,
            abs(log.temperature_decic % 10)
        );
    }

    Serial.println("-------------------");
}

bool ErrorLogManager::clear_error_log_entries()
{
    if (!preferences_.clear()) {
        return false;
    }

    reset_runtime_state();
    return true;
}

uint8_t ErrorLogManager::get_error_count() const
{
    return count_;
}

bool ErrorLogManager::get_error_newest_first(uint8_t index, ErrorLog& result) const
{
    if (index >= count_) return false;
    for (uint8_t age = 0; age < MAX_LOGS; ++age) {
        const uint8_t slot = (next_sequence_ - 1 - age) % MAX_LOGS;
        if (!(valid_ & (uint64_t{1} << slot))) continue;
        if (index-- == 0) {
            result = logs_[slot];
            return true;
        }
    }
    return false;
}
