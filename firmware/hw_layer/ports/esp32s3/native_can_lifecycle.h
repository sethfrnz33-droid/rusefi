#pragma once
// Offline integration boundary: board services must supply real implementations.
// No default GPIO map, fake transport, or successful no-op is provided here.
#include <cstddef>

// Device identity and board mapping must stay stable until all readers and
// transmitters are stopped. Lifecycle calls must be serialized by the owner.
CANDriver* detectCanDevice(brain_pin_e rx, brain_pin_e tx);
bool isValidCanTxPin(brain_pin_e pin);
bool isValidCanRxPin(brain_pin_e pin);
void canHwInfo(CANDriver* device);
void canHwRecover(size_t index, CANDriver* device);
msg_t canReceiveTimeout(CANDriver*, canmbx_t, CANRxFrame*, can_sysinterval_t);
// The board implementation must report failures; never publish a device to
// the writer or reader until its transport has actually started.
bool nativeCanStart(CANDriver* device, can_baudrate_e rate, bool listenOnly);
bool nativeCanStop(CANDriver* device);
// Board pin ownership changes must be implemented by the real board HAL.
void nativeCanStopChangedPins();
void nativeCanStartChangedPins();

// One physical TWAI controller on ESP32-S3. Board supplies its one supported
// logical pin pair and physical GPIO mapping; no implicit numeric conversion.
struct NativeCanBoardPins {
    brain_pin_e rx;
    brain_pin_e tx;
    int rxGpio;
    int txGpio;
};
bool nativeCanBoardPins(NativeCanBoardPins& pins);
