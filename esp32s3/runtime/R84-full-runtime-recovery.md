# R84 — recovered full-runtime regression

## Build and scope

Restored the checksum-verified ESP-IDF 5.3.1 and Xtensa GCC 13.2.0 archives. Applied the R69–R77 changes to the recovered R68 source snapshot; verified all 41 changed application/build files against their Git blobs, plus the six runtime fixture files. Unchanged snapshot files were not individually compared against Git. No GitHub Actions or physical ECU used.

With RUSEFI_FULL_ENGINE_SOURCE_SET=ON and RUSEFI_NATIVE_TS_AUDIT=ON, the final Ninja build returned zero and all 428 expected objects were present (421 original application sources, seven native support sources). The original SDK foundation, bootloader and partition table also built. Linked three separate offline images from the full object set plus fixture objects, using the SDK link command with its main component replaced. All three linked and merged successfully.

## Results in ESP-EMU 1.5.0

### TCP: PASS
- Native TunerStudio ABI: 52 fragments, 2248 bytes.
- Real signature, five calibration pages, CRC, bounds, rejection of unknown/write operations, recovery and reconnects.
- 2270 checks passed; 256 telemetry polls; elapsed virtual time 2559094 us; mean/max latency 577/784 us.
- Startup windows: fast/slow/main callbacks 196/19/1000 and 197/20/1000.
- During TCP load: 504/51/2559 fast/slow/main callbacks.
- Loopback transport only, not physical Wi-Fi. No tune writes permitted in this audit.

### Ideal timestamp ramp: FAIL
- 600 RPM: reported 600, sync=1, overdue=0.
- 1500 RPM: reported 1500, sync=1, overdue=1.
- 3000 RPM: reported 3000, sync=1, overdue=49.
- 9000 RPM: reported 8999, sync=1, overdue=252.
- Ramp overdue counts: 0, 28, 463 respectively.
- 282 ramp cycles; 32712 ramp edges; 46632 total edges; 793 overdue phases.
- Explicit assertion: synthetic feeder missed a subsequent phase deadline.
- Emulator exit on failure marker is not a test pass; firmware aborted.

### Observed dispatch timestamp ramp: FAIL
- 600 RPM: reported 599, sync=1, 3480 edges, max lateness 621 ticks, overdue=0.
- During first acceleration ramp at virtual time 6840 ms: C9002 primary trigger error, then assertion "shaft synchronization during ramp".
- Firmware aborted; no claim of high-RPM real-time correctness.

## Evidence SHA256

| Artifact | SHA256 |
|---|---|
| sdkconfig.h | 6eba9da183c1d20830915a4216ed744141dab499279a14b31865df3f8fa3c8c1 |
| tcp ELF | 737f02d0a805273ddc6f0e9dbb46d162a28d87e2abf3c8c51be9e549aef395df |
| tcp merged | 1aa0be14b3805ce83fb3f37e42078311663229c6907ed8aff0d492f7596ee58b |
| tcp UART | 175d7c870ae559cc1f1c31f5650861d8db599e474fa64e46a0c0ae58d02e09c1 |
| ideal load ELF | 042ffd22c84b7bdf83f5cfac1331c4c29d751b41fe4d5b4399b3b4375e82fc57 |
| ideal load merged | a808c2e8161e294dbbb4b4bde4475d595c297aea67ec76b48ba5be7db88a2bd7 |
| ideal load UART | e6f7a59cfdcba9255b15dd794722963ba85388fab21dac8c29c00f869c49296f |
| dispatch ELF | 725a415882c4a823005bc82380caffa4c8b9db15eb3935743e526a3931643e28 |
| dispatch merged | 11b83b893997c4ba375a8347c2145699d81c3a6974b1e42ed6774ecf7de5c3ec |
| dispatch UART | eef3d287dd04bafe5ef1d4f7907366951c086a04fb344b9bcaac58519270f447 |

## Remaining work

The task-based synthetic feeder uses ESP timer wakeups and can miss successive phase deadlines. A separate hardware-timestamp capture/queue path with measured capture and delivery latency should be investigated; the failing fixture does not by itself establish physical GPIO timing. Preserve trigger error checks. No production source change or engine readiness claim is made in this audit. Native storage-manager integration (distinct from standalone NVS persistence tests), production I/O and hardware validation remain outstanding.
