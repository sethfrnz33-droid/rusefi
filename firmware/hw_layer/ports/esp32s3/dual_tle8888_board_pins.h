#pragma once
#include <array>
#include <cstdint>

// Proposed ESP32-S3-WROOM-1 N16R8 custom board, not a DevKit pinout.
// Declarative mapping only. This header neither configures GPIO nor enables outputs.
namespace rusefi_esp32s3::dual_tle8888_board {
using Pins = std::array<int, 8>;
// IN1..4 = OUT1..4; IN5..8 = IGN1..4. Cylinders 1..4 and 5..8.
inline constexpr std::array<Pins, 2> direct{{
    {{4, 5, 6, 7, 8, 9, 10, 11}},
    {{12, 13, 14, 15, 16, 17, 18, 21}}
}};
inline constexpr int crank = 1, cam = 2;
inline constexpr int spiSck = 38, spiMosi = 43, spiMiso = 44;
inline constexpr std::array<int, 2> chipSelect{{41, 42}};
inline constexpr int canTx = 40, canRx = 39;
// Request only: external fail-safe circuitry independently owns actual
// INJEN/IGNEN and RST handling. No direct connection to enable pins implied.
inline constexpr int armRequest = 47;
inline constexpr int auxiliaryCs = 48;
inline constexpr std::array<int, 27> assigned{{
    4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,21,
    crank,cam,spiSck,spiMosi,spiMiso,chipSelect[0],chipSelect[1],
    canTx,canRx,armRequest,auxiliaryCs
}};
constexpr bool available(int p) {
    // WROOM-1 module pads, excluding USB, straps and octal PSRAM.
    return p == 1 || p == 2 || (p >= 4 && p <= 18) || p == 21 ||
        (p >= 38 && p <= 44) || p == 47 || p == 48;
}
constexpr bool valid() {
    uint64_t mask = 0;
    for (int p : assigned) {
        if (!available(p) || (mask & (uint64_t{1} << p))) return false;
        mask |= uint64_t{1} << p;
    }
    for (unsigned chip = 0; chip < direct.size(); ++chip) {
        for (unsigned i = 0; i < direct[chip].size(); ++i) {
            if (direct[chip][i] != assigned[chip * 8 + i] || direct[chip][i] >= 32) return false;
        }
    }
    return true;
}
constexpr int cylinderPin(unsigned cylinderZeroBased, bool ignition) {
    return cylinderZeroBased < 8 ? direct[cylinderZeroBased / 4][cylinderZeroBased % 4 + (ignition ? 4 : 0)] : -1;
}
static_assert(valid(), "Duplicate/reserved pin or invalid timed GPIO bank");
static_assert(cylinderPin(0, false) == 4 && cylinderPin(7, false) == 15);
static_assert(cylinderPin(0, true) == 8 && cylinderPin(7, true) == 21);
static_assert(cylinderPin(8, false) == -1);
}
