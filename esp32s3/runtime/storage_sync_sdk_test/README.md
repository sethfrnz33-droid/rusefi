# R87 native storage synchronization test

Native ESP-IDF task-context mutex, RAII guard and bounded single-consumer mailbox. The mailbox tracks a claimed request before dequeue so a concurrent busy query does not see the dequeue-to-processing gap. It intentionally refuses ISR and scheduler-lock contexts. No production storage configuration is enabled by this change.

Build with the pinned ESP-IDF 5.3.1 / Xtensa 13.2.0 environment:

```sh
idf.py -B build set-target esp32s3
idf.py -B build build
python -m esptool --chip esp32s3 merge_bin --flash_mode dio --flash_size 16MB -o build/merged.bin 0x0 build/bootloader/bootloader.bin 0x8000 build/partition_table/partition-table.bin 0x10000 build/storage_sync_test.bin
esp-emu --chip esp32s3 --firmware build/merged.bin --exit-on 'STORAGE SYNC PASS'
```

Actual SDK build and ESP-EMU 1.5.0 run completed with exit code 0:
```
STORAGE SYNC PASS | FIFO 2016, full/empty, in-flight, cross-core mutex 4000
```
Exact tested source blobs: native_storage_sync.h 8c227db8b0aefc628b241a1abbc656ae2fdb2c2b, main.cpp f2b5b6d3ce3c2c9884315bc88839a49017566c9b.
ELF SHA256 087fab69d7f5d43cac2d629fde624be65d824e51d263b6ae6c4874bd0c1be211.
Merged image SHA256 10d0ede4f6c22c954e9aa41a38bd5e0046c73ac7ac39b61a06e1641e9e9a79f4.
UART SHA256 3a88bcd116db49746577cb6dfdecd7fe38e8cb5bf33cf783472648913b711b58.

This qualifies synchronization independently, not original storage-manager scheduling, tune persistence, ISR callers, production partition sizing, or physical ECU operation. The existing 421+7 full-engine object build has configuration storage disabled. Integration must preserve original validated burn semantics, publish pending work before mailbox completion, propagate failures for extra page writes, and retain the board flash/engine-start interlock. No new trigger timing claim.
