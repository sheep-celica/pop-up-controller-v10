#pragma once

#include <cstddef>

class WifiIdentity
{
public:
    bool initialize();
    bool initialized() const;
    const char* unique_id() const;
    const char* ssid() const;
    const char* hostname() const;
    bool wifi_enabled() const;
    const char* password() const;

private:
    bool initialized_ = false;
    char unique_id_[9] = {};
    char ssid_[33] = {};
    char hostname_[32] = {};
    bool wifi_enabled_ = true;
    char password_[64] = {};

    bool load_or_create_id();
    bool is_valid_id(const char* value) const;
    void build_names();
};

bool save_wifi_enabled_configuration(bool enabled);
bool save_wifi_password_configuration(const char* password);
bool has_wifi_password_configuration();
bool ensure_wifi_password_configuration(bool* generated = nullptr);
