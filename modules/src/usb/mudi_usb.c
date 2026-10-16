/*
 * mudi_usb.c
 *
 *  Created on: 16/apr/2021
 *      Author: MarcoLetteri
 */

#include "mudi.h"

mudi_usb_config_t muc;
static midi_sysex_state_t sysex_state;
extern mudi_config_t *config_ptr;

/* --- Non-blocking, atomic MIDI-USB transmit (musical vs UI/SysEx classes) ---
 * The sequencer note engine (ProcessMessageThread, high prio) and the SysEx
 * reply path (usb_midi_thread) share the single, small USB output buffer queue.
 * With TIME_INFINITE writes a SysEx flood fills the queue and BLOCKS the note
 * engine inside tick handling -> the transport mailbox is no longer drained ->
 * the clock ISR drops ticks -> PLAY drags on CV/gate/DIN. To make timing immune
 * to USB backpressure no send may ever block: we check the queue has room for
 * the WHOLE message and drop it otherwise (atomic - never a partial/corrupt MIDI
 * stream). UI/SysEx traffic additionally leaves a reserve of empty buffers so
 * realtime musical traffic (notes/clock) always has room. A single TX mutex
 * serializes writers so the check-then-write is atomic; priority inheritance
 * bounds the note engine's wait to a RAM memcpy, never to the USB host pace.
 * (Design: plan glowing-sphinx.) */
#ifndef MUDI_MIDI_USB_TX_RESERVE_BUFFERS
#define MUDI_MIDI_USB_TX_RESERVE_BUFFERS  1U   /* empty buffers kept for musical traffic */
#endif
/* Worst-case coalesced SysEx: header(2) + ceil(len/3) payload + terminator(1)
 * packets, 4 bytes each. Sized on the RX SysEx max so any reply fits. */
#define MUDI_MIDI_USB_TX_COALESCE_BYTES \
  ((((size_t)(HAL_MIDI_USB_SYSEX_MAX_LEN) / 3U) + 4U) * 4U)

static mutex_t  midi_usb_tx_mtx;
static uint8_t  midi_usb_tx_buf[MUDI_MIDI_USB_TX_COALESCE_BYTES];

/* Empty buffers currently available in the output queue. Between sends the
 * "current" buffer pointer is always NULL (every _write ends with obqFlush,
 * which posts the partial buffer), so free space == bcounter buffers. */
static inline size_t mudi_midi_usb_obq_free_buffers(void) {
	return bqSpaceI(&muc.midiusbdriver->obqueue);
}

/* Number of output buffers a coalesced write of n bytes will consume. */
static inline size_t mudi_midi_usb_bytes_to_buffers(size_t n) {
	size_t usable = muc.midiusbdriver->obqueue.bsize - sizeof(size_t);
	return (n + usable - 1U) / usable;
}

/* Atomic, non-blocking write of a complete message. Emits the whole buffer only
 * if it fits leaving `reserve` empty buffers, otherwise drops it. Never blocks
 * the caller on USB backpressure. Caller must NOT already hold midi_usb_tx_mtx. */
static void mudi_midi_usb_tx_atomic(const uint8_t *bp, size_t n, size_t reserve) {
	chMtxLock(&midi_usb_tx_mtx);
	if (mudi_midi_usb_obq_free_buffers() >= (mudi_midi_usb_bytes_to_buffers(n) + reserve)) {
		/* Space guaranteed -> obqWriteTimeout(TIME_INFINITE) cannot block. */
		muc.midiusbdriver->vmt->write(muc.midiusbdriver, bp, n);
	}
	chMtxUnlock(&midi_usb_tx_mtx);
}

static THD_WORKING_AREA(usb_midi_thread_wa, 512 + MUDI_MIDI_USB_SYSEX_MAX_LEN);static THD_FUNCTION(usb_midi_thread, arg) {
	(void)arg;
	chRegSetThreadName("midi_receiver");

	midi_pkt_t pkt;
	chDbgCheck(sizeof(pkt) == 4);

	while (1) {
		if (!chnReadTimeout(muc.midiusbdriver, (uint8_t* )&pkt, 4, TIME_MS2I(100))) {
			//USB not active, yuck
			chThdSleepMilliseconds(10);
		}
		else {
			mudi_midi_usb_receivePacket(&pkt);
		}
	}
}

static inline long midiusb_min(long a, long b) {
	return (a < b) ? a : b;
}

void mudi_midi_usb_init(MidiUSBDriver *mdu, USBConfig *uc, MidiUSBConfig *muconf) {
	muc.midiusbdriver = mdu;
	muc.usbconfig = uc;
	muc.midiusbcfg = muconf;

	chMtxObjectInit(&midi_usb_tx_mtx);

	mduObjectInit(muc.midiusbdriver);
}

void mudi_midi_usb_stop() {
	//usbDisconnectBus(muc.midiusbcfg->usbp);
	mduStop(muc.midiusbdriver);
	usbStop(muc.midiusbcfg->usbp);

}

void mudi_midi_usb_start() {
	muc.midiusbdriver->deviceID = SYSEXCL_DEVID;

	mduStart(muc.midiusbdriver, muc.midiusbcfg);

	usbDisconnectBus(muc.midiusbcfg->usbp);
	chThdSleepMilliseconds(1500);

	usbStart(muc.midiusbcfg->usbp, muc.usbconfig);
	usbConnectBus(muc.midiusbcfg->usbp);

	chThdSleepMilliseconds(500);

	//usbWakeupHost(muc.midiusbcfg->usbp);
	chThdCreateStatic(usb_midi_thread_wa, sizeof(usb_midi_thread_wa), NORMALPRIO + 1, usb_midi_thread, NULL);
}

void mudi_midi_usb_send(mudi_message_t *swm) {
	uint8_t mlen = mudi_utils_get_midi_message_length(swm->msg_data[0]);

	switch (mlen) {
	case (0):
		mudi_midi_usb_send_sysexclusive(1, (uint8_t*)&swm->msg_data[1], swm->msg_len);
	break;
	case (1):
		mudi_midi_usb_MidiSend1(1, swm->msg_data[0]);
	break;
	case (2):
		mudi_midi_usb_MidiSend2(1, swm->msg_data[0], swm->msg_data[1] & 0b01111111);
	break;
	case (3):
		mudi_midi_usb_MidiSend3(1, swm->msg_data[0], swm->msg_data[1] & 0b01111111, swm->msg_data[2] & 0b01111111);
	break;
	}
}

//---------------------------------------------------------------------------------
// the Send etc, work for everything except Sysex
static uint8_t calcDS1(uint8_t b0) {
	return (b0 & 0xF0) >> 4;

}
//---------------------------------------------------------------------------------
static uint8_t calcCIN1(uint8_t port, uint8_t b0) {
	uint8_t ds = calcDS1(b0);
	uint8_t cin = (((port - 1) & 0x0F) << 4) | ds;
	return cin;
}

//---------------------------------------------------------------------------------
void mudi_midi_usb_MidiSend1(uint8_t port, uint8_t b0) {
	uint8_t tx[4];
	tx[0] = calcCIN1(port, b0);
	tx[1] = b0;
	tx[2] = 0;
	tx[3] = 0;

	/* Musical (realtime) class: may use the full queue, drops on congestion. */
	mudi_midi_usb_tx_atomic(&tx[0], 4, 0U);
}
//---------------------------------------------------------------------------------
void mudi_midi_usb_MidiSend2(uint8_t port, uint8_t b0, uint8_t b1) {
	uint8_t tx[4];
	tx[0] = calcCIN1(port, b0);
	tx[1] = b0;
	tx[2] = b1;
	tx[3] = 0;

	mudi_midi_usb_tx_atomic(&tx[0], 4, 0U);
}
//---------------------------------------------------------------------------------
void mudi_midi_usb_MidiSend3(uint8_t port, uint8_t b0, uint8_t b1, uint8_t b2) {
	uint8_t tx[4];
	tx[0] = calcCIN1(port, b0);
	tx[1] = b0;
	tx[2] = b1;
	tx[3] = b2;

	mudi_midi_usb_tx_atomic(&tx[0], 4, 0U);
}
//---------------------------------------------------------------------------------

void mudi_midi_usb_send_sysexclusive(uint8_t port, uint8_t *sysdata, size_t len) {
	uint8_t p = (((port - 1) & 0x0F) << 4);
	size_t i = 0;

	/* UI/SysEx class: coalesce the whole SysEx into one atomic, non-blocking
	 * write, leaving a reserve of empty buffers for realtime musical traffic.
	 * The shared assembly buffer is protected by the same TX mutex. */
	chMtxLock(&midi_usb_tx_mtx);

	// SysEx Start (2 header packets)
	midi_usb_tx_buf[i++] = p | 0x04;
	midi_usb_tx_buf[i++] = 0xF0;
	midi_usb_tx_buf[i++] = SYSEXCL_MANUF1;
	midi_usb_tx_buf[i++] = SYSEXCL_MANUF2;

	midi_usb_tx_buf[i++] = p | 0x04;
	midi_usb_tx_buf[i++] = SYSEXCL_MANUF3;
	midi_usb_tx_buf[i++] = muc.midiusbdriver->deviceID;
	midi_usb_tx_buf[i++] = SYSEXCL_DEVMODEL;

	while (len > 2) {
		if ((i + 4U + 4U) > sizeof(midi_usb_tx_buf)) {
			/* Oversized SysEx (never happens for real replies) -> drop. */
			chMtxUnlock(&midi_usb_tx_mtx);
			return;
		}
		midi_usb_tx_buf[i++] = p | 0x04;
		midi_usb_tx_buf[i++] = sysdata[0];
		midi_usb_tx_buf[i++] = sysdata[1];
		midi_usb_tx_buf[i++] = sysdata[2];

		sysdata += 3;
		len -= 3;
	}

	// left with 2 bytes or less (terminator packet)
	switch (len) {
	case 0:
		midi_usb_tx_buf[i++] = p | 0x05;
		midi_usb_tx_buf[i++] = 0xf7;
		midi_usb_tx_buf[i++] = 0;
		midi_usb_tx_buf[i++] = 0;
	break;

	case 1:
		midi_usb_tx_buf[i++] = p | 0x06;
		midi_usb_tx_buf[i++] = sysdata[0];
		midi_usb_tx_buf[i++] = 0xf7;
		midi_usb_tx_buf[i++] = 0;
	break;

	case 2:
		midi_usb_tx_buf[i++] = p | 0x07;
		midi_usb_tx_buf[i++] = sysdata[0];
		midi_usb_tx_buf[i++] = sysdata[1];
		midi_usb_tx_buf[i++] = 0xf7;
	break;

	default:
	break;
	}

	if (mudi_midi_usb_obq_free_buffers() >=
			(mudi_midi_usb_bytes_to_buffers(i) + MUDI_MIDI_USB_TX_RESERVE_BUFFERS)) {
		muc.midiusbdriver->vmt->write(muc.midiusbdriver, midi_usb_tx_buf, i);
	}
	chMtxUnlock(&midi_usb_tx_mtx);
}

void mudi_midi_usb_send_id_sysexclusive(uint8_t port, uint8_t *sysdata, size_t len) {
	uint8_t p = (((port - 1) & 0x0F) << 4);
	size_t i = 0;

	/* UI/SysEx class: coalesced, atomic, non-blocking (see mudi_midi_usb_send_sysexclusive). */
	chMtxLock(&midi_usb_tx_mtx);

	// SysEx Start (2 header packets)
	midi_usb_tx_buf[i++] = p | 0x04;
	midi_usb_tx_buf[i++] = 0xF0;
	midi_usb_tx_buf[i++] = 0x7E;
	midi_usb_tx_buf[i++] = 0x00;

	midi_usb_tx_buf[i++] = p | 0x04;
	midi_usb_tx_buf[i++] = 0x06;
	midi_usb_tx_buf[i++] = 0x02;
	midi_usb_tx_buf[i++] = SYSEXCL_MANUF1;

	while (len > 2) {
		if ((i + 4U + 4U) > sizeof(midi_usb_tx_buf)) {
			chMtxUnlock(&midi_usb_tx_mtx);
			return;
		}
		midi_usb_tx_buf[i++] = p | 0x04;
		midi_usb_tx_buf[i++] = sysdata[0];
		midi_usb_tx_buf[i++] = sysdata[1];
		midi_usb_tx_buf[i++] = sysdata[2];

		sysdata += 3;
		len -= 3;
	}

	// left with 2 bytes or less (terminator packet)
	switch (len) {
	case 0:
		midi_usb_tx_buf[i++] = p | 0x05;
		midi_usb_tx_buf[i++] = 0xf7;
		midi_usb_tx_buf[i++] = 0;
		midi_usb_tx_buf[i++] = 0;
	break;

	case 1:
		midi_usb_tx_buf[i++] = p | 0x06;
		midi_usb_tx_buf[i++] = sysdata[0];
		midi_usb_tx_buf[i++] = 0xf7;
		midi_usb_tx_buf[i++] = 0;
	break;

	case 2:
		midi_usb_tx_buf[i++] = p | 0x07;
		midi_usb_tx_buf[i++] = sysdata[0];
		midi_usb_tx_buf[i++] = sysdata[1];
		midi_usb_tx_buf[i++] = 0xf7;
	break;

	default:
	break;
	}

	if (mudi_midi_usb_obq_free_buffers() >=
			(mudi_midi_usb_bytes_to_buffers(i) + MUDI_MIDI_USB_TX_RESERVE_BUFFERS)) {
		muc.midiusbdriver->vmt->write(muc.midiusbdriver, midi_usb_tx_buf, i);
	}
	chMtxUnlock(&midi_usb_tx_mtx);
}

//---------------------------------------------------------------------------------
void mudi_midi_usb_receivePacket(const midi_pkt_t *pkt) {
	size_t sysex_bytes_avail;
	int received;

	mudi_message_t msg;
	msg.sender = MUDI_MIDI_USB_MODULE_ID;

	//System Real-Time (0xF8..0xFF) must be recognised by its STATUS BYTE, not by the
	//USB-MIDI CIN nibble: some hosts frame realtime with a CIN other than 0xF (observed:
	//Timing Clock arriving with CIN 0x7), which would otherwise fall into the SysEx-end
	//group (case 0x5/0x6/0x7) below, fail the trailing-0xF7 test and be silently dropped.
	//Handle it here from the status byte, independently of the CIN, then return.
	if (pkt->b[0] >= MUDI_MIDI_TIMING_CLOCK) {   /* 0xF8..0xFF */
		msg.messageCode = MUDI_MSG_CODE_MIDI_IN_CLOCK_EVENT;
#if defined(MUDI_USE_TRANSPORT) && MUDI_USE_TRANSPORT == TRUE
		switch (pkt->b[0]) {
		case (MUDI_MIDI_TIMING_CLOCK):
			mudi_transport_parse_timing_message(msg.sender);
		break;
		case (MUDI_MIDI_START):
		case (MUDI_MIDI_CONTINUE):
			if ((config_ptr->transport_config.use_midi_start == 1) && (config_ptr->transport_config.sync_source == MT_SYNC_SOURCE_USB)) {
				mudi_transport_play(0, 1);
			}
		break;
		case (MUDI_MIDI_STOP):
			if ((config_ptr->transport_config.use_midi_start == 1) && (config_ptr->transport_config.sync_source == MT_SYNC_SOURCE_USB)) {
				mudi_transport_stop(1);
			}
		break;
		default:
		break;
		}
#endif
		msg.msg_data[0] = pkt->b[0];
		msg.msg_len = 1;
		mudi_engine_send_message(&msg, 0);
		return;
	}

	switch (pkt->type) {
	case 0x2:
		//0x2 2 Two-byte System Common messages like MTC, SongSelect, etc.
	break;
	case 0x3:
		//0x3 3 Three-byte System Common messages like SPP, etc.
		switch (pkt->b[0]) {
		case (MUDI_MIDI_SONG_POSITION): {
#if defined(MUDI_USE_TRANSPORT) && MUDI_USE_TRANSPORT == TRUE
			if ((config_ptr->transport_config.use_midi_start == 1) && (config_ptr->transport_config.sync_source == MT_SYNC_SOURCE_USB)) {
				mudi_transport_stop(1);
			}

			msg.msg_data[0] = pkt->b[0];
			msg.msg_data[1] = pkt->b[1];
			msg.msg_data[2] = pkt->b[2];
			msg.msg_len = 3;
			mudi_engine_send_message(&msg, 0);
			break;
#endif
		}
		}
	break;
	case 0x4:
		// SysEx Start Or Continue
		if (((pkt->b[0] == 0xF0) && (pkt->b[1] == SYSEXCL_MANUF1) && (pkt->b[2] == SYSEXCL_MANUF2)) || ((pkt->b[0] == 0xF0) && (pkt->b[1] == 0x7E)) || ((pkt->b[0] == 0xF0) && (pkt->b[1] == SYSEXCL_MANUF3))) {
			sysex_state.len = 0;
		}
		// else
		{
			sysex_bytes_avail = sizeof(sysex_state.buf) - sysex_state.len;
			memcpy(&(sysex_state.buf[sysex_state.len]), &(pkt->b[0]), midiusb_min(sysex_bytes_avail, 3));
			sysex_state.len += midiusb_min(sysex_bytes_avail, 3);
		}
	break;

		// SysEx ends
	case 0x5:
	case 0x6:
	case 0x7:
		received = pkt->type - 4;
		if (pkt->b[received - 1] == 0xF7) {
			//do not copy the F7
			--received;
			sysex_bytes_avail = sizeof(sysex_state.buf) - sysex_state.len;
			memcpy(&(sysex_state.buf[sysex_state.len]), &(pkt->b[0]), midiusb_min(sysex_bytes_avail, received));
			sysex_state.len += midiusb_min(sysex_bytes_avail, received);

			if (sysex_state.len > 0) //at least 1 byte data
					{
				//F0 and F7 not passed
				mudi_engine_parse_sysex(&(sysex_state.buf[1]), sysex_state.len - 1);
			}
		}
		sysex_state.len = 0;
	break;
	case 0x8:
	case 0x9: {
		//0x8 3 Note-off
		//0x9 3 Note-on
		msg.messageCode = MUDI_MSG_CODE_MIDI_IN_NOTE_MSG_EVENT;
		msg.msg_data[0] = pkt->b[0];
		msg.msg_data[1] = pkt->b[1];
		msg.msg_data[2] = pkt->b[2];
		msg.msg_len = 3;
		mudi_engine_send_message(&msg, 0);
		break;
	}
	case 0xA:
		//0xA 3 Poly-KeyPress
	break;
	case 0xB: {
		//0xB 3 Control Change
		msg.messageCode = MUDI_MSG_CODE_MIDI_IN_CONTROL_CHANGE_MSG_EVENT;

		msg.msg_data[0] = pkt->b[0];
		msg.msg_data[1] = pkt->b[1];
		msg.msg_data[2] = pkt->b[2];
		msg.msg_len = 3;
		mudi_engine_send_message(&msg, 0);
		break;
	}
	case 0xC:
	case 0xD:
		//0xC 2 Program Change
		//0xD 2 Channel Pressure
		msg.messageCode = MUDI_MSG_CODE_MIDI_IN_CH_VOICE_MODE_MSG_EVENT;

		msg.msg_data[0] = pkt->b[0];
		msg.msg_data[1] = pkt->b[1];
		msg.msg_data[2] = 0;
		msg.msg_len = 3;
		mudi_engine_send_message(&msg, 0);
	break;
	case 0xE:
		//0xE 3 PitchBend Change
	break;
	case 0xF: {
		//0xF 1/3 Realtime messages
		msg.sender = MUDI_MIDI_USB_MODULE_ID;
		msg.messageCode = MUDI_MSG_CODE_MIDI_IN_CLOCK_EVENT;

#if defined(MUDI_USE_TRANSPORT) && MUDI_USE_TRANSPORT == TRUE
		switch (pkt->b[0]) {
		case (MUDI_MIDI_TIMING_CLOCK): {
			mudi_transport_parse_timing_message(msg.sender);

			msg.msg_data[0] = pkt->b[0];
			msg.msg_len = 1;
			mudi_engine_send_message(&msg, 0);
			break;
		}
		case (MUDI_MIDI_START): {
			if ((config_ptr->transport_config.use_midi_start == 1) && (config_ptr->transport_config.sync_source == MT_SYNC_SOURCE_USB)) {
				mudi_transport_play(0, 1);
			}

			msg.msg_data[0] = pkt->b[0];
			msg.msg_len = 1;
			mudi_engine_send_message(&msg, 0);
			break;
		}
		case (MUDI_MIDI_STOP): {
			if ((config_ptr->transport_config.use_midi_start == 1) && (config_ptr->transport_config.sync_source == MT_SYNC_SOURCE_USB)) {
				mudi_transport_stop(1);
			}

			msg.msg_data[0] = pkt->b[0];
			msg.msg_len = 1;
			mudi_engine_send_message(&msg, 0);
			break;
		}
		case (MUDI_MIDI_CONTINUE): {
			if ((config_ptr->transport_config.use_midi_start == 1) && (config_ptr->transport_config.sync_source == MT_SYNC_SOURCE_USB)) {
				mudi_transport_play(0, 1);
			}

			msg.msg_data[0] = pkt->b[0];
			msg.msg_len = 1;
			mudi_engine_send_message(&msg, 0);
			break;
		}
		default:
			break;
		}
#endif
		break;
	}
	}
}
