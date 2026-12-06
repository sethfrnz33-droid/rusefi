# R45 harsh transport regression and R46 sensor integration

ESP-EMU v1.4.0 on local Linux, no GitHub Actions. R45 merged image SHA-256 5a26a81621dfecc91bdfdd25203595306fb27ad9abf8a16ee2314d5848f1836d. Seed 45, 115.251 host seconds, 7200 valid telemetry responses, 3649 polls during the continuous stage. 119 recovered faults: 12 each of fragmentation, burst, bad CRC, bounds, idle, reconnect, truncated stream, invalid length, delayed reads; 11 partial-frame timeouts. Stage 8, one boot, 192000 continuous events, 2.00 us maximum virtual lateness, zero events >5 us; both ramps passed 2880 edges each. Stepped peak phase error 15.900 deg, smooth peak 5.702 deg. Application/TCP faults over emulated Wi-Fi, not physical RF interference or packet loss.

R46 adds original linear_func.cpp, resistance_func.cpp and identity_func.cpp. Native build and emulator startup passed 5076 converter assertions. Merged image SHA-256 6db95961188f6f5a80beaacc43c1dc4943a7498d87b3907ffd70f1b0bba77299. The emulator deliberately exited at the new startup test marker; full R46 regression pending. Bench diagnostic adapters are not production sensor diagnostics. No physical outputs.

## Source audit (R45)

Counts from compile_commands.json versus the uploaded source tree, including optional and platform-specific files. Not completion percentages; compiled paths can have bench-only exclusions.

| Directory | Compiled | Present |
|---|---:|---:|
| controllers/algo | 4 | 34 |
| controllers/core | 1 | 4 |
| controllers/math | 1 | 9 |
| controllers/trigger | 23 | 26 |
| controllers/engine_cycle | 0 | 9 |
| controllers/actuators | 0 | 14 |
| controllers/sensors | 0 | 28 |
| controllers/can | 0 | 16 |
| controllers/lua | 0 | 16 |
| controllers/modules | 0 | 20 |
| controllers/tcu | 0 | 8 |
| controllers/system | 2 | 9 |
| controllers/gauges | 0 | 3 |
| console | 0 | 22 |
| hw_layer | 3 | 124 |
| init | 0 | 20 |
| util | 2 | 16 |

Every module requires explicit dependency classification and testing, including platform-specific substitutions where appropriate. Missing foundations: sensor registry, generated configuration, production engine object, event lifecycle, production TunerStudio and HAL. R46 only adds three converter translation units, not the whole sensor subsystem.
