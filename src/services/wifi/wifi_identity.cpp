#include "services/wifi/wifi_identity.h"

#include <Arduino.h>
#include <Preferences.h>
#include <esp_system.h>

#include <cctype>
#include <cstdio>
#include <cstring>

#include "config.h"
#include "services/logging/logging.h"

namespace {
    bool is_valid_password(const char* password)
    {
        if (!password) return false;
        const size_t length = std::strlen(password);
        if (length < config::wifi::PASSWORD_MIN_LENGTH ||
            length > config::wifi::PASSWORD_MAX_LENGTH) return false;
        for (size_t i = 0; i < length; ++i) {
            const unsigned char c = static_cast<unsigned char>(password[i]);
            if (c < 0x20 || c > 0x7e) return false;
        }
        return true;
    }
}

bool WifiIdentity::initialize()
{
    if (initialized_) return true;
    if (!load_or_create_id()) return false;
    Preferences preferences;
    if (preferences.begin(config::wifi::IDENTITY_NAMESPACE, true))
    {
        wifi_enabled_ = preferences.getBool(config::wifi::ENABLED_KEY, true);
        const String password = preferences.getString(config::wifi::PASSWORD_KEY, "");
        std::strncpy(password_, password.c_str(), sizeof(password_) - 1);
        preferences.end();
    }
    build_names();
    initialized_ = true;
    return true;
}

bool WifiIdentity::initialized() const { return initialized_; }
const char* WifiIdentity::unique_id() const { return unique_id_; }
const char* WifiIdentity::ssid() const { return ssid_; }
const char* WifiIdentity::hostname() const { return hostname_; }
bool WifiIdentity::wifi_enabled() const { return wifi_enabled_; }
const char* WifiIdentity::password() const { return password_; }

bool save_wifi_enabled_configuration(bool enabled)
{
    Preferences preferences;
    if (!preferences.begin(config::wifi::IDENTITY_NAMESPACE, false)) return false;
    const size_t written = preferences.putBool(config::wifi::ENABLED_KEY, enabled);
    preferences.end();
    return written == sizeof(bool);
}

bool save_wifi_password_configuration(const char* password)
{
    if (!is_valid_password(password)) return false;
    const size_t length = std::strlen(password);
    Preferences preferences;
    if (!preferences.begin(config::wifi::IDENTITY_NAMESPACE, false)) return false;
    const size_t written = preferences.putString(config::wifi::PASSWORD_KEY, password);
    preferences.end();
    return written == length;
}

bool has_wifi_password_configuration()
{
    Preferences preferences;
    if (!preferences.begin(config::wifi::IDENTITY_NAMESPACE, true)) return false;
    const String password = preferences.getString(config::wifi::PASSWORD_KEY, "");
    preferences.end();
    return is_valid_password(password.c_str());
}

bool ensure_wifi_password_configuration(bool* generated)
{
    if (generated) *generated = false;
    if (has_wifi_password_configuration()) return true;

    constexpr size_t alphabet_length = sizeof(config::wifi::GENERATED_PASSWORD_ALPHABET) - 1;
    static_assert(config::wifi::GENERATED_PASSWORD_LENGTH >= config::wifi::PASSWORD_MIN_LENGTH,
        "Generated Wi-Fi password is too short");
    static_assert(config::wifi::GENERATED_PASSWORD_LENGTH <= config::wifi::PASSWORD_MAX_LENGTH,
        "Generated Wi-Fi password is too long");

    char password[config::wifi::GENERATED_PASSWORD_LENGTH + 1] = {};
    const uint16_t unbiased_limit = (256u / alphabet_length) * alphabet_length;
    size_t index = 0;
    while (index < config::wifi::GENERATED_PASSWORD_LENGTH) {
        uint8_t random_byte = 0;
        esp_fill_random(&random_byte, sizeof(random_byte));
        if (random_byte >= unbiased_limit) continue;
        password[index++] = config::wifi::GENERATED_PASSWORD_ALPHABET[random_byte % alphabet_length];
    }

    if (!save_wifi_password_configuration(password) || !has_wifi_password_configuration()) return false;
    if (generated) *generated = true;
    return true;
}

bool WifiIdentity::load_or_create_id()
{
    Preferences preferences;
    if (!preferences.begin(config::wifi::IDENTITY_NAMESPACE, false))
    {
        LOG("Wi-Fi identity unavailable: NVS open failed.");
        return false;
    }

    const String stored = preferences.getString(config::wifi::UNIQUE_ID_KEY, "");
    if (is_valid_id(stored.c_str()))
    {
        std::strncpy(unique_id_, stored.c_str(), sizeof(unique_id_) - 1);
        preferences.end();
        return true;
    }

    const uint32_t random_value = esp_random();
    std::snprintf(unique_id_, sizeof(unique_id_), "%08lX",
                  static_cast<unsigned long>(random_value));
    const size_t written = preferences.putString(config::wifi::UNIQUE_ID_KEY, unique_id_);
    preferences.end();
    if (written != config::wifi::UNIQUE_ID_HEX_LENGTH)
    {
        unique_id_[0] = '\0';
        LOG("Wi-Fi identity unavailable: NVS write failed.");
        return false;
    }

    LOG("Generated Wi-Fi unique ID %s.", unique_id_);
    return true;
}

bool WifiIdentity::is_valid_id(const char* value) const
{
    if (!value || std::strlen(value) != config::wifi::UNIQUE_ID_HEX_LENGTH) return false;
    for (size_t i = 0; i < config::wifi::UNIQUE_ID_HEX_LENGTH; ++i)
    {
        const char c = value[i];
        if (!std::isdigit(static_cast<unsigned char>(c)) && (c < 'A' || c > 'F')) return false;
    }
    return true;
}

void WifiIdentity::build_names()
{
    std::snprintf(ssid_, sizeof(ssid_), "%s%s", config::wifi::SSID_PREFIX, unique_id_);
    std::snprintf(hostname_, sizeof(hostname_), "%s%s", config::wifi::HOSTNAME_PREFIX, unique_id_);
}
