/*
 * mudi_test.c
 *
 *  Created on: 25/apr/2021
 *      Author: MarcoLetteri
 */

#include "mudi.h"

void mudi_test_sendNoteON(uint8_t note, uint8_t velocity) {
	mudi_message_t msg;
	msg.messageCode = MUDI_MSG_CODE_MIDI_OUT_MSG_EVENT;
	msg.msg_data[0] = MIDI_NOTE_ON;
	msg.msg_data[1] = note;
	msg.msg_data[2] = velocity;
	msg.msg_len = 3;
	mudi_engine_send_message(&msg, 1);
}

void mudi_test_sendNoteOFF(uint8_t note, uint8_t velocity) {
	mudi_message_t msg;
	msg.messageCode = MUDI_MSG_CODE_MIDI_OUT_MSG_EVENT;
	msg.msg_data[0] = MIDI_NOTE_OFF;
	msg.msg_data[1] = note;
	msg.msg_data[2] = velocity;
	msg.msg_len = 3;
	mudi_engine_send_message(&msg, 1);
}
