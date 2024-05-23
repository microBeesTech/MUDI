/*
 * chord.c
 *
 *  Created on: 28/ott/2019
 *      Author: Administrator
 */

#include "mudi.h"

extern mudi_config_t *config_ptr;

uint8_t chord_midi_ch;
uint8_t enabled;

void mudi_chord_add_note(uint8_t note, uint8_t reset) {
  if (reset) {
  	config_ptr->mudi_play_status.chord.chord_len = 0;
  	config_ptr->mudi_play_status.chord.lowest_note = note;
  }
  else {
    if (note > config_ptr->mudi_play_status.chord.lowest_note) {
      uint8_t interval = (note - config_ptr->mudi_play_status.chord.lowest_note);
      uint8_t addNote = 1;

      /** Check if the note is also in the chord **/
      for (uint8_t i = 0; i < config_ptr->mudi_play_status.chord.chord_len; i++) {
        if (config_ptr->mudi_play_status.chord.intervals[i] == interval) {
          addNote = 0;
        }
      }

      if (addNote) {
        config_ptr->mudi_play_status.chord.intervals[config_ptr->mudi_play_status.chord.chord_len] = interval;
        config_ptr->mudi_play_status.chord.chord_len++;
      }
    }
    else if (note < config_ptr->mudi_play_status.chord.lowest_note) {
      uint8_t offset = config_ptr->mudi_play_status.chord.lowest_note - note;
      config_ptr->mudi_play_status.chord.lowest_note = note;

      /** recalculate intervals **/
      for (uint8_t i = 0; i < config_ptr->mudi_play_status.chord.chord_len; i++) {
        config_ptr->mudi_play_status.chord.intervals[i] = config_ptr->mudi_play_status.chord.intervals[i] + offset;
      }

      config_ptr->mudi_play_status.chord.chord_len++;
    }
  }
}

void mudi_chord_play(uint8_t note, uint8_t velocity) {
  for (uint8_t i = 0; i < config_ptr->mudi_play_status.chord.chord_len; i++) {

		mudi_message_t msg;
		msg.sender = MUDI_CHORD_MODULE_ID;
		msg.messageCode = MUDI_MSG_CODE_MIDI_OUT_MSG_EVENT;

		msg.msg_data[0] = MUDI_MIDI_NOTE_ON | chord_midi_ch;
		msg.msg_data[1] = note + config_ptr->mudi_play_status.chord.intervals[i];
		msg.msg_data[2] = velocity;
		msg.msg_len = 3;
		mudi_engine_send_message(&msg, 0);
  }
}

void mudi_chord_stop(uint8_t note) {
  for (uint8_t i = 0; i < config_ptr->mudi_play_status.chord.chord_len; i++) {

		mudi_message_t msg;
		msg.sender = MUDI_CHORD_MODULE_ID;
		msg.messageCode = MUDI_MSG_CODE_MIDI_OUT_MSG_EVENT;

		msg.msg_data[0] = MUDI_MIDI_NOTE_OFF | chord_midi_ch;
		msg.msg_data[1] = note + config_ptr->mudi_play_status.chord.intervals[i];
		msg.msg_data[2] = 0;
		msg.msg_len = 3;
		mudi_engine_send_message(&msg, 0);
  }
}

void mudi_chord_set_midi_channel(uint8_t midi_ch) {
	chord_midi_ch = midi_ch;
}

uint8_t mudi_chord_is_enabled() {
	return enabled;
}

void mudi_chord_enable(uint8_t shouldBeEnabled) {
	enabled = shouldBeEnabled;
}
