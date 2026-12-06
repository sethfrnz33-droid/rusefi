# Offline ESP32-S3 development package — R45

The uploaded Linux x86_64 bundle is based on rusEFI commit `5ea075b32b9f5c20c196d4967c196fa94367b4c9` and ESP-IDF v5.3.1-dirty. All 14 file parts and 11 reconstructed archive hashes matched the user-provided manifest on 2026-12-06. The inventory below records the verified archive set. Large binary files are intended as GitHub release assets rather than committed Git objects; this commit does not contain those assets. No GitHub Actions is required.

## Local emulation evidence

Espressif esp-emu v1.4.0 executed the uploaded, unmodified merged R45 image on Linux x86_64. Observed multicore boot, 16 MB flash, 8 MB octal PSRAM (memory test passed), application version `5ea075b`, virtual `rusEFI-S3` AP and TCP listener on port 29001. The following preliminary checks passed: 4070 original engine calculations; 2036 fuel/dwell/advance/trim; 2760 injector math; 1806 dual TLE8888 synthetic protocol; 164 initialization/watchdog; 62808 waveform; 37728 RPM; 455312 runtime decoder/RPM; 12490 unattached GPIO queue; 10848 crank/cam phase correction. The run was deliberately bounded to eight host seconds. Full scheduler and TCP regression completion and offline rebuilding are not yet established. No physical engine output is configured. The emulator reported PSRAM timing tuning fallback before passing its memory test; emulated timing does not certify hardware performance.

## Verified package inventory

```json
{
  "format": 1,
  "emulator": "v1.4.0",
  "architecture": "Linux x86_64",
  "repo_head": "5ea075b32b9f5c20c196d4967c196fa94367b4c9",
  "idf_version": "ESP-IDF v5.3.1-dirty",
  "source_snapshot": "Working-tree contents of tracked files; may differ from HEAD. Existing built firmware may predate the source snapshot.",
  "archives": [
    {
      "filename": "01-ESP32-S3-BOOT.zip",
      "bytes": 13184270,
      "sha256": "1a29dac695df0e60cc379fdd53bb53a7eb605bbcf895824e8fa33c12a533967b",
      "parts": [
        {
          "filename": "01-ESP32-S3-BOOT.zip",
          "bytes": 13184270,
          "sha256": "1a29dac695df0e60cc379fdd53bb53a7eb605bbcf895824e8fa33c12a533967b"
        }
      ]
    },
    {
      "filename": "02-rusefi-source.tar.gz",
      "bytes": 54807379,
      "sha256": "d92c8f178663a102e8582b5b94c71460f91cf86edbe2d6c9ebfd1ff2c0b44403",
      "parts": [
        {
          "filename": "02-rusefi-source.tar.gz",
          "bytes": 54807379,
          "sha256": "d92c8f178663a102e8582b5b94c71460f91cf86edbe2d6c9ebfd1ff2c0b44403"
        }
      ]
    },
    {
      "filename": "03-esp-idf-source.tar.gz",
      "bytes": 119648162,
      "sha256": "7b1a98da97d930e83390e605b3e1595a3eae5b51b8be6d82fb82dc945e11e07f",
      "parts": [
        {
          "filename": "03-esp-idf-source.tar.gz.part001",
          "bytes": 100663296,
          "sha256": "293ad077b0de4b2794999c2e4c29873c464af6d4c0b2ebfa4ee5fa867f1745cd"
        },
        {
          "filename": "03-esp-idf-source.tar.gz.part002",
          "bytes": 18984866,
          "sha256": "6bb253b6f59fcdaefe7786058f681ef51aa7e23c56241bae1e1ac56a86a44205"
        }
      ]
    },
    {
      "filename": "xtensa-esp-elf-gdb-14.2_20240403-x86_64-linux-gnu.tar.gz",
      "bytes": 31010320,
      "sha256": "9d68472d4cba5cf8c2b79d94f86f92c828e76a632bd1e6be5e7706e5b304d36e",
      "parts": [
        {
          "filename": "xtensa-esp-elf-gdb-14.2_20240403-x86_64-linux-gnu.tar.gz",
          "bytes": 31010320,
          "sha256": "9d68472d4cba5cf8c2b79d94f86f92c828e76a632bd1e6be5e7706e5b304d36e"
        }
      ]
    },
    {
      "filename": "xtensa-esp-elf-13.2.0_20240530-x86_64-linux-gnu.tar.xz",
      "bytes": 112073272,
      "sha256": "fcef03d87eac44c0dbee2bbee98443ed2fcf82720dcd8ebfe00640807b0f07c2",
      "parts": [
        {
          "filename": "xtensa-esp-elf-13.2.0_20240530-x86_64-linux-gnu.tar.xz.part001",
          "bytes": 100663296,
          "sha256": "4b3fdd74c2367658fb1b11f8b9e80bed8f89808cf5c16cdc41d1eb1227a19e66"
        },
        {
          "filename": "xtensa-esp-elf-13.2.0_20240530-x86_64-linux-gnu.tar.xz.part002",
          "bytes": 11409976,
          "sha256": "323741a26c94dfb7c697d0fbd41edc75d20925e2f5efc25533376373bdbbb17a"
        }
      ]
    },
    {
      "filename": "riscv32-esp-elf-13.2.0_20240530-x86_64-linux-gnu.tar.xz",
      "bytes": 145544808,
      "sha256": "f69a491d2f42f63e119f9077da995f7743ea8e1bf6944166a42a312cf60728a8",
      "parts": [
        {
          "filename": "riscv32-esp-elf-13.2.0_20240530-x86_64-linux-gnu.tar.xz.part001",
          "bytes": 100663296,
          "sha256": "f5c760913d4f464b63d5b83cca6db22fc072b2aaf3851d618529c17b08528860"
        },
        {
          "filename": "riscv32-esp-elf-13.2.0_20240530-x86_64-linux-gnu.tar.xz.part002",
          "bytes": 44881512,
          "sha256": "a0107647ca96f265a742dfa2ba0c981d1c90662d46237c54294efa4511038aa6"
        }
      ]
    },
    {
      "filename": "esp32ulp-elf-2.38_20240113-linux-amd64.tar.gz",
      "bytes": 11138071,
      "sha256": "d13a808365b78465fa6591636dfbbb9604d9d15a397c3d9cd22626d54828ac2c",
      "parts": [
        {
          "filename": "esp32ulp-elf-2.38_20240113-linux-amd64.tar.gz",
          "bytes": 11138071,
          "sha256": "d13a808365b78465fa6591636dfbbb9604d9d15a397c3d9cd22626d54828ac2c"
        }
      ]
    },
    {
      "filename": "openocd-esp32-linux-amd64-0.12.0-esp32-20240318.tar.gz",
      "bytes": 2252682,
      "sha256": "cf26c5cef4f6b04aa23cd2778675604e5a74a4ce4d8d17b854d05fbcb782d52c",
      "parts": [
        {
          "filename": "openocd-esp32-linux-amd64-0.12.0-esp32-20240318.tar.gz",
          "bytes": 2252682,
          "sha256": "cf26c5cef4f6b04aa23cd2778675604e5a74a4ce4d8d17b854d05fbcb782d52c"
        }
      ]
    },
    {
      "filename": "esp-rom-elfs-20240305.tar.gz",
      "bytes": 3258247,
      "sha256": "a26609b415710f0163d785850c769752717004059c129c472e9a0cbd54e0422c",
      "parts": [
        {
          "filename": "esp-rom-elfs-20240305.tar.gz",
          "bytes": 3258247,
          "sha256": "a26609b415710f0163d785850c769752717004059c129c472e9a0cbd54e0422c"
        }
      ]
    },
    {
      "filename": "cpython-3.11.18+20261201-x86_64-unknown-linux-gnu-install_only.tar.gz",
      "bytes": 49285206,
      "sha256": "5d3be3d499b5b68b95f06e310a1d79fddaad5012b0b657f292e649bda355b749",
      "parts": [
        {
          "filename": "cpython-3.11.18+20261201-x86_64-unknown-linux-gnu-install_only.tar.gz",
          "bytes": 49285206,
          "sha256": "5d3be3d499b5b68b95f06e310a1d79fddaad5012b0b657f292e649bda355b749"
        }
      ]
    },
    {
      "filename": "linux-python-dependencies.zip",
      "bytes": 13334278,
      "sha256": "dab415dec977b9bb0353a2b68f2485a4f5eb4d9013857d3d42e6e199ea22f62a",
      "parts": [
        {
          "filename": "linux-python-dependencies.zip",
          "bytes": 13334278,
          "sha256": "dab415dec977b9bb0353a2b68f2485a4f5eb4d9013857d3d42e6e199ea22f62a"
        }
      ]
    }
  ],
  "completed": true,
  "unresolved_python_packages": []
}
```
