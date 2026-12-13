# R85 — independent trigger capture under full-engine TCP load

Retained the R84 428 compiled object set (421 original application and seven native support inputs). Compiled the new owner, relinked the entire offline engine against ESP-IDF 5.3.1 and ran ESP-EMU 1.5.0. No production firmware change or physical I/O.

The source now precomputes the 46,632-phase default waveform with the existing 1% per-revolution ramps. An independent 4 MHz GPTimer on core 0 delivers an ISR timestamp from the shared engine clock through a bounded 128-entry FreeRTOS queue to the original engine on core 1. The source timer's own count measures completion against the next source deadline, avoiding accumulated error from subtracting two separately started timers. The timestamp supplied to the decoder is the observed ISR timestamp, not an ideal target. This is simulated timer capture, not an electrical-edge latch or physical GPIO/VR validation.

## Experiments
- Original R84: 793 overdue phases with ideal timestamps; actual task-dispatch timestamps lost sync during first ramp.
- Independent source, consumer priority 23: all 46,632 edges, no source fault, no sync loss; 53 completion misses.
- Consumer priority 24: six completion misses. Instrumented repeat: seven misses, all near high RPM, maximum excess 17 ticks (4.25 us).
- Alternate single-producer/single-consumer notification ring: ten misses; rejected in favor of tested FreeRTOS queue. Xtensa std::atomic<unsigned> does not report always-lock-free; the experiment used only loads/stores and the object had no unresolved atomic symbols. Not merged.

## Instrumented retained fixture
600/1500/3000/9000 RPM: reported 599/1499/2997/8979, synchronization maintained. All 46,632 phases and edges complete; queue peak 1, no source fault, no unexpected tooth diagnostics. Maximum GPTimer ISR lateness 26 ticks (6.5 us); maximum capture-to-consumer start 451 ticks (112.75 us), cumulative across all speeds. Seven next-phase completion deadline violations (two during final ramp, five at 9000 RPM), maximum excess 17 ticks. After trigger stop, original stopped-engine timeout passed and the concurrent TCP fixture completed 1685 CRC-checked polls with matches at every steady stage and stop (290/120/60/44/1); maximum TCP response 1372 us. Original main and fast callbacks continued. Strict final deadline assertion deliberately failed; emulator exit on abort marker is not a pass.

Retained owner blob: 58364be99ed604545711e467dae2b7fe9213c19d (matches local tested file).
Retained merged image SHA256: 631b404514a659d30ea74be84a0350fa701e14115417d4423bd46c2b5c327ca3.
UART SHA256: 9b90a7df9aa357081e9a95706a94121992db2113be83885ec30ce35e54f42a82.

The recovery replay wrapper now exposes mode capture; its new dispatch selection was source-reviewed but not rerun through the wrapper. Local builds used the restored SDK link command. Next: isolate the seven misses using scheduler/task latency tracing, qualify physical capture and output deadlines independently. Production storage-manager integration remains open. Do not flash the fixture.
