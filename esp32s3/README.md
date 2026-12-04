# rusEFI ESP32-S3 N16R8 — experimental R8 bench port

This branch is based on upstream rusEFI commit 9b9f55acc1b73cc7795b661e04a15adf10b5bf9e. It contains the R8 bench build sources, not production ECU firmware. Existing host test fixtures and original R8 documentation are available in the cumulative R8 overlay archive.

## Build

Initialize the original libfirmware submodule and use ESP-IDF 5.4.x:

```bash
git submodule update --init --recursive firmware/libfirmware
bash esp32s3/build-n16r8.sh
```

GitHub Actions compiles the bench target on pushes to esp32s3-port and retains diagnostic logs and successful firmware artifacts.

The bench exercises the original scheduler, engine calculation modules, synthetic trigger waveform generation, runtime trigger decoder and RPM calculations. It has no physical engine outputs, real input capture, production ECU configuration, fuel or ignition execution, or TunerStudio transport. Successful target compilation is not evidence of safe vehicle operation.
