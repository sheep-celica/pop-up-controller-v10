#pragma once

#include <cstddef>
#include <cstdint>

namespace config
{
    namespace wifi
    {
        constexpr uint32_t NORMAL_MODE_START_DELAY_MS = 5000;
        constexpr uint32_t NORMAL_MODE_STOP_DELAY_MS = 3000;
        constexpr const char* IDENTITY_NAMESPACE = "wifi_identity";
        constexpr const char* UNIQUE_ID_KEY = "unique_id";
        constexpr const char* ENABLED_KEY = "enabled";
        constexpr const char* PASSWORD_KEY = "password";
        // Shared manufacturing-browser key. Opening /manufacturing/unlock?key=<key>
        // stores a persistent cookie that enables manufacturing-only portal tools.
        constexpr const char* MANUFACTURING_ACCESS_KEY = "iKnowWhatImDoing";
        constexpr const char* MANUFACTURING_ACCESS_COOKIE = "manufacturing_access";
        constexpr uint32_t MANUFACTURING_ACCESS_MAX_AGE_S = 31536000;
        constexpr size_t PASSWORD_MIN_LENGTH = 8;
        constexpr size_t PASSWORD_MAX_LENGTH = 63;
        constexpr size_t GENERATED_PASSWORD_LENGTH = PASSWORD_MIN_LENGTH;
        constexpr char GENERATED_PASSWORD_ALPHABET[] =
            "ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz23456789";
        constexpr size_t UNIQUE_ID_HEX_LENGTH = 8;
        constexpr size_t SSID_MAX_LENGTH = 32;
        constexpr char SSID_PREFIX[] = "Pop-up Controller ";
        constexpr char HOSTNAME_PREFIX[] = "popup-";
        constexpr uint32_t TASK_STACK_SIZE = 4096;
        constexpr uint32_t TASK_POLL_MS = 10;
    }
}
