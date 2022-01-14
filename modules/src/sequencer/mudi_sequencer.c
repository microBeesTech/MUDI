/*
 * sequencer.c
 *
 *  Created on: 14/gen/2022
 *      Author: MarcoLetteri
 */

#include "mudi.h"

extern mudi_config_t *config_ptr;

uint8_t seq_note_counter = 0;

uint8_t seq_index = 0;
uint8_t seq_current_step = 0;
uint8_t seq_current_sequence = 0xFF;
uint8_t seq_next_sequence = 0;
uint16_t noteOffTick = 0;

int8_t seq_transposition_value = 0;

void mudi_sequencer_tick(uint16_t tick_number) {
	uint16_t play_at_tick = 0;

	if (seq_note_counter % 2) {
		play_at_tick = config_ptr->sequencer_config.sequence_swing_ticks;
	}

	if (tick_number == play_at_tick) {
		//Calculate Note Off tick...
		noteOffTick = config_ptr->sequencer_config.sequence_gate_ticks + play_at_tick - 2;
		if (noteOffTick > (MT_ENGINE_TPQN - 1)) {
			noteOffTick = (MT_ENGINE_TPQN - 1);
		}

		//Play sequence note
		mudi_sequencer_play_next_step_notes();

	} else {
		if ((tick_number == noteOffTick)) {
			//Stops sequence note
			mudi_sequencer_send_step_note_off();

			//Manage sequence change only after NOTE OFF sent
			if (seq_next_sequence != seq_current_sequence) {
				switch (config_ptr->sequencer_config.next_seq_mode) {
				case (NEXT_SEQ_INSTANT_CONTINUE): {
					seq_current_sequence = seq_next_sequence;
					config_ptr->sequencer_config.sequence_swing_ticks = config_ptr->sequencer_config.sequences[seq_current_sequence].seq_swing_ticks;
					config_ptr->sequencer_config.sequence_gate_ticks = config_ptr->sequencer_config.sequences[seq_current_sequence].seq_gate_ticks;
					if (seq_current_step > config_ptr->sequencer_config.sequences[seq_current_sequence].seq_length) {
						seq_index = 0;
						seq_current_step = 0;
					}
					break;
				}
				case (NEXT_SEQ_END): {
					if (seq_current_step == 0) {
						seq_current_sequence = seq_next_sequence;
						config_ptr->sequencer_config.sequence_swing_ticks = config_ptr->sequencer_config.sequences[seq_current_sequence].seq_swing_ticks;
						config_ptr->sequencer_config.sequence_gate_ticks = config_ptr->sequencer_config.sequences[seq_current_sequence].seq_gate_ticks;
					}
					break;
				}
				case (NEXT_SEQ_INSTANT_RESET): {
					//swing_seq_reset(1);
					seq_index = 0;
					seq_current_step = 0;
					seq_current_sequence = seq_next_sequence;
					config_ptr->sequencer_config.sequence_swing_ticks = config_ptr->sequencer_config.sequences[seq_current_sequence].seq_swing_ticks;
					config_ptr->sequencer_config.sequence_gate_ticks = config_ptr->sequencer_config.sequences[seq_current_sequence].seq_gate_ticks;
					break;
				}
				}
			}
		}
	}

	if (tick_number == (MT_ENGINE_TPQN - 1)) {
		seq_note_counter++;
		if(seq_note_counter == config_ptr->sequencer_config.steps) {
			seq_note_counter = 0;
		}
	}
}


void mudi_sequencer_play_next_step_notes() {
	if (config_ptr->sequencer_config.sequences[seq_current_sequence].seq_length > MS_MAX_NUM_SEQUENCE_STEPS) {
		config_ptr->sequencer_config.sequences[seq_current_sequence].seq_length = 64;
	}

	uint8_t seq_prev_step;

	if (seq_current_step == 0) {
		seq_prev_step = config_ptr->sequencer_config.sequences[seq_current_sequence].seq_length - 1;
	} else {
		seq_prev_step = seq_current_step - 1;
	}

	/** Note OFF management (previous step) only for LEGATO notes **/
	for (uint16_t h = (seq_prev_step * MS_MAX_NUM_SEQUENCE_STEP_NOTES); h < (((seq_prev_step + 1) * MS_MAX_NUM_SEQUENCE_STEP_NOTES)); h++) {
		uint8_t prev_note_number = config_ptr->sequencer_config.sequences[seq_current_sequence].seq_notes[h];
		uint8_t prev_note_prop = config_ptr->sequencer_config.sequences[seq_current_sequence].seq_prop[h];

		if (prev_note_prop != SEQ_NOTE_UNDEFINED) {
			if (config_ptr->sequencer_config.sequences[seq_current_sequence].seq_prop[h] == SEQ_NOTE_LEGATO) {
				// Sends NOTE OFF to the note
				/*uint8_t mData[4] = { SWING_MSG_CODE_SEQ_NOTE_EVENT,
				MIDI_NOTE_OFF | swing_settings.midi_user_channel, prev_note_number + seq_transposition[h],
				VELOCITY_ON_NOTE_OFF_VALUE };
				swing_mm_send_message(&mData[0], 4, 1);*/
				mudi_leds_drive_led(SWING_LED_REC_NUM, 0);

			}
		}
	}

	for (uint16_t u = (seq_current_step * MS_MAX_NUM_SEQUENCE_STEP_NOTES); u < (((seq_current_step + 1) * MS_MAX_NUM_SEQUENCE_STEP_NOTES)); u++) {
		if (config_ptr->sequencer_config.sequences[seq_current_sequence].seq_prop[u] != SEQ_NOTE_UNDEFINED) {
			if ((config_ptr->sequencer_config.sequences[seq_current_sequence].seq_prop[u] != SEQ_NOTE_TIE_CONTINUE) && (config_ptr->sequencer_config.sequences[seq_current_sequence].seq_prop[u] != SEQ_NOTE_TIE_END)) {
				config_ptr->sequencer_config.seq_transposition[u] = seq_transposition_value;

				/*uint8_t mData[4] = { SWING_MSG_CODE_SEQ_NOTE_EVENT,
				MIDI_NOTE_ON | swing_settings.midi_user_channel, config_ptr->sequencer_config.sequences[seq_current_sequence].seq_notes[u] + seq_transposition[u], config_ptr->sequencer_config.sequences[seq_current_sequence].seq_vel[u] };
				swing_mm_send_message(&mData[0], 4, 1);*/
				mudi_leds_drive_led(SWING_LED_REC_NUM, 1);

			} else if ((config_ptr->sequencer_config.sequences[seq_current_sequence].seq_prop[u] == SEQ_NOTE_TIE_CONTINUE) || (config_ptr->sequencer_config.sequences[seq_current_sequence].seq_prop[u] == SEQ_NOTE_TIE_END)) {
				config_ptr->sequencer_config.seq_transposition[u] = seq_transposition_value;
			}
		}
	}

	if (seq_current_step == (config_ptr->sequencer_config.sequences[seq_current_sequence].seq_length)) {
		seq_current_step = 0;
	}
}

void mudi_sequencer_send_step_note_off() {
	if (seq_current_sequence < 8) {
		if (config_ptr->sequencer_config.sequences[seq_current_sequence].seq_length > 0) {
			for (uint16_t u = 0; u < MS_MAX_NUM_SEQUENCE_STEP_NOTES; u++) {
				uint8_t seq_note_number = config_ptr->sequencer_config.sequences[seq_current_sequence].seq_notes[u];
				uint8_t seq_note_prop = config_ptr->sequencer_config.sequences[seq_current_sequence].seq_prop[u];

				/** time to send NOTE OFF **/
				if (seq_note_prop != SEQ_NOTE_UNDEFINED) {
					if ((config_ptr->sequencer_config.sequences[seq_current_sequence].seq_prop[u] == SEQ_NOTE_NORMAL) || (config_ptr->sequencer_config.sequences[seq_current_sequence].seq_prop[u] == SEQ_NOTE_TIE_END)) {

						/*uint8_t mData[4] = { SWING_MSG_CODE_SEQ_NOTE_EVENT,
						MIDI_NOTE_OFF | swing_settings.midi_user_channel, seq_note_number + seq_transposition[u], VELOCITY_ON_NOTE_OFF_VALUE };
						swing_mm_send_message(&mData[0], 4, 1);*/
						mudi_leds_drive_led(SWING_LED_REC_NUM, 0);

					}
				}
			}
		}
	}
}
