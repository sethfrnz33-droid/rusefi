/**
 * @file	can_msg_tx.cpp
 *
 * CAN message transmission
 *
 * @date Mar 13, 2020
 * @author Matthew Kennedy, (c) 2012-2020
 */

#include "pch.h"

#include "can_msg_tx.h"
#include "auto_generated_can_category.h"

#include "can.h"

#include "fifo_buffer.h"
#if EFI_SIMULATOR || EFI_UNIT_TEST
fifo_buffer<CANTxFrame, TEST_CAN_BUFFER_SIZE> txCanBuffer;
#endif // EFI_SIMULATOR

#if EFI_PROD_CODE && HAL_USE_USB_CDC_2
#include "can_sniffer.h"
extern CanSniffer canSniffer;
#endif

#if defined(RUSEFI_ESP32S3_NATIVE_THREAD_RUNTIME)
#include "native_can_tx_sync.h"
namespace {
using TxWaitQueue = rusefi::esp32s3::can_tx::WaitQueue;
using TxMutex = rusefi::esp32s3::can_tx::Mutex;
void txQueueInit(TxWaitQueue*) {} // constructed by C++
void txMutexInit(TxMutex*) {} // constructed by C++
void txMutexLock(TxMutex* m) { m->lock(); }
void txMutexUnlock(TxMutex* m) { m->unlock(); }
void txLock() { rusefi::esp32s3::can_tx::lock(); }
void txUnlock() { rusefi::esp32s3::can_tx::unlock(); }
void txReschedule() {} // FreeRTOS mutex release handles scheduling
void txWakeAll(TxWaitQueue* q, msg_t result) { q->wakeAll(result); }
msg_t txWait(TxWaitQueue* q, sysinterval_t timeout) { return q->wait(timeout); }
sysinterval_t txElapsed(systime_t start) { return xTaskGetTickCount() - start; }
}
#ifndef MSG_TIMEOUT
#define MSG_TIMEOUT ((msg_t)-1)
#endif
#ifndef TIME_IMMEDIATE
#define TIME_IMMEDIATE 0
#endif
#else
#define TxWaitQueue threads_queue_t
#define TxMutex mutex_t
#define txQueueInit osalThreadQueueObjectInit
#define txMutexInit chMtxObjectInit
#define txMutexLock chMtxLock
#define txMutexUnlock chMtxUnlock
#define txLock chSysLock
#define txUnlock chSysUnlock
#define txReschedule osalOsRescheduleS
#define txWakeAll osalThreadDequeueAllI
#define txWait osalThreadEnqueueTimeoutS
#define txElapsed chVTTimeElapsedSinceX
#endif

bool verboseCanTxError = false;

#if EFI_UNIT_TEST && !EFI_CAN_SUPPORT
int txErrorCount[EFI_CAN_BUS_COUNT] = {};
#endif

#if EFI_CAN_SUPPORT || EFI_UNIT_TEST
struct CanTxQueuedFrame {
	CANTxFrame frame;
	CanCategory category;
	int8_t completionSlot;
};

// A waiting sender reserves a slot until it reads the result. If it times out,
// the worker must finish handling the frame before that slot can be reused.
enum class CompletionState : uint8_t { Free, Pending, Done, Cancelled };

struct CanTxCompletionSlot {
	CompletionState state = CompletionState::Free;
	msg_t result = MSG_TIMEOUT;
#if !EFI_UNIT_TEST
	TxWaitQueue waiters;

	CanTxCompletionSlot() {
		txQueueInit(&waiters);
	}
#endif
};

struct CanTxBusState {
	fifo_buffer<CanTxQueuedFrame, CAN_TX_QUEUE_CAPACITY> queue;
	CanTxQueuedFrame inFlight;
	bool hasInFlight = false;
	bool removed = false;
	uint32_t inFlightStartMs = 0;
	bool inFlightLogged = false;
	int dropCount = 0;
	uint32_t generation = 0;
	CanTxCompletionSlot slots[2];
#if !EFI_UNIT_TEST
	TxWaitQueue producerWaiters;
	TxMutex serviceMutex;

	CanTxBusState() {
		txQueueInit(&producerWaiters);
		txMutexInit(&serviceMutex);
	}
#endif
};

static CanTxBusState txBuses[EFI_CAN_BUS_COUNT];

// Queue/slot changes are protected by txLock. This separate per-bus lock
// spans serviceOne's HAL call, so reset/remove quiesces a bus before canStop.
class CanTxBusServiceLock {
public:
	explicit CanTxBusServiceLock(CanTxBusState& bus) : m_bus(bus) {
#if !EFI_UNIT_TEST
		txMutexLock(&m_bus.serviceMutex);
#endif
	}

	~CanTxBusServiceLock() {
#if !EFI_UNIT_TEST
		txMutexUnlock(&m_bus.serviceMutex);
#endif
	}

private:
	CanTxBusState& m_bus;
};

#if !EFI_UNIT_TEST
static TxWaitQueue workWaiters;
static bool workNotified;
struct CanTxWorkWaitersInit {
	CanTxWorkWaitersInit() {
		txQueueInit(&workWaiters);
	}
} canTxWorkWaitersInit;
#endif

#if EFI_UNIT_TEST
static void (*unitTestWaitHook)(size_t) = nullptr;
static void (*unitTestRescheduleHook)() = nullptr;
#endif

/*static*/ CANDriver* CanTxMessage::s_devices[EFI_CAN_BUS_COUNT] = {
	nullptr,
	nullptr,
#if (EFI_CAN_BUS_COUNT >= 3)
	nullptr
#endif
};

// Waking a thread does not immediately run it. After updating the queue and
// result slots, let higher-priority threads run before unlocking. ChibiOS
// reports a "priority order violation" if we skip this step.
static void rescheduleAfterWakeS() {
#if !EFI_UNIT_TEST
	txReschedule();
#else
	if (unitTestRescheduleHook) {
		unitTestRescheduleHook();
	}
#endif
}

static void wakeProducerWaitersI(CanTxBusState& bus) {
#if !EFI_UNIT_TEST
	txWakeAll(&bus.producerWaiters, MSG_OK);
#else
	UNUSED(bus);
#endif
}

static void notifyWorkI() {
#if !EFI_UNIT_TEST
	workNotified = true;
	txWakeAll(&workWaiters, MSG_OK);
#endif
}

static void releaseSlotI(CanTxBusState& bus, CanTxCompletionSlot& slot) {
	slot.state = CompletionState::Free;
	wakeProducerWaitersI(bus);
}

static void resetBusI(size_t idx) {
	auto& bus = txBuses[idx];
	bus.queue.clear();
	bus.hasInFlight = false;
	bus.generation++;
	for (auto& slot : bus.slots) {
		if (slot.state == CompletionState::Pending) {
			slot.result = MSG_RESET;
			slot.state = CompletionState::Done;
#if !EFI_UNIT_TEST
			txWakeAll(&slot.waiters, MSG_RESET);
#endif
		} else if (slot.state == CompletionState::Cancelled) {
			releaseSlotI(bus, slot);
		}
	}
	wakeProducerWaitersI(bus);
	notifyWorkI();
}

/*static*/ void CanTxMessage::setDevice(size_t idx, CANDriver* device) {
	if (idx >= efi::size(s_devices)) {
		criticalError("Cannot install CAN%d bus!", idx + 1);
		return;
	}
	CanTxBusServiceLock serviceLock(txBuses[idx]);
	txLock();
	s_devices[idx] = device;
	txBuses[idx].removed = false;
	notifyWorkI();
	rescheduleAfterWakeS();
	txUnlock();
}

/*static*/ void CanTxMessage::stopBus(size_t idx) {
	if (idx < EFI_CAN_BUS_COUNT) {
		CanTxBusServiceLock serviceLock(txBuses[idx]);
		txLock();
		resetBusI(idx);
		rescheduleAfterWakeS();
		txUnlock();
	}
}

/*static*/ void CanTxMessage::removeDevice(size_t idx) {
	if (idx >= EFI_CAN_BUS_COUNT) {
		return;
	}
	// This serializes reset/remove with serviceOne. Call canStop only after
	// removeDevice returns, so no HAL transmit can overlap the controller stop.
	CanTxBusServiceLock serviceLock(txBuses[idx]);
	// Block new sends and clear this bus's queue under the same lock.
	// Changing the generation tells waiting senders that their bus was reset.
	txLock();
	s_devices[idx] = nullptr;
	txBuses[idx].removed = true;
	resetBusI(idx);
	rescheduleAfterWakeS();
	txUnlock();
}

/*static*/ int CanTxMessage::getQueueDropCount(size_t idx) {
	if (idx >= EFI_CAN_BUS_COUNT) {
		return 0;
	}
	txLock();
	auto result = txBuses[idx].dropCount;
	txUnlock();
	return result;
}

#if EFI_UNIT_TEST
/*static*/ void CanTxMessage::setWaitHookForUnitTest(void (*hook)(size_t)) {
	unitTestWaitHook = hook;
}

/*static*/ void CanTxMessage::setRescheduleHookForUnitTest(void (*hook)()) {
	unitTestRescheduleHook = hook;
}
#endif

static void recordCanTransmitResult(size_t busIndex, CanCategory category, const CANTxFrame& frame, msg_t msg) {
#if EFI_PROD_CODE && HAL_USE_USB_CDC_2
	if ((msg == MSG_OK) && (engineConfiguration->canSniffer[busIndex].listenOurs)) {
		canSniffer.handle_can_message(busIndex, frame, getTimeNowNt());
	}
#endif
#if EFI_TUNER_STUDIO
	txLock();
	if (msg == MSG_OK) {
		engine->outputChannels.canWriteOk++;
	} else {
		extern int txErrorCount[EFI_CAN_BUS_COUNT];
		engine->outputChannels.canWriteNotOk++;
		txErrorCount[busIndex]++;
	}
	txUnlock();

	if (msg != MSG_OK && verboseCanTxError) {
		efiPrintf("%s TX ERR CAN%d message: ID=%x/l=%x", getCanCategory(category), busIndex + 1,
			(unsigned int)CAN_ID(frame), frame.DLC);
	}
#endif
}

/*static*/ bool CanTxMessage::serviceOne(size_t busIndex) {
	if (busIndex >= EFI_CAN_BUS_COUNT) {
		return false;
	}

	CanTxBusServiceLock serviceLock(txBuses[busIndex]);
	CanTxQueuedFrame item;
	CANDriver* device;
	txLock();
	auto& bus = txBuses[busIndex];
	if (!bus.hasInFlight && bus.queue.isEmpty()) {
		txUnlock();
		return false;
	}
	if (!bus.hasInFlight) {
		bus.inFlight = bus.queue.get();
		bus.hasInFlight = true;
		bus.inFlightStartMs = getTimeNowMs();
		bus.inFlightLogged = false;
		wakeProducerWaitersI(bus);
	}
	item = bus.inFlight;
	device = s_devices[busIndex];
	// If the sender timed out while this frame was queued, discard the frame
	// instead of sending it late, and free its result slot.
	const bool cancelled = item.completionSlot >= 0 && bus.slots[item.completionSlot].state == CompletionState::Cancelled;
	if (cancelled) {
		bus.hasInFlight = false;
		releaseSlotI(bus, bus.slots[item.completionSlot]);
	}
	rescheduleAfterWakeS();
	txUnlock();
	if (cancelled) {
		return true;
	}

	ScopePerf pc(PE::CanDriverTx);
	// Unsigned subtraction deliberately handles the millisecond clock wrapping.
	const bool expired = static_cast<uint32_t>(getTimeNowMs() - bus.inFlightStartMs) >= 100;
	msg_t result = expired ? MSG_TIMEOUT : MSG_RESET;
	const bool shouldRecord = device && engine->allowCanTx;
	if (!expired && shouldRecord) {
		bool verboseCan = engineConfiguration->verboseCan && busIndex == 0;
		verboseCan |= engineConfiguration->verboseCan2 && busIndex == 1;
#if (EFI_CAN_BUS_COUNT >= 3)
		verboseCan |= engineConfiguration->verboseCan3 && busIndex == 2;
#endif
		if (verboseCan && !bus.inFlightLogged) {
			efiPrintf("%s Sending CAN%d message: ID=%x/l=%x %x %x %x %x %x %x %x %x",
				getCanCategory(item.category), busIndex + 1,
				(unsigned int)CAN_ID(item.frame), item.frame.DLC,
				item.frame.data8[0], item.frame.data8[1], item.frame.data8[2], item.frame.data8[3],
				item.frame.data8[4], item.frame.data8[5], item.frame.data8[6], item.frame.data8[7]);
		}
		bus.inFlightLogged = true;
		result = canTransmit(device, CAN_ANY_MAILBOX, &item.frame, TIME_IMMEDIATE);
	}
	if (result == MSG_TIMEOUT) {
		if (!expired) {
			return false;
		}
	}
	if (shouldRecord) {
		recordCanTransmitResult(busIndex, item.category, item.frame, result);
	}

	txLock();
	// Release the head before notifying a waiter or unit-test reschedule hook.
	bus.hasInFlight = false;
	if (item.completionSlot >= 0) {
		auto& slot = bus.slots[item.completionSlot];
		if (slot.state == CompletionState::Pending) {
			slot.result = result;
			slot.state = CompletionState::Done;
#if !EFI_UNIT_TEST
			txWakeAll(&slot.waiters, MSG_OK);
#endif
		} else if (slot.state == CompletionState::Cancelled) {
			// The sender timed out after the worker took the frame. The worker
			// has now finished with it, so its result slot can be reused.
			releaseSlotI(bus, slot);
		}
	}
	rescheduleAfterWakeS();
	txUnlock();
	return true;
}

/*static*/ void CanTxMessage::service(size_t busIndex) {
	while (serviceOne(busIndex)) {
	}
}

/*static*/ msg_t CanTxMessage::waitForWork(sysinterval_t timeout) {
#if !EFI_UNIT_TEST
	txLock();
	if (workNotified) {
		workNotified = false;
		txUnlock();
		return MSG_OK;
	}
	auto result = txWait(&workWaiters, timeout);
	txUnlock();
	return result;
#else
	UNUSED(timeout);
	return MSG_TIMEOUT;
#endif
}
#endif // EFI_CAN_SUPPORT || EFI_UNIT_TEST

CanTxMessage::CanTxMessage(CanCategory p_category, uint32_t eid, uint8_t dlc, size_t bus, bool isExtended) {
    category = p_category;
#if HAS_CAN_FRAME
#ifndef STM32H7XX
	// ST bxCAN device
	m_frame.IDE = isExtended ? CAN_IDE_EXT : CAN_IDE_STD;
	m_frame.RTR = CAN_RTR_DATA;
#else /* if STM32H7XX */
	// Bosch M_CAN FDCAN device
	m_frame.common.XTD = isExtended;
	m_frame.common.RTR = 0;
#endif

	if (isExtended) {
		CAN_EID(m_frame) = eid;
	} else {
	    if (eid >= 0x800) {
	        criticalError("CAN TX error extended CAN ID 0x%x/%d %s", eid, eid, getCanCategory(category));
	        return;
	    }
		CAN_SID(m_frame) = eid;
	}

	setDlc(dlc);

	setBus(bus);

	setArrayValues(m_frame.data8, 0);
#endif // HAS_CAN_FRAME
}

CanTxMessage::~CanTxMessage() {
#if EFI_SIMULATOR || EFI_UNIT_TEST
	txCanBuffer.put(m_frame);

#if 0 && EFI_UNIT_TEST
	printf("%s Sending CAN%d message: ID=%x/l=%x %x %x %x %x %x %x %x %x \n",
		   getCanCategory(category),
		   busIndex + 1,
		   (unsigned int)CAN_ID(m_frame),
		   m_frame.DLC,
		   m_frame.data8[0], m_frame.data8[1],
		   m_frame.data8[2], m_frame.data8[3],
		   m_frame.data8[4], m_frame.data8[5],
		   m_frame.data8[6], m_frame.data8[7]);
#endif
#endif // EFI_SIMULATOR

	submit();
}

bool CanTxMessage::submit() {
	if (m_submitted) {
		return false;
	}
	m_submitted = true;

#if EFI_CAN_SUPPORT || EFI_UNIT_TEST
	// Tests without a CAN driver mock only collect frames in txCanBuffer.
#if EFI_UNIT_TEST
	if (!canTransmitMock) {
		return true;
	}
#endif
	if (!engine->allowCanTx || busIndex >= EFI_CAN_BUS_COUNT) {
		return false;
	}

	txLock();
	auto& bus = txBuses[busIndex];
	// Device removal is intentional during controller reconfiguration or a
	// board's exclusive diagnostic transmission. Periodic producers keep
	// running, so reject their frames until setDevice restores this bus.
	if (bus.removed) {
		txUnlock();
		return false;
	}
	if (!s_devices[busIndex]) {
		txUnlock();
		criticalError("Send: CAN%d device not configured %s %x", busIndex + 1, getCanCategory(category),
			(unsigned int)CAN_ID(m_frame));
		return false;
	}
	if (bus.queue.isFull()) {
		bus.dropCount++;
		txUnlock();
		return false;
	}
	bus.queue.put({ m_frame, category, -1 });
	notifyWorkI();
	rescheduleAfterWakeS();
	txUnlock();
	return true;
#endif /* EFI_CAN_SUPPORT || EFI_UNIT_TEST */
	return true;
}

msg_t CanTxMessage::submitAndWait(sysinterval_t timeout) {
	// Mark this message as submitted even if sending fails, so its destructor
	// does not queue another attempt.
	if (m_submitted) {
		return MSG_TIMEOUT;
	}
	m_submitted = true;

#if EFI_CAN_SUPPORT || EFI_UNIT_TEST
	if (!engine->allowCanTx || busIndex >= EFI_CAN_BUS_COUNT) {
		return MSG_RESET;
	}

#if !EFI_UNIT_TEST
	const auto start = chVTGetSystemTimeX();
#endif
	int slotIndex = -1;
	uint32_t generation = 0;
	bool generationCaptured = false;
	for (;;) {
		txLock();
		auto& bus = txBuses[busIndex];
		if (!generationCaptured) {
			generation = bus.generation;
			generationCaptured = true;
		}
		if (!s_devices[busIndex] || bus.generation != generation) {
			txUnlock();
			return MSG_RESET;
		}
		if (!bus.queue.isFull()) {
			for (size_t i = 0; i < efi::size(bus.slots); i++) {
				if (bus.slots[i].state == CompletionState::Free) {
					slotIndex = i;
					bus.slots[i].state = CompletionState::Pending;
					bus.queue.put({ m_frame, category, static_cast<int8_t>(slotIndex) });
					notifyWorkI();
					break;
				}
			}
		}
		if (slotIndex >= 0) {
			rescheduleAfterWakeS();
			txUnlock();
			break;
		}
#if EFI_UNIT_TEST
		txUnlock();
		if (timeout == TIME_IMMEDIATE || !unitTestWaitHook) {
			txLock();
			txBuses[busIndex].dropCount++;
			txUnlock();
			return MSG_TIMEOUT;
		}
		unitTestWaitHook(busIndex);
#else
		if (txElapsed(start) >= timeout) {
			bus.dropCount++;
			txUnlock();
			return MSG_TIMEOUT;
		}
		auto remaining = timeout - txElapsed(start);
		txWait(&bus.producerWaiters, remaining);
		txUnlock();
#endif
	}

	for (;;) {
		txLock();
		auto& bus = txBuses[busIndex];
		auto& slot = bus.slots[slotIndex];
		if (slot.state == CompletionState::Done) {
			auto result = slot.result;
			releaseSlotI(bus, slot);
			rescheduleAfterWakeS();
			txUnlock();
			return result;
		}
		if (slot.state == CompletionState::Cancelled) {
			txUnlock();
			return MSG_TIMEOUT;
		}
#if EFI_UNIT_TEST
		txUnlock();
		if (timeout == TIME_IMMEDIATE || !unitTestWaitHook) {
			txLock();
			if (slot.state == CompletionState::Pending) {
				slot.state = CompletionState::Cancelled;
			}
			txUnlock();
			return MSG_TIMEOUT;
		}
		unitTestWaitHook(busIndex);
		// The test hook runs the worker or resets the bus so this wait can finish.
		// Tests leave the hook unset to simulate a timeout.
		continue;
#else
		if (txElapsed(start) >= timeout) {
			slot.state = CompletionState::Cancelled;
			txUnlock();
			return MSG_TIMEOUT;
		}
		auto remaining = timeout - txElapsed(start);
		txWait(&slot.waiters, remaining);
		txUnlock();
#endif
	}
#else
	UNUSED(timeout);
	return MSG_TIMEOUT;
#endif
}
#if HAS_CAN_FRAME
void CanTxMessage::setDlc(uint8_t dlc) {
	// TODO: CAN vs CANFD
	if (dlc > sizeof(m_frame.data8)) {
		criticalError("CAN: incorrect DLC %d", dlc);
		return;
	}

	m_frame.DLC = dlc;
}

void CanTxMessage::setBus(size_t bus) {
	if (bus >= EFI_CAN_BUS_COUNT) {
		criticalError("CAN: CAN%d incorect bus", bus + 1);
		return;
	}

	busIndex = bus;
}

// LSB Little-endian System, "Intel"
void CanTxMessage::setShortValue(uint16_t value, size_t offset) {
	m_frame.data8[offset] = value & 0xFF;
	m_frame.data8[offset + 1] = value >> 8;
}

void CanTxMessage::setIntValueLsb(uint32_t value, size_t offset) {
	m_frame.data8[offset] = value & 0xFF;
	m_frame.data8[offset + 1] = (value >> 8) & 0xFF;
	m_frame.data8[offset + 2] = (value >> 16) & 0xFF;
	m_frame.data8[offset + 3] = (value >> 24) & 0xFF;
}

// MOTOROLA order, MSB (Most Significant Byte/Big Endian) comes first.
void CanTxMessage::setShortValueMsb(uint16_t value, size_t offset) {
	m_frame.data8[offset] = value >> 8;
	m_frame.data8[offset + 1] = value & 0xFF;
}

void CanTxMessage::setBit(size_t byteIdx, size_t bitIdx) {
	m_frame.data8[byteIdx] |= 1 << bitIdx;
}

uint8_t& CanTxMessage::operator[](size_t index) {
	return m_frame.data8[index];
}
#endif // HAS_CAN_FRAME
