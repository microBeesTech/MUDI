/*
 * seq_arp.c
 *
 *  Created on: 26/ott/2019
 *      Author: Administrator
 */
#include "mudi.h"

//extern swing_settings_t swing_settings;
//extern swing_play_status_t play_status;
//extern swing_buttons_t btn_memory;
//extern swing_keys_t sw_keys;
extern mudi_config_t *config_ptr;

//Private functions
void _mudi_arp_play_next_note(void);

uint8_t arp_note_counter = 0;
uint8_t arp_note_number = 0xFF;
uint8_t arp_note_velocity = 0;
uint8_t arp_midi_ch = 0;

/** ARPEGGIATOR variables **/
uint8_t arp_notes_active[MUDI_ARP_CHORD_MAX_NOTES];
uint8_t arp_vel_active[MUDI_ARP_CHORD_MAX_NOTES];
uint8_t arp_order_active[MUDI_ARP_CHORD_MAX_NOTES];
uint8_t arp_transposition_active[MUDI_ARP_CHORD_MAX_NOTES];

uint8_t arp_num_notes_active;

uint8_t arp_index;
uint8_t arp_pattern;
uint8_t arp_octave;
uint8_t current_octave_shift, next_octave_shift;
uint8_t arp_step;
uint8_t arp_sub_step;
uint8_t play_at_tick;

int8_t arp_transposition_value = 0;

void mudi_arp_init(float time_division) {
}

void mudi_arp_manage_tick_message(uint8_t tick_number) {
	play_at_tick = 0;

	if (arp_note_counter % 2) {
		play_at_tick = config_ptr->mudi_play_status.swing_ticks;
	}

	if (tick_number == play_at_tick) {
		if (arp_index == 0) {
			uint8_t actCounter = 0;

			//Calculate octave shift
			if(arp_octave > 1) {
				current_octave_shift = next_octave_shift;
				next_octave_shift = (current_octave_shift + 1) % arp_octave;
			} else {
				current_octave_shift = 0;
			}

			//Load new arpeggiator notes and apply octave shift
			//Bound actCounter to the arp buffers (defensive: never overflow arp_*_active[]).
			for (uint8_t y = 0; y < config_ptr->mudi_play_status.stats.playing_notes_count
			                    && actCounter < MUDI_ARP_CHORD_MAX_NOTES; y++) {
				arp_notes_active[actCounter] = config_ptr->mudi_play_status.playing_notes[y] + (current_octave_shift * 12);
				arp_vel_active[actCounter] = config_ptr->mudi_play_status.playing_vel[y];
				arp_order_active[actCounter] = config_ptr->mudi_play_status.playing_order[y] + (current_octave_shift * 12);
				actCounter++;
			}

			arp_num_notes_active = actCounter;
		}

		if (arp_num_notes_active) {
			_mudi_arp_play_next_note();
		}
	} else {
		uint8_t noteOffTick = config_ptr->mudi_play_status.gate_ticks + play_at_tick;

		if (noteOffTick > config_ptr->mudi_play_status.ticks_per_step)
			noteOffTick = config_ptr->mudi_play_status.ticks_per_step;

		if ((tick_number == noteOffTick)) {
			if (arp_num_notes_active > 0) {
				if (arp_note_number != 0xFF) {

					mudi_message_t msg;
					msg.sender = MUDI_ARPEGGIATOR_MODULE_ID;
					msg.messageCode = MUDI_MSG_CODE_MIDI_OUT_MSG_EVENT;

					msg.msg_data[0] = MUDI_MIDI_NOTE_OFF | arp_midi_ch;
					msg.msg_data[1] = arp_note_number;
					msg.msg_data[2] = 64;
					msg.msg_len = 3;
					mudi_engine_send_message(&msg, 0);
				}
			}
		}
	}

	if (tick_number == (config_ptr->mudi_play_status.ticks_per_step - 1)) {
		arp_note_counter++;
	}
}

void mudi_arp_set_transposition(int8_t t_value) {
	arp_transposition_value = t_value;
}

void _mudi_arp_play_next_note() {
	if (config_ptr->mudi_play_status.stats.playing_notes_count > 0) {
		switch (arp_pattern) {
		case ARP_PATTERN_UP: {
			arp_step = 0;
			arp_note_number = arp_notes_active[arp_index];
			arp_note_velocity = arp_vel_active[arp_index];
			arp_index = ((arp_index + 1) % arp_num_notes_active);
			break;
		}
		case ARP_PATTERN_DOWN: {
			arp_step = 0;
			arp_note_number = arp_notes_active[arp_num_notes_active - arp_index
					- 1];
			arp_note_velocity = arp_vel_active[arp_num_notes_active - arp_index
					- 1];
			arp_index = ((arp_index + 1) % arp_num_notes_active);
			break;
		}
		case ARP_PATTERN_EXCL: {
			if (arp_num_notes_active > 1) {
				if (!(arp_step % 2)) {
					arp_note_number = arp_notes_active[arp_index];
					arp_note_velocity = arp_vel_active[arp_index];
					arp_index++;
					if (arp_index == (arp_num_notes_active - 1)) {
						arp_step++;
						arp_index = 0;
					}
				} else {
					arp_note_number = arp_notes_active[arp_num_notes_active
							- arp_index - 1];
					arp_note_velocity = arp_vel_active[arp_num_notes_active
							- arp_index - 1];
					arp_index++;
					if (arp_index == (arp_num_notes_active - 1)) {
						arp_step++;
						arp_index = 0;
					}
				}
			} else {
				arp_note_number = arp_notes_active[arp_index];
				arp_note_velocity = arp_vel_active[arp_index];
			}
			break;
		}
		case ARP_PATTERN_UP_2: {
			arp_note_number = arp_notes_active[arp_index];
			arp_note_velocity = arp_vel_active[arp_index];
			if (arp_step % 2) {
				arp_index = ((arp_index + 1) % arp_num_notes_active);
			}
			arp_step++;
			break;
		}
		case ARP_PATTERN_DOWN_2: {
			arp_note_number = arp_notes_active[arp_num_notes_active - arp_index
					- 1];
			arp_note_velocity = arp_vel_active[arp_num_notes_active - arp_index
					- 1];
			if (arp_step % 2) {
				arp_index = ((arp_index + 1) % arp_num_notes_active);
			}
			arp_step++;
			break;
		}
		case ARP_PATTERN_EXCL_2: {
			//EXC 2
			if (arp_num_notes_active > 1) {
				if (!(arp_step % 2)) {
					arp_note_number = arp_notes_active[arp_index];
					arp_note_velocity = arp_vel_active[arp_index];

					if (arp_sub_step % 2) {
						arp_index++;
						if (arp_index == (arp_num_notes_active - 1)) {
							arp_step++;
							arp_index = 0;
						}
					}
					arp_sub_step++;

				} else {
					arp_note_number = arp_notes_active[arp_num_notes_active
							- arp_index - 1];
					arp_note_velocity = arp_vel_active[arp_num_notes_active
							- arp_index - 1];

					if (arp_sub_step % 2) {
						arp_index++;
						if (arp_index == (arp_num_notes_active - 1)) {
							arp_step++;
							arp_index = 0;
						}
					}
					arp_sub_step++;
				}
			} else {
				arp_note_number = arp_notes_active[arp_index];
				arp_note_velocity = arp_vel_active[arp_index];
			}
			break;
		}
		case ARP_PATTERN_ORDER: {
			arp_step = 0;
			for (uint8_t ind = 0; ind < config_ptr->mudi_play_status.stats.playing_notes_count; ind++) {
				if (arp_order_active[ind] == arp_index) {
					arp_note_number =
							arp_notes_active[arp_order_active[arp_index]];
					arp_note_velocity =
							arp_vel_active[arp_order_active[arp_index]];
				}
			}
			arp_index = ((arp_index + 1) % arp_num_notes_active);
			break;
		}
		case ARP_PATTERN_RAND: {
			int random_number = rand() % arp_num_notes_active;
			arp_note_number = arp_notes_active[random_number];
			arp_note_velocity = arp_vel_active[random_number];
			arp_index = ((arp_index + 1) % arp_num_notes_active);
			break;
		}
		case ARP_PATTERN_INCL: {
			if (arp_num_notes_active > 1) {
				if (!(arp_step % 2)) {
					arp_note_number = arp_notes_active[arp_index];
					arp_note_velocity = arp_vel_active[arp_index];
					arp_index++;
					if (arp_index == arp_num_notes_active) {
						arp_step++;
						arp_index = 0;
					}
				} else {
					arp_note_number = arp_notes_active[arp_num_notes_active - arp_index - 1];
					arp_note_velocity = arp_vel_active[arp_num_notes_active	- arp_index - 1];
					arp_index++;
					if (arp_index == arp_num_notes_active) {
						arp_step++;
						arp_index = 0;
					}
				}
			} else {
				arp_note_number = arp_notes_active[arp_index];
				arp_note_velocity = arp_vel_active[arp_index];
			}
			break;
		}
		}

		arp_note_number += arp_transposition_value;

		mudi_message_t msg;
		msg.sender = MUDI_ARPEGGIATOR_MODULE_ID;
		msg.messageCode = MUDI_MSG_CODE_MIDI_OUT_MSG_EVENT;

		msg.msg_data[0] = MUDI_MIDI_NOTE_ON | arp_midi_ch;
		msg.msg_data[1] = arp_note_number;
		msg.msg_data[2] = arp_note_velocity;
		msg.msg_len = 3;
		mudi_engine_send_message(&msg, 0);
	} else {
		arp_index = 0;
	}
}

void mudi_arp_reset() {
	arp_index = 0;
	arp_step = 0;
	arp_note_counter = 0;

	current_octave_shift = 0;
	next_octave_shift = 0;
}

void mudi_arp_set_midi_channel(uint8_t midi_ch) {
	arp_midi_ch = midi_ch;
}

void mudi_arp_set_pattern(uint8_t pattern_num) {
	arp_pattern = pattern_num;
}

void mudi_arp_set_octave(uint8_t oct_num) {
	arp_octave = oct_num + 1;
	current_octave_shift = 0;
	next_octave_shift = 0;
}
