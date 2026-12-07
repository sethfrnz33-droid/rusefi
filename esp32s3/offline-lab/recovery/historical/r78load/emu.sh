#!/bin/bash
set -e
source /tmp/lab/env.sh
cd /tmp/r78load
while [ ! -f run.rc ]; do sleep 1; done
[ "$(cat run.rc)" = 0 ]
python -m esptool --chip esp32s3 elf2image --flash_mode dio --flash_size 16MB -o engine.bin engine.elf
python -m esptool --chip esp32s3 merge_bin --flash_mode dio --flash_size 16MB -o merged.bin 0x0 /tmp/lab/build-full/bootloader/bootloader.bin 0x8000 /tmp/lab/build-full/partition_table/partition-table.bin 0x10000 engine.bin
set +e
timeout 120 /tmp/lab/esp-emu-1.4.0-x86_64-unknown-linux-gnu/esp-emu --chip esp32s3 --firmware merged.bin --psram-size 8M --net user --exit-on 'TRIGGER TCP LOAD PASS' > emu.log 2> emu-host.log
echo $? > emu.rc
