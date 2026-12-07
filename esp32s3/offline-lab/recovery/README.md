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

### Smaller incremental transfer option

The separately supplied 672,035-byte incremental ZIP contains only the three unique R79 recovery assets (working overlay, overlay inventory and historical lab support), the manifest and packing scripts. Use `prepare_assets.py --assets /path/to/existing/original/archives --repo /path/to/asset-branch-checkout` from the extracted ZIP; repeat --assets for separate archive folders. This checks every original file's size and SHA-256 before producing the exact 1,857 chunks, refuses to overwrite an existing chunk tree and verifies the resulting manifest. Tested locally using the ten original uploaded archives: all 1,871 generated files (including manifests) match the previous staged files byte for byte. No large duplicate downloads are necessary if those originals are still available. The binary payload has not yet been uploaded. Review third-party redistribution terms before pushing.
