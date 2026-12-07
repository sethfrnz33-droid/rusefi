#include "pch.h"

#include "tunerstudio_impl.h"
#include "tunerstudio.h"
#include "tunerstudio_io.h"

#include "live_data.h"

#include "status_loop.h"

#if defined(RUSEFI_ESP32S3_NATIVE_THREAD_RUNTIME)
#include "native_ts_activity.h"
#endif

#if EFI_TUNER_STUDIO

#if !defined(RUSEFI_ESP32S3_NATIVE_THREAD_RUNTIME)
static Timer channelsRequestTimer;

int getSecondsSinceChannelsRequest() {
    return static_cast<int>(channelsRequestTimer.getElapsedSeconds());
}
#endif

/**
 * @brief 'Output' command sends out a snapshot of current values
 * Gauges refresh
 */
void TunerStudio::cmdOutputChannels(TsChannelBase* tsChannel, uint16_t offset, uint16_t count) {
	if (offset + count > TS_TOTAL_OUTPUT_SIZE) {
		efiPrintf("TS: Version Mismatch? Too much outputs requested offset=%d + count=%d/total=%d", offset, count,
				TS_TOTAL_OUTPUT_SIZE);
		sendErrorCode(tsChannel, TS_RESPONSE_OUT_OF_RANGE, "cmd_size");
		return;
	}

	if (offset < BLOCKING_FACTOR) {
#if defined(RUSEFI_ESP32S3_NATIVE_THREAD_RUNTIME)
        engine->outputChannels.outputRequestPeriod = nativeTsRecordChannelsRequest();
#else
		engine->outputChannels.outputRequestPeriod = static_cast<uint32_t>(channelsRequestTimer.getElapsedUs());
		channelsRequestTimer.reset();
#endif
	}

	tsState.outputChannelsCommandCounter++;
	updateTunerStudioState();
	// this method is invoked too often to print any debug information
	uint8_t * scratchBuffer = (uint8_t *)tsChannel->scratchBuffer;
	/**
	 * collect data from all models
	 */
	FragmentList list = getLiveDataFragments();

    if (!tsChannel->isBigPacket(count)) {
        // Snapshot directly into the final packet rather than issuing three
        // socket writes or copying through a second staging buffer.
        const auto copied = copyRange(scratchBuffer + TS_PACKET_HEADER_SIZE, list, offset, count);
        tsChannel->crcAndWriteBuffer(TS_RESPONSE_OK, copied);
        return;
    }
	uint32_t crc = tsChannel->writePacketHeader(TS_RESPONSE_OK, count);

	while (count) {
		size_t chunkSize = minI(count, sizeof(tsChannel->scratchBuffer));
		/**
		 * collect data from all models
		 */
		size_t actualSize = copyRange(scratchBuffer, list, offset, chunkSize);
		crc = tsChannel->writePacketBody(scratchBuffer, actualSize, crc);

		count -= chunkSize;
		offset += chunkSize;
	}

	tsChannel->writeCrcPacketTail(crc);
}

#endif // EFI_TUNER_STUDIO
