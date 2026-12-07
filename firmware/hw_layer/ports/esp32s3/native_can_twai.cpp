// Experimental ESP32-S3 transport, not wired to a production board or app_main.
#include "pch.h"
#include "can.h"
#include "native_can_lifecycle.h"
#include "driver/twai.h"
#include "driver/gpio.h"
#include "loggingcentral.h"

struct CANDriver {
    twai_handle_t handle = nullptr;
    bool listenOnly = false;
};
static CANDriver controller;
static bool boardPins(NativeCanBoardPins& pins) {
    return nativeCanBoardPins(pins) && pins.rx != pins.tx &&
        pins.rxGpio != pins.txGpio && GPIO_IS_VALID_GPIO(pins.rxGpio) &&
        GPIO_IS_VALID_OUTPUT_GPIO(pins.txGpio);
}
CANDriver* detectCanDevice(brain_pin_e rx, brain_pin_e tx) {
    NativeCanBoardPins pins{};
    return boardPins(pins) && rx == pins.rx && tx == pins.tx ? &controller : nullptr;
}
bool isValidCanTxPin(brain_pin_e pin) {
    NativeCanBoardPins pins{};
    return boardPins(pins) && pin == pins.tx;
}
bool isValidCanRxPin(brain_pin_e pin) {
    NativeCanBoardPins pins{};
    return boardPins(pins) && pin == pins.rx;
}

// 80 MHz APB; standard S3 timing for 80% sample point. The three nonstandard
// enum rates are 33 1/3, 83 1/3 and 666 2/3 kbit/s, using exact even prescalers.
static constexpr bool timing(can_baudrate_e rate, twai_timing_config_t& t) {
    t = {};
    t.clk_src = TWAI_CLK_SRC_DEFAULT;
    t.tseg_1 = 15;
    t.tseg_2 = 4;
    t.sjw = 3;
    switch (rate) {
        case B33KBPS: t.brp = 120; break;
        case B50KBPS: t.brp = 80; break;
        case B83KBPS: t.brp = 48; break;
        case B100KBPS: t.brp = 40; break;
        case B125KBPS: t.brp = 32; break;
        case B250KBPS: t.brp = 16; break;
        case B500KBPS: t.brp = 8; break;
        case B666KBPS: t.brp = 6; break;
        case B1MBPS: t.brp = 4; break;
        default: return false;
    }
    return true;
}

// Compile-time checks with the actual generated enum and SDK structure.
constexpr bool checkRate(can_baudrate_e rate, unsigned numerator, unsigned denominator = 1) {
    twai_timing_config_t t{};
    return timing(rate, t) && t.brp >= 2 && t.brp <= 16384 && !(t.brp & 1) &&
        t.tseg_1 == 15 && t.tseg_2 == 4 && t.sjw <= t.tseg_2 &&
        80000000ULL * denominator == static_cast<uint64_t>(numerator) * t.brp * 20;
}
static_assert(checkRate(B33KBPS, 100000, 3));
static_assert(checkRate(B50KBPS, 50000));
static_assert(checkRate(B83KBPS, 250000, 3));
static_assert(checkRate(B100KBPS, 100000));
static_assert(checkRate(B125KBPS, 125000));
static_assert(checkRate(B250KBPS, 250000));
static_assert(checkRate(B500KBPS, 500000));
static_assert(checkRate(B666KBPS, 2000000, 3));
static_assert(checkRate(B1MBPS, 1000000));
static_assert([] { twai_timing_config_t t{}; return !timing(static_cast<can_baudrate_e>(255), t); }());

bool nativeCanStart(CANDriver* device, can_baudrate_e rate, bool listenOnly) {
    NativeCanBoardPins pins{};
    twai_timing_config_t t{};
    if (device != &controller || device->handle || !boardPins(pins) || !timing(rate, t)) return false;
    auto g = twai_general_config_t TWAI_GENERAL_CONFIG_DEFAULT(
        static_cast<gpio_num_t>(pins.txGpio), static_cast<gpio_num_t>(pins.rxGpio),
        listenOnly ? TWAI_MODE_LISTEN_ONLY : TWAI_MODE_NORMAL);
    // Keep rusEFI's existing transmit queue authoritative. ESP_OK means the
    // mailbox accepted a frame, not that another node acknowledged it.
    g.tx_queue_len = 0;
    g.rx_queue_len = 32;
    const auto f = twai_filter_config_t TWAI_FILTER_CONFIG_ACCEPT_ALL();
    if (twai_driver_install_v2(&g, &t, &f, &device->handle) != ESP_OK) return false;
    if (twai_start_v2(device->handle) != ESP_OK) {
        if (twai_driver_uninstall_v2(device->handle) == ESP_OK) device->handle = nullptr;
        return false;
    }
    device->listenOnly = listenOnly;
    return true;
}
bool nativeCanStop(CANDriver* device) {
    if (device != &controller) return false;
    if (!device->handle) return true;
    // Caller has already joined RX and detached the TX worker. Never free a
    // recovering driver; report failure and leave the queue detached.
    twai_status_info_t status{};
    if (twai_get_status_info_v2(device->handle, &status) != ESP_OK) return false;
    if (status.state == TWAI_STATE_RECOVERING) return false;
    if (status.state == TWAI_STATE_RUNNING && twai_stop_v2(device->handle) != ESP_OK) return false;
    if (twai_driver_uninstall_v2(device->handle) != ESP_OK) return false;
    device->handle = nullptr;
    return true;
}
void canHwRecover(size_t, CANDriver* device) {
    if (device != &controller || !device->handle) return;
    twai_status_info_t status{};
    if (twai_get_status_info_v2(device->handle, &status) != ESP_OK) return;
    // The SDK serializes its state transitions. RX and TX may both observe
    // bus-off; an invalid-state result from the second request is harmless.
    if (status.state == TWAI_STATE_BUS_OFF) (void)twai_initiate_recovery_v2(device->handle);
    else if (status.state == TWAI_STATE_STOPPED) (void)twai_start_v2(device->handle);
}
void canHwInfo(CANDriver* device) {
    if (device != &controller || !device->handle) return;
    twai_status_info_t status{};
    if (twai_get_status_info_v2(device->handle, &status) == ESP_OK)
        efiPrintf("TWAI state=%d txerr=%u rxerr=%u lost=%u", static_cast<int>(status.state),
            static_cast<unsigned>(status.tx_error_counter), static_cast<unsigned>(status.rx_error_counter),
            static_cast<unsigned>(status.rx_missed_count));
}
msg_t canTransmit(CANDriver* device, canmbx_t mailbox, CANTxFrame* frame, can_sysinterval_t timeout) {
    if (device != &controller || !device->handle || device->listenOnly || !frame ||
        mailbox != CAN_ANY_MAILBOX || frame->DLC > 8 || timeout < 0) return MSG_RESET;
    canHwRecover(0, device); // recovery must also progress on a write-only bus
    twai_message_t message{};
    message.extd = frame->IDE == CAN_IDE_EXT;
    message.rtr = frame->RTR == CAN_RTR_REMOTE;
    message.identifier = message.extd ? frame->EID : frame->SID;
    message.data_length_code = frame->DLC;
    if (!message.rtr) memcpy(message.data, frame->data8, frame->DLC);
    auto result = twai_transmit_v2(device->handle, &message, static_cast<TickType_t>(timeout));
    if (result == ESP_OK) return MSG_OK;
    if (result == ESP_ERR_TIMEOUT || result == ESP_FAIL || result == ESP_ERR_INVALID_STATE) return CAN_MSG_TIMEOUT;
    return MSG_RESET;
}
msg_t canReceiveTimeout(CANDriver* device, canmbx_t mailbox, CANRxFrame* frame, can_sysinterval_t timeout) {
    if (device != &controller || !device->handle || !frame || mailbox != CAN_ANY_MAILBOX || timeout < 0) return MSG_RESET;
    twai_message_t message{};
    auto result = twai_receive_v2(device->handle, &message, static_cast<TickType_t>(timeout));
    if (result == ESP_ERR_TIMEOUT) return CAN_MSG_TIMEOUT;
    if (result != ESP_OK || message.data_length_code > 8) return MSG_RESET;
    *frame = {};
    frame->IDE = message.extd ? CAN_IDE_EXT : CAN_IDE_STD;
    frame->RTR = message.rtr ? CAN_RTR_REMOTE : CAN_RTR_DATA;
    if (message.extd) frame->EID = message.identifier;
    else frame->SID = message.identifier;
    frame->DLC = message.data_length_code;
    if (!message.rtr) memcpy(frame->data8, message.data, frame->DLC);
    return MSG_OK;
}
