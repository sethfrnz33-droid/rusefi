# ESP32-S3 native NVS real-SDK reboot regression

Verified with the restored original ESP-IDF 5.3.1 and Xtensa GCC 13.2.0 archives. Both complete archives match the R79 pinned SHA-256 values. The SDK archive has the previously documented malformed NimBLE symlink; this fixture does not use NimBLE. The local SDK's Python dependency check was satisfied by installing the archived wheels and copying the installed argcomplete 3.6.2 Python package and metadata. No application dependencies were mocked.

The standalone fixture uses the actual native_nvs_storage.h Git blob ea52a9411ab2b72718139c8451e96b94769a1e34 and main.cpp Git blob c92774f6f2f4890124d98c9e0717e2d5ba33f19c. The real ESP-IDF NVS API compiled and linked successfully. ESP-EMU 1.5.0 exited zero after:
```
NVS WRITE PASS | 21 record writes; rebooting
NVS REAL SDK REBOOT PASS | all 7 records
```
Seven independent synthetic records (64 KiB primary, 64 KiB backup, 8 KiB LTFT, 16 KiB tables, 8 KiB Lua, 4 KiB tooth and 4 KiB VR) were written and overwritten three times, checked immediately, and checked again after esp_restart(). The wrong-length read and denied write checks passed. The dedicated 1 MiB partition and synthetic sizes are fixture choices, not finalized production sizing.

ELF SHA-256: 67032394e2011ba8367d663dc4207b9ea8232f735b30c231539682188f7e33b8
Merged image SHA-256: a195f7380330a50b03103ebb0025130ad1729ada87470588b9e82322e9421d4c
UART log SHA-256: ddb31a33b86ec0bacccd662199bcc1bfdd3d73a9b3a9cf6b70ea46348fe595fe

Reproduce from this directory with an exported ESP-IDF 5.3.1 environment:
```sh
idf.py -B build set-target esp32s3
idf.py -B build build
python -m esptool --chip esp32s3 merge_bin --flash_mode dio --flash_size 16MB -o build/merged.bin 0x0 build/bootloader/bootloader.bin 0x8000 build/partition_table/partition-table.bin 0x10000 build/native_nvs_test.bin
esp-emu --chip esp32s3 --firmware build/merged.bin --exit-on 'NVS REAL SDK REBOOT PASS'
```

The original R68 source plus overlay also successfully configured the complete 421-source manifest with this SDK. Its partial rebuild is not a current-branch build: local R68 files lack subsequent R69+ changes and the environment cannot resolve GitHub directly. No full-engine runtime claim follows from this storage regression. Storage-manager integration, physical flash timing, interrupted-write behavior, exact production record sizes and runtime interlocks remain open. Emulator-only fixture; never flash to an ECU.
