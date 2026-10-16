/*
 * mudi_midi_serial.c
 *
 *  Created on: 15/apr/2021
 *      Author: MarcoLetteri
 */

#include "mudi.h"

static const SerialConfig midi_serial_port_config = { 31250, 0,
USART_CR2_STOP1_BITS, 0 };

midi_serial_play_t msp;
extern mudi_config_t *config_ptr;

void mudi_midi_serial_manage_midi_message(uint8_t isMidiRunningStatus, uint8_t rsByte);

static THD_WORKING_AREA(serial_midi_thread_wa, 512 + MUDI_MIDI_USB_SYSEX_MAX_LEN);
static THD_FUNCTION(serial_midi_thread, arg) {
	(void) arg;
	chRegSetThreadName("serial_midi_receiver");

	uint8_t isMidiRunningStatus = 1;
	uint8_t runningStatusByte = 0;

	while (1) {
		sdRead(config_ptr->midi_serial_config.serialDriver, &msp.serial_message[0], 1);

		if(msp.serial_message[0] != 0) {
			if (msp.serial_message[0] > 127) {
				isMidiRunningStatus = 0;
				//Is a STATUS MIDI Message
				//Manage MIDI Message...
				runningStatusByte = msp.serial_message[0];
				mudi_midi_serial_manage_midi_message(isMidiRunningStatus, runningStatusByte);
			} else {
				//MIDI Running Status management...
				isMidiRunningStatus = 1;
				//Manage MIDI Message...
				mudi_midi_serial_manage_midi_message(isMidiRunningStatus, runningStatusByte);
			}
		}
	}
}

void mudi_midi_serial_init() {
}

void mudi_midi_serial_start() {
	sdStart(config_ptr->midi_serial_config.serialDriver, &midi_serial_port_config);

	chThdCreateStatic(serial_midi_thread_wa, sizeof(serial_midi_thread_wa),
	NORMALPRIO + 1, serial_midi_thread, NULL);
}

void mudi_midi_serial_manage_midi_message(uint8_t isMidiRunningStatus, uint8_t runningStatusByte) {

	if ((msp.serial_message[0] >> 4) == 0x0F) {
		mudi_message_t msg;
		msg.sender = MUDI_MIDI_SERIAL_MODULE_ID;
		msg.messageCode = MUDI_MSG_CODE_MIDI_IN_CLOCK_EVENT;

		switch (msp.serial_message[0]) {
		case (MUDI_MIDI_TIMING_CLOCK): {
#if defined(MUDI_USE_TRANSPORT) && MUDI_USE_TRANSPORT == TRUE
			mudi_transport_parse_timing_message(msg.sender);

			msg.msg_data[0] = msp.serial_message[0];
			msg.msg_len = 1;
			mudi_engine_send_message(&msg, 0);
#endif
			break;
		}
		case (MUDI_MIDI_START): {
#if defined(MUDI_USE_TRANSPORT) && MUDI_USE_TRANSPORT == TRUE
			if((config_ptr->transport_config.use_midi_start == 1) &&
					(config_ptr->transport_config.sync_source == MT_SYNC_SOURCE_MIDI)) {
				mudi_transport_play(0, 1);
			}

			msg.msg_data[0] = msp.serial_message[0];
			msg.msg_len = 1;
			mudi_engine_send_message(&msg, 0);
#endif
			break;
		}
		case (MUDI_MIDI_STOP): {
#if defined(MUDI_USE_TRANSPORT) && MUDI_USE_TRANSPORT == TRUE
			if((config_ptr->transport_config.use_midi_start == 1) &&
					(config_ptr->transport_config.sync_source == MT_SYNC_SOURCE_MIDI)) {
				mudi_transport_stop(1);
			}

			msg.msg_data[0] = msp.serial_message[0];
			msg.msg_len = 1;
			mudi_engine_send_message(&msg, 0);
#endif
			break;
		}
		case (MUDI_MIDI_CONTINUE): {
#if defined(MUDI_USE_TRANSPORT) && MUDI_USE_TRANSPORT == TRUE
			if((config_ptr->transport_config.use_midi_start == 1) &&
					(config_ptr->transport_config.sync_source == MT_SYNC_SOURCE_MIDI)) {
				mudi_transport_play(0, 1);
			}

			msg.msg_data[0] = msp.serial_message[0];
			msg.msg_len = 1;
			mudi_engine_send_message(&msg, 0);
#endif
			break;
		}
		case (MUDI_MIDI_SONG_POSITION): {
#if defined(MUDI_USE_TRANSPORT) && MUDI_USE_TRANSPORT == TRUE
			if((config_ptr->transport_config.use_midi_start == 1) &&
					(config_ptr->transport_config.sync_source == MT_SYNC_SOURCE_MIDI)) {
				mudi_transport_stop(1);
			}

			sdRead(config_ptr->midi_serial_config.serialDriver, &msp.serial_message[1], 2);

			msg.msg_data[0] = msp.serial_message[0];
			msg.msg_data[1] = msp.serial_message[1];
			msg.msg_data[2] = msp.serial_message[2];
			msg.msg_len = 3;
			mudi_engine_send_message(&msg, 0);
#endif
			break;
		}
		default:
			//SYSTEM EXCLUSIVE
			break;
		}
	} else if ((msp.serial_message[0] >> 4) == 0x0C || (msp.serial_message[0] >> 4) == 0x0D) {
		//is a Channel Voice or Channel Mode message
		sdRead(config_ptr->midi_serial_config.serialDriver, &msp.serial_message[1], 1);

		mudi_message_t msg;
		msg.sender = MUDI_MIDI_SERIAL_MODULE_ID;
		msg.messageCode = MUDI_MSG_CODE_MIDI_IN_CH_VOICE_MODE_MSG_EVENT;
		msg.msg_data[0] = msp.serial_message[0];
		msg.msg_data[1] = msp.serial_message[1];
		msg.msg_data[2] = 0;
		msg.msg_len = 3;
		mudi_engine_send_message(&msg, 0);

	} else {
		//NOTE ON, NOTE OFF etc...
		if (!isMidiRunningStatus) {
			sdRead(config_ptr->midi_serial_config.serialDriver, &msp.serial_message[1], 2);
		} else {
			sdRead(config_ptr->midi_serial_config.serialDriver, &msp.serial_message[2], 1);
			msp.serial_message[1] = msp.serial_message[0];
			msp.serial_message[0] = runningStatusByte;
		}

		mudi_message_t msg;
		msg.sender = MUDI_MIDI_SERIAL_MODULE_ID;
		msg.messageCode = MUDI_MSG_CODE_MIDI_IN_NOTE_MSG_EVENT;
		msg.msg_data[0] = msp.serial_message[0];
		msg.msg_data[1] = msp.serial_message[1];
		msg.msg_data[2] = msp.serial_message[2];
		msg.msg_len = 3;
		mudi_engine_send_message(&msg, 0);
	}
}

void mudi_midi_serial_send(mudi_message_t* swm) {
	uint8_t mlen = mudi_utils_get_midi_message_length(swm->msg_data[0]);
	SerialDriver *sd = config_ptr->midi_serial_config.serialDriver;

	if (mlen == 0) {
		//Is a SYSEX Message (handled elsewhere)
		return;
	}

	/* Non-blocking, atomic DIN MIDI out: only emit if the WHOLE message fits in
	 * the serial TX queue, otherwise drop it. This keeps the sequencer tick
	 * thread (the only caller) from ever blocking on DIN backpressure and avoids
	 * partial/corrupt MIDI on the wire. The TX ISR only frees space, so the
	 * check is a conservative lower bound; the following sdPut()s cannot block.
	 * (Design: plan glowing-sphinx.) */
	if (oqGetEmptyI(&sd->oqueue) < (size_t)mlen) {
		return;
	}

	switch (mlen) {
	case (1):
		sdPut(sd, swm->msg_data[0]);
		break;
	case (2):
		sdPut(sd, swm->msg_data[0]);
		sdPut(sd, swm->msg_data[1]);
		break;
	case (3):
		sdPut(sd, swm->msg_data[0]);
		sdPut(sd, swm->msg_data[1]);
		sdPut(sd, swm->msg_data[2]);
		break;
	}
}

void mudi_midi_serial_send_sysex(mudi_message_t* swm) {
	sdPut(config_ptr->midi_serial_config.serialDriver, 0xF0);
	sdPut(config_ptr->midi_serial_config.serialDriver, SYSEXCL_MANUF1);
	sdPut(config_ptr->midi_serial_config.serialDriver, SYSEXCL_MANUF2);
	sdPut(config_ptr->midi_serial_config.serialDriver, SYSEXCL_MANUF3);
	sdPut(config_ptr->midi_serial_config.serialDriver, SYSEXCL_DEVID);
	sdPut(config_ptr->midi_serial_config.serialDriver, SYSEXCL_DEVMODEL);

	for (uint8_t i = 0; i < swm->msg_len; i++) {
		sdPut(config_ptr->midi_serial_config.serialDriver, swm->msg_data[i]);
	}
	sdPut(config_ptr->midi_serial_config.serialDriver, 0xF7);
}

void mudi_midi_serial_send_mmc(uint8_t command) {
	sdPut(config_ptr->midi_serial_config.serialDriver, 0xF0);
	sdPut(config_ptr->midi_serial_config.serialDriver, 0x7F);
	sdPut(config_ptr->midi_serial_config.serialDriver, 0x7F);
	sdPut(config_ptr->midi_serial_config.serialDriver, 0x06);
	sdPut(config_ptr->midi_serial_config.serialDriver, command);
	sdPut(config_ptr->midi_serial_config.serialDriver, 0xF7);
}
