# Native calibration storage adapter — host verification

The ESP32-S3 backend implements the original rusEFI SettingStorageBase API using ESP-IDF NVS blob operations in a dedicated `rusefi_cfg` partition, namespace `settings`. It does not erase, silently format, or report successful writes on an NVS failure. Seven independent record keys preserve the existing record IDs. The caller must serialize operations and supply a real flash-write permission check; the adapter is not registered in the running engine. Existing rusEFI CRC/version validation remains unchanged.

Verified on the local Linux host using the actual rusEFI storage.h interface and a deliberately simulated SDK API. Command from repository root:

```sh
g++ -std=c++20 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer -Iesp32s3/runtime/nvs_host_test -Ifirmware/hw_layer/ports/esp32s3 -Ifirmware/controllers esp32s3/runtime/nvs_host_test/test.cpp -o /tmp/s3-nvs-test && /tmp/s3-nvs-test
```

Exit 0: NVS ADAPTER HOST PASS | all 7 records, failure propagation, no erase, reopen and length checks. All four Git blob IDs matched the locally compiled source and test files. Mock reopen and failed-commit behavior are API-level tests, not proof of physical persistence or NVS power-failure atomicity.

Open: native storage manager/mailbox integration, dedicated partition size based on exact generated record sizes and rewrite headroom, real SDK compile, burn/read/reboot and interrupted-write tests, stopped-engine flash scheduling and engine startup interlock. Do not enable configuration storage until these are validated. No hardware was flashed; no GitHub Actions used. ESP-EMU 1.5.0 recovered from Library and executes locally; first segments of pinned ESP-IDF and Xtensa compiler archives remain unavailable.
