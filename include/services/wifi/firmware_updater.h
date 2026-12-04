#pragma once

#include <cstddef>
#include <cstdint>

class FirmwareUpdater
{
public:
    bool begin(size_t size, const char* expected_sha256);
    bool write(const uint8_t* data, size_t size);
    bool finish();
    void abort();
    bool active() const;
    const char* error() const;

private:
    void reset();
    void fail(const char* message);

    size_t expected_size_ = 0;
    size_t written_ = 0;
    char expected_sha256_[65] = {};
    char error_[96] = {};
    void* sha_context_ = nullptr;
};

bool firmware_update_session_active();
