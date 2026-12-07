# Recovered bench replay and full-engine trigger fixture correction

## Actual execution, recovered older bench image
ESP-EMU 1.4.0, --chip esp32s3, --psram-size 8M, virtual Wi-Fi TCP; seed 45; 180 s host timeout. Boot ZIP SHA256 1a29dac695df0e60cc379fdd53bb53a7eb605bbcf895824e8fa33c12a533967b, source archive d92c8f178663a102e8582b5b94c71460f91cf86edbe2d6c9ebfd1ff2c0b44403; both match uploaded manifest. Existing merged-binary.bin SHA256 ded0fb21c3086ac2dd51201b5c36e71447dde1a51c8747660840b50d765a0512. Snapshot BUILD-INFO names 5ea075b32b9f5c20c196d4967c196fa94367b4c9 but explicitly warns image may predate source. Do not claim it is R83 or a fresh build.

First attempt (60s host timeout): incomplete, 139471 events observed, 3765 valid polls. Second run (180s timeout): passed at 115.371 host seconds. Actual selected UART lines (ANSI stripped):

```
I (72187) rusEFI: Wi-Fi load | polls=3649 | mean=60.82/s | minimum 1s window=0 | full windows=60
I (72187) rusEFI: CONTINUOUS PASS | events=192000 | max=2.00 us | >5us=0 | >10us=0 | output polls=3649 | math batches=6004
I (82647) rusEFI: CALCULATED V8 PASS | edges=3200 | 1000-12000 RPM | max edge late=2.00 us | max pulse error=1.25 us
I (97287) rusEFI: LIVE V8 PASS | teeth=1656 | batches=9 | edges=288 | max RPM error=0.120% | tooth late=3.00 us | output late=5.75 us | pulse error=4.75 us | queue peak=23
I (103337) rusEFI: CONTINUOUS V8 RAMP PASS | teeth=2484 | cycles/channel=90 | edges=2880 | max RPM error=5.450% | end phase error=15.198 deg
I (109467) rusEFI: CONTINUOUS V8 RAMP PASS | teeth=2484 | cycles/channel=90 | edges=2880 | max RPM error=0.624% | end phase error=5.179 deg
I (109467) rusEFI: BENCH PASS | callbacks=300 | max lateness=2.00 us | free internal heap=110312 | free PSRAM=8385720
TCP FAULT REGRESSION PASS
```

Actual runner result:
```json
{"passed":true,"image_sha256":"ded0fb21c3086ac2dd51201b5c36e71447dde1a51c8747660840b50d765a0512","seed":45,"fault_counts":{"valid_polls":7196,"fragment":12,"burst":12,"bad_crc":12,"bounds":12,"idle":12,"reconnect":12,"truncated":12,"invalid_length":12,"backpressure":12,"partial_timeout":11},"polls_by_stage":{"2":27,"3":211,"4":364,"5":562,"6":10,"7":6020,"8":2},"last_telemetry":[109,9000,455312,300,8,110312,8385720,8,7256,2760,2800,8000,8,192000,8,0,0,6004,3649,3762],"wall_seconds":115.371}
```

These are reduced bench/dummy events, not a physical injection measurement or full runtime qualification. Phase errors 15.198 and 5.179 degrees remain observed even though legacy bench accepted them. Average telemetry is not 100 Hz under fault injection; zero-poll windows include intentional outages. No RF, sensor/VVT hardware or cycle-accurate timing claim.

## Full-engine fixture changes (not rebuilt)
- 532e0fa8c379229af983791a8d7b67eb0a8ebeba: replace instantaneous stage steps with <=1% speed change per revolution; record overdue feeder phases and fail if any; require synchronization during ramp and steady run. Prior C9007 could arise from the abrupt speed step independent of CPU overload; cause not proven. Still an ideal-timestamp synthetic feeder, explicitly not physical capture.
- e39d2f08941cf9e84747d4e8cfc62e5d5cddb982: retain bounded telemetry request budget for longer ramp.
- bb1ec94011c21faeba1ac3aaacfd62dba803156a: fail on unexpected C9000-C9009/C9011/C9012 in clean running replay.
- Host arithmetic independently checked each ramp increment and termination: 98,72,112 revolutions, 282 total, 9.7916625 s virtual ramp time (360 degree wheel) plus 5 s steady. No Xtensa compilation or full runtime execution of the new changes.

## Remaining blocker
Recovered boot ZIP, source and R79 overlay from library. Missing first pieces of SDK and Xtensa compiler archives: 03-esp-idf-source.tar.gz.part001 and xtensa-esp-elf-13.2.0_20240530-x86_64-linux-gnu.tar.xz.part001; only second pieces found. Direct Git DNS unavailable. Restore exact assets and run new fixture, then address actual feeder backlog and timing faults with independent GPIO capture and full feature workload, per FULL_ENGINE_STRESS_QUALIFICATION.md. No production changes, protections unchanged. 
