/*
 * mudi_test.c
 *
 *  Created on: 25/apr/2021
 *      Author: MarcoLetteri
 */

#include "mudi.h"

void mudi_test_event_keybed_note(uint8_t note_number, uint8_t velocity, uint8_t midiStatus) {
	mudi_message_t msg;
	msg.messageCode = MUDI_MSG_CODE_MIDI_OUT_MSG_EVENT;
	msg.msg_data[0] = midiStatus;
	msg.msg_data[1] = note_number;
	msg.msg_data[2] = velocity;
	msg.msg_len = 3;
	mudi_engine_send_message(&msg, 1);
}
