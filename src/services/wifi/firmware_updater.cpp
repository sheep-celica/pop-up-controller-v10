#include "services/wifi/firmware_updater.h"

#include "config.h"

#if POPUP_CONTROLLER_FEATURE_WEB_OTA
#include <Arduino.h>
#include <Update.h>
#include <esp_ota_ops.h>
#include <mbedtls/sha256.h>
#include <cstring>

namespace
{
    volatile bool s_session_active = false;

    bool valid_sha256(const char* value)
    {
        if (!value || std::strlen(value) != 64) return false;
        for (size_t i = 0; i < 64; ++i)
        {
            const char c = value[i];
            if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) return false;
        }
        return true;
    }

    void digest_hex(const uint8_t digest[32], char output[65])
    {
        static const char HEX_DIGITS[] = "0123456789abcdef";
        for (size_t i = 0; i < 32; ++i)
        {
            output[i * 2] = HEX_DIGITS[digest[i] >> 4];
            output[i * 2 + 1] = HEX_DIGITS[digest[i] & 15];
        }
        output[64] = '\0';
    }

    bool hash_partition(const esp_partition_t* partition, size_t size, char output[65])
    {
        if (!partition || !size || size > partition->size) return false;
        mbedtls_sha256_context context;
        mbedtls_sha256_init(&context);
        if (mbedtls_sha256_starts_ret(&context, 0) != 0) { mbedtls_sha256_free(&context); return false; }
        constexpr size_t READ_BLOCK_SIZE = 16U * 1024U;
        auto* buffer = new (std::nothrow) uint8_t[READ_BLOCK_SIZE];
        if (!buffer) { mbedtls_sha256_free(&context); return false; }
        for (size_t offset = 0; offset < size; offset += READ_BLOCK_SIZE)
        {
            const size_t amount = min(READ_BLOCK_SIZE, size - offset);
            if (esp_partition_read(partition, offset, buffer, amount) != ESP_OK ||
                mbedtls_sha256_update_ret(&context, buffer, amount) != 0)
            {
                delete[] buffer;
                mbedtls_sha256_free(&context);
                return false;
            }
            yield();
        }
        delete[] buffer;
        uint8_t digest[32];
        const bool ok = mbedtls_sha256_finish_ret(&context, digest) == 0;
        mbedtls_sha256_free(&context);
        if (ok) digest_hex(digest, output);
        return ok;
    }
}

void FirmwareUpdater::fail(const char* message)
{
    std::strncpy(error_, message ? message : "firmware update failed", sizeof(error_) - 1);
    error_[sizeof(error_) - 1] = '\0';
}

void FirmwareUpdater::reset()
{
    if (sha_context_)
    {
        auto* context = static_cast<mbedtls_sha256_context*>(sha_context_);
        mbedtls_sha256_free(context);
        delete context;
        sha_context_ = nullptr;
    }
    expected_size_ = 0;
    written_ = 0;
    expected_sha256_[0] = '\0';
}

bool FirmwareUpdater::begin(size_t size, const char* expected_sha256)
{
    if (active()) { fail("another firmware upload is active"); return false; }
    error_[0] = '\0';
    const esp_partition_t* target = esp_ota_get_next_update_partition(nullptr);
    if (!size || !valid_sha256(expected_sha256)) { fail("invalid firmware metadata"); return false; }
    if (!target || size > target->size) { fail("firmware image exceeds the OTA partition"); return false; }
    if (!Update.begin(size, U_FLASH)) { fail(Update.errorString()); return false; }
    auto* context = new (std::nothrow) mbedtls_sha256_context;
    if (!context) { Update.abort(); fail("could not allocate SHA-256 context"); return false; }
    mbedtls_sha256_init(context);
    if (mbedtls_sha256_starts_ret(context, 0) != 0)
    {
        mbedtls_sha256_free(context); delete context; Update.abort(); fail("could not initialize SHA-256"); return false;
    }
    sha_context_ = context;
    expected_size_ = size;
    written_ = 0;
    std::strncpy(expected_sha256_, expected_sha256, sizeof(expected_sha256_) - 1);
    s_session_active = true;
    return true;
}

bool FirmwareUpdater::write(const uint8_t* data, size_t size)
{
    if (!active() || !data || size > expected_size_ - written_) { fail("invalid firmware upload chunk"); return false; }
    if (Update.write(const_cast<uint8_t*>(data), size) != size ||
        mbedtls_sha256_update_ret(static_cast<mbedtls_sha256_context*>(sha_context_), data, size) != 0)
    {
        fail(Update.errorString());
        return false;
    }
    written_ += size;
    return true;
}

bool FirmwareUpdater::finish()
{
    if (!active() || written_ != expected_size_) { fail("uploaded length does not match the bundle"); abort(); return false; }
    uint8_t digest[32];
    char actual[65];
    if (mbedtls_sha256_finish_ret(static_cast<mbedtls_sha256_context*>(sha_context_), digest) != 0)
    {
        fail("could not finish SHA-256"); abort(); return false;
    }
    digest_hex(digest, actual);
    if (strcasecmp(actual, expected_sha256_) != 0) { fail("uploaded SHA-256 does not match the bundle"); abort(); return false; }
    const esp_partition_t* target = esp_ota_get_next_update_partition(nullptr);
    const size_t completed_size = expected_size_;
    char expected[65];
    std::strncpy(expected, expected_sha256_, sizeof(expected));
    if (!Update.end(false)) { fail(Update.errorString()); reset(); s_session_active = false; return false; }
    char flashed[65] = {};
    if (!hash_partition(target, completed_size, flashed) || strcasecmp(flashed, expected) != 0)
    {
        esp_ota_set_boot_partition(esp_ota_get_running_partition());
        fail("flash read-back SHA-256 verification failed");
        reset(); s_session_active = false; return false;
    }
    reset();
    s_session_active = false;
    return true;
}

void FirmwareUpdater::abort()
{
    if (active()) Update.abort();
    reset();
    s_session_active = false;
}

bool FirmwareUpdater::active() const { return expected_size_ != 0; }
const char* FirmwareUpdater::error() const { return error_; }
bool firmware_update_session_active() { return s_session_active; }

#else
bool FirmwareUpdater::begin(size_t, const char*) { return false; }
bool FirmwareUpdater::write(const uint8_t*, size_t) { return false; }
bool FirmwareUpdater::finish() { return false; }
void FirmwareUpdater::abort() {}
bool FirmwareUpdater::active() const { return false; }
const char* FirmwareUpdater::error() const { return "web OTA is not supported"; }
void FirmwareUpdater::reset() {}
void FirmwareUpdater::fail(const char*) {}
bool firmware_update_session_active() { return false; }
#endif
