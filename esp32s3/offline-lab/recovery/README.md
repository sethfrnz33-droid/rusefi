# R79 offline lab recovery

Firmware baseline: 8bfa0ede461bd1551a96cb10e793a0019fba35ae (R78). This directory holds the verified replay and chunk pack/restore tools, environment settings, expected asset manifest and replay evidence. The R78 working laboratory can be rebuilt from the uploaded source snapshot and its 245-path working-tree overlay, with the original compiler/SDK/Python/emulator archives. No production firmware or flash procedure is supplied.

**Asset status: NOT uploaded by the connector.** The binary payload is staged separately as 1,857 ordinary text blobs. Until every chunk appears on the asset branch and passes reconstruction, this manifest is not proof of a complete GitHub backup. Direct Git DNS failed in the current offline container; connector text writes work but cannot consume local binary files directly.

Asset branch: `esp32s3-offline-assets`. Extract all five staged ZIPs into the repository root on a networked machine, on that branch, and commit `esp32s3/offline-lab/recovery/chunks/`. Review third-party redistribution terms before publishing binary tool distributions to a public repository. Do not use Git LFS for the chunks.

Every full 192 KiB raw chunk is 265,594 bytes of wrapped ASCII base64. A synthetic blob of exactly that text length was created and read back through the connector without alteration. The 13 actual assets (363,899,688 bytes total) were locally chunked and reconstructed with every chunk and complete-file SHA-256 checked. The expected asset manifest is stored independently in this directory; the pack's own manifest must match it before reconstruction. Large chunk reads may need line ranges to transfer into a new executor; connector-to-executor bulk transfer itself has not been verified.

From a Git checkout with the actual asset branch present:
```sh
cd esp32s3/offline-lab/recovery
cmp expected-assets.json chunks/manifest.json
python3 chunks.py restore chunks /tmp/restored-assets
```

The restored base archive is rooted at rusefi/. Extract it into a new lab directory and extract r78-working-overlay.tar.gz into its rusefi/ directory. overlay-info.json inventories all added/changed files against the base; no removed files. The overlay includes the pinned application source files and exact runtime SDK config. The earlier R68 overlay and pinned dependency ZIP are also archived for provenance. Concatenate the SDK and Xtensa split parts in numeric order before extracting. The original BOOT ZIP contains the ESP-EMU distribution; the Python archive and dependency wheel ZIP are the exact Linux x86_64 inputs. lab-replay-support.tar.gz contains the historical local command scripts, environment, SDK config and binary bootloader/partition files. R69's original SDK extraction reported one malformed NimBLE symlink and a Python dependency preflight issue (missing argcomplete metadata); these remain documented limitations. Do not infer a full ESP-IDF installation from the archive alone.

For an already restored /tmp/lab with the compatible configured build trees:
```sh
source esp32s3/offline-lab/recovery/env.sh
python esp32s3/offline-lab/recovery/replay.py --root /tmp/lab/rusefi --build /tmp/lab/build-ts --sdk /tmp/lab/build-full --emu /tmp/lab/esp-emu-1.4.0-x86_64-unknown-linux-gnu/esp-emu --out /tmp/r79-replay --mode load
```
The replay tool actually rebuilt/relinked the loaded regression and reproduced the R78 ELF, merged image and UART log byte-for-byte. Other supported modes are tcp, sweep and trigger; they were not rerun through this new wrapper. A clean environment restore/rebuild has not been tested in this pass. No production board, RF or physical output tests. Never flash the offline fixture.

## Fresh SDK configuration and observed-dispatch regression

The new optional `--configure` mode bootstraps empty build directories with an exported ESP-IDF environment, selecting ESP32-S3, the full 421-source set and native TunerStudio audit. It does not install the SDK or retrieve missing submodules, and a clean configure may expose additional dependencies compared with the historical restored working tree. For example, from the repository root in a Linux IDF 5.3.1 environment with initialized pinned submodules:

```sh
python3 esp32s3/offline-lab/recovery/replay.py --root "$PWD" --build /tmp/s3-full --sdk /tmp/s3-full --emu /path/to/esp-emu --out /tmp/s3-dispatch --mode dispatch --configure
```

The dispatch mode retains the R78 load test's original engine and TCP client but uses the observed task dispatch timestamp instead of the ideal scheduled timestamp for each waveform phase. It rejects early and nonmonotonic dispatch, missed subsequent phase deadlines and unexpected tooth diagnostics, and requires a distinct completion marker. Existing `load` mode preserves the ideal-timestamp comparison. Observed task dispatch is not physical GPIO capture, and this test does not establish physical ignition or injection timing. Both new options are source-only changes; not cross-compiled or executed against the full engine yet. Never flash the offline image.
