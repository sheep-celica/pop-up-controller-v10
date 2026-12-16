#ifdef POPUP_CONTROLLER_WIFI_BENCH_DIAGNOSTICS
#include "services/wifi/bench_diagnostics.h"

#include <Arduino.h>
#include <cstring>
#include <esp_flash.h>
#include <esp_ota_ops.h>
#include "config.h"
#include "services/io/power.h"
#include "services/logging/logging.h"
#include "services/utilities/controller_status.h"
#include "services/wifi/firmware_updater.h"

namespace {
    bool suspended = false;
    bool delaying = false;
    uint32_t started_ms = 0;

    void log_slot(const char* role, const esp_partition_t* slot)
    {
        if (slot) LOG("%s: %s address=0x%06x size=%u", role, slot->label, slot->address, slot->size);
        else LOG("%s: unavailable", role);
    }
}

void log_wifi_bench_status()
{
    const auto reason = esp_reset_reason();
    const auto* running = esp_ota_get_running_partition();
    LOG("Reset reason=%d (brownout=%d) suspended=%d delaying=%d",
        int(reason), reason == ESP_RST_BROWNOUT, suspended, delaying);
    log_slot("Running", running);
    log_slot("Selected", esp_ota_get_boot_partition());
    log_slot("Next OTA", esp_ota_get_next_update_partition(running));
    uint32_t id = 0;
    if (esp_flash_read_id(nullptr, &id) == ESP_OK)
        LOG("Flash JEDEC=0x%06x manufacturer=0x%02x", id, id >> 16);
    LOG("Flash bytes=%u frequency=%u Hz mode=%d (0 QIO, 1 QOUT, 2 DIO, 3 DOUT)",
        ESP.getFlashChipSize(), ESP.getFlashChipSpeed(), int(ESP.getFlashChipMode()));
    LOG("Image bytes=%u heap free=%u minimum=%u", ESP.getSketchSize(), ESP.getFreeHeap(), ESP.getMinFreeHeap());
}

void setup_wifi_bench_diagnostics()
{
    if (!is_controller_bench_mode_enabled()) return;
    suspended = esp_reset_reason() == ESP_RST_BROWNOUT;
    log_wifi_bench_status();
    if (suspended) {
        LOG("Bench Wi-Fi suspended after brownout. Use benchWifi resume.");
        return;
    }
    started_ms = millis();
    delaying = true;
    LOG("Wi-Fi startup delay started (%u ms).", config::wifi::BENCH_START_DELAY_MS);
}

bool wifi_bench_start_blocked()
{
    if (delaying && millis() - started_ms >= config::wifi::BENCH_START_DELAY_MS) {
        delaying = false;
        LOG("Wi-Fi startup delay completed.");
    }
    return suspended || delaying;
}

void resume_bench_wifi()
{
    if (!suspended) {
        LOG("No bench Wi-Fi suspension to release.");
        return;
    }
    suspended = false;
    LOG("Wi-Fi suspension released for this boot.");
}

void return_to_matching_app0()
{
    const auto* running = esp_ota_get_running_partition();
    const auto* first = esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_OTA_0, nullptr);
    uint8_t current_hash[32], first_hash[32];
    if (!is_controller_bench_mode_enabled() || firmware_update_session_active() ||
        !running || !first || running->subtype != ESP_PARTITION_SUBTYPE_APP_OTA_1 ||
        esp_ota_get_boot_partition() != running ||
        esp_partition_get_sha256(running, current_hash) != ESP_OK ||
        esp_partition_get_sha256(first, first_hash) != ESP_OK ||
        std::memcmp(current_hash, first_hash, sizeof(first_hash)) != 0) {
        LOG("app0 rejected. Requires idle OTA, running app1 and matching app0.");
        return;
    }
    if (esp_ota_set_boot_partition(first) != ESP_OK) {
        LOG("Could not select app0.");
        return;
    }
    LOG("Matching app0 selected. Rebooting.");
    reboot_controller();
}
#endif
