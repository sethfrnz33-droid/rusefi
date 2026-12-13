#pragma once
#include <stddef.h>
#include <stdint.h>
#include "storage.h"
#include "nvs.h"
#include "nvs_flash.h"

namespace rusefi_esp32s3 {
// Explicitly initialized, dedicated calibration partition. Caller serializes
// operations and supplies the board's stopped-engine flash permission check.
// Not registered or enabled by default. No erase/reformat fallback.
class NativeNvsStorage final : public SettingStorageBase {
public:
    using WritePermission = bool (*)();
    explicit NativeNvsStorage(WritePermission permission) : permission_(permission) {}
    esp_err_t init() {
        const auto result = nvs_flash_init_partition("rusefi_cfg");
        ready_ = result == ESP_OK;
        return result;
    }
    bool isReady() override { return ready_; }
    bool isIdSupported(size_t id) override { return key(id) != nullptr; }
    StorageStatus store(size_t id, const uint8_t* ptr, size_t size) override {
        const auto* name = key(id);
        if (!name) return StorageStatus::NotSupported;
        if (!ready_ || !permission_ || !permission_()) return StorageStatus::NotAvailable;
        if (!ptr || !size) return StorageStatus::Failed;
        nvs_handle_t handle;
        auto err = nvs_open_from_partition("rusefi_cfg", "settings", NVS_READWRITE, &handle);
        if (err != ESP_OK) return status(err);
        err = nvs_set_blob(handle, name, ptr, size);
        if (err == ESP_OK) err = nvs_commit(handle);
        nvs_close(handle);
        return status(err);
    }
    StorageStatus read(size_t id, uint8_t* ptr, size_t size) override {
        const auto* name = key(id);
        if (!name) return StorageStatus::NotSupported;
        if (!ready_) return StorageStatus::NotAvailable;
        if (!ptr || !size) return StorageStatus::Failed;
        nvs_handle_t handle;
        auto err = nvs_open_from_partition("rusefi_cfg", "settings", NVS_READONLY, &handle);
        if (err != ESP_OK) return status(err);
        size_t actual = 0;
        err = nvs_get_blob(handle, name, nullptr, &actual);
        if (err == ESP_OK && actual != size) err = ESP_ERR_NVS_INVALID_LENGTH;
        if (err == ESP_OK) {
            err = nvs_get_blob(handle, name, ptr, &actual);
            if (err == ESP_OK && actual != size) err = ESP_ERR_NVS_INVALID_LENGTH;
        }
        nvs_close(handle);
        return status(err);
    }
    StorageStatus format() override { return StorageStatus::NotSupported; }
private:
    static const char* key(size_t id) {
        switch (id) {
            case EFI_SETTINGS_RECORD_ID: return "primary";
            case EFI_SETTINGS_BACKUP_RECORD_ID: return "backup";
            case EFI_LTFT_RECORD_ID: return "ltft";
            case EFI_SECOND_TABLES_RECORD_ID: return "tables";
            case EFI_LUA_PAGE_RECORD_ID: return "lua";
            case EFI_TOOTH_PROFILE_RECORD_ID: return "tooth";
            case EFI_VR_MODEL_RECORD_ID: return "vr";
            default: return nullptr;
        }
    }
    static StorageStatus status(esp_err_t err) {
        switch (err) {
            case ESP_OK: return StorageStatus::Ok;
            case ESP_ERR_NVS_NOT_FOUND: return StorageStatus::NotFound;
            case ESP_ERR_NVS_INVALID_LENGTH:
            case ESP_ERR_NVS_TYPE_MISMATCH: return StorageStatus::IncompatibleVersion;
            default: return StorageStatus::Failed;
        }
    }
    WritePermission permission_;
    bool ready_ = false;
};
}
