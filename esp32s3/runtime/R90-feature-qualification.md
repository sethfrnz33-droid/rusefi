# R90 — feature qualification and remaining production boundaries

Source review of the R89 branch, not a new build or test. The target is an offline full-engine audit (EFI_PROD_CODE=0, generated Proteus F7 configuration ABI). 421 application and seven native support object inputs compile; that count does not establish that every conditional feature body compiled or ran.

| Feature | Verified source/build boundary | Required qualification before claiming support |
|---|---|---|
| GDI | Manifest includes mc33816.cpp, PT2001 library and sample data; native target does not explicitly enable EFI_MC33816; mc33816.cpp guards implementation with EFI_MC33816 | Native driver and board integration, independent hardware protection, bench validation; no GDI support claim |
| High pressure fuel pump | EFI_HPFP=1; production shaft-dependent path has EFI_PROD_CODE guard | Validate native sensor and actuator integration independently |
| MAP averaging | Source included; EFI_MAP_AVERAGING and MODULE_MAP_AVERAGING guard; R89 startup explicitly reports unavailable | Enable and qualify native input path and module |
| Software knock | Source included; EFI_SOFTWARE_KNOCK guard | Native sample acquisition and processing qualification |
| SENT | Decoder source included; hardware capture guarded by EFI_PROD_CODE, EFI_SENT_SUPPORT and HAL_USE_ICU | Native capture and decoder integration |
| SD logging | EFI_FILE_LOGGING=1; physical card writer guarded by EFI_PROD_CODE | Native storage transport and logging regression |
| TunerStudio | Original protocol read-only offline TCP regression passed; R89 original storage manager saves and restores validated tune | Wire-level write/burn and recovery qualification |
| CAN | Native TWAI source compiles; offline board mapping explicitly unavailable | Board and physical bus validation |
| Injector/ignition/ETB | Original control source present; offline fixtures never drive physical outputs | Native I/O and measured timing, independent protection |
| VVT, boost, launch, idle, anti-lag, alternator, TCU, LTFT, Lua | Explicitly selected by compile definitions | Separate module behavior and integration regressions; no blanket functional pass |

R83 hardware architecture is provisional and specifies protected low-side stages, not a validated GDI power stage. R89 storage persistence does not remove R85/R86 timing failures. Preserve existing test gates and avoid enabling physical actuation in the offline fixtures. Production feature qualification must track compile, link, offline behavior, and hardware validation separately. No new firmware compiled or flashed in this source-review revision.
