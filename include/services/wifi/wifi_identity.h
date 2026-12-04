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

private:
    bool initialized_ = false;
    char unique_id_[9] = {};
    char ssid_[33] = {};
    char hostname_[32] = {};

    bool load_or_create_id();
    bool is_valid_id(const char* value) const;
    void build_names();
};
