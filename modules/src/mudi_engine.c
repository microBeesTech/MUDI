/*
 * mudi_engine.c
 *
 *  Created on: 15/apr/2021
 *      Author: MarcoLetteri
 */

#include "mudi.h"

mudi_config_t *config_ptr;

static mudi_message_t buffers[MUDI_MAILBOX_NUM_BUFFERS];

static msg_t free_buffers_queue[MUDI_MAILBOX_NUM_BUFFERS];
static mailbox_t free_buffers;

static msg_t filled_buffers_queue[MUDI_MAILBOX_NUM_BUFFERS];
static mailbox_t filled_buffers;

static THD_WORKING_AREA(waProcessMessageThread, 2048);

void (*cb_ptr)(mudi_message_t*);

static THD_FUNCTION(ProcessMessageThread, arg) {
	(void) arg;

	mudi_message_t *mm;

	while (true) {
		msg_t msg = chMBFetchTimeout(&filled_buffers, (msg_t *) &mm, chTimeMS2I(10));

		if (msg == MSG_OK) {
			mudi_message_t dbgm;

			switch (mm->messageCode) {
			case (MUDI_MSG_CODE_START_BEAT_EVENT): {
				(*cb_ptr)(mm);
				mudi_leds_drive_led(SWING_LED_PLAY_NUM, 1);
				break;
			}
			case (MUDI_MSG_CODE_HALF_BEAT_EVENT): {
				(*cb_ptr)(mm);
				mudi_leds_drive_led(SWING_LED_PLAY_NUM, 0);
				break;
			}
			case (MUDI_MSG_CODE_TRANSPORT_TICK_EVENT): {
				(*cb_ptr)(mm);
				break;
			}
			case (MUDI_MSG_CODE_TRIG_IN_CLOCK_EVENT): {
#if defined(MUDI_USE_TRANSPORT) && MUDI_USE_TRANSPORT == TRUE
				mudi_transport_parse_timing_message(mm->sender);
#endif
				break;
			}
			case (MUDI_MSG_CODE_MIDI_OUT_MSG_EVENT): {
				(*cb_ptr)(mm);
				break;
			}
			case (MUDI_MSG_CODE_MIDI_OUT_CLOCK_EVENT): {
				(*cb_ptr)(mm);
				break;
			}
			case (MUDI_MSG_CODE_MIDI_IN_CLOCK_EVENT): {
				(*cb_ptr)(mm);
				break;
			}
			case (MUDI_MSG_CODE_MIDI_IN_CH_VOICE_MODE_MSG_EVENT): {
				(*cb_ptr)(mm);
				break;
			}
			case (MUDI_MSG_CODE_MIDI_IN_NOTE_MSG_EVENT): {
				(*cb_ptr)(mm);
				break;
			}
			case (MUDI_MSG_CODE_TRIG_OUT_CLOCK_EVENT): {
#if defined(MUDI_USE_TRANSPORT) && MUDI_USE_TRANSPORT == TRUE
				if (config_ptr->transport_config.sync_out_enabled) {
					palWriteLine(config_ptr->transport_config.sync_out_clock_line, mm->msg_data[0]);
				}
#endif
				(*cb_ptr)(mm);
				break;
			}
			case (MUDI_MSG_CODE_SYNC_CLOCK_IN_EVENT):
			case (MUDI_MSG_CODE_SYNC_GATE_IN_EVENT): {
				break;
			}
			case (MUDI_MSG_CODE_KEYBED_EVENT): {
#if defined(MUDI_USE_KEYBED) && MUDI_USE_KEYBED == TRUE
				//mudi_leds_toggle_led(SWING_LED_REC_NUM);

				//Notes from Keybed start from 0 (that is the first key index)...
				//1 - Apply offset board specific
				//2 - Apply Note Transposition
				mm->msg_data[1] = mm->msg_data[1] + config_ptr->keybed_config.keynum_offset + config_ptr->note_transposition;

				if(mudi_utils_is_note_on(mm->msg_data[0], 1)) {
					//Velocity calculation based on velocity curve setting
					mm->msg_data[2] = mudi_utils_US2VelocityByte(chTimeI2US(mm->time));

					//Clean Held notes if no other key is already pressed
					if (config_ptr->mudi_play_status.pressed_keys_count == 0) {
						mudi_engine_play_clean_on_hold_notes();
					}

					if(!mudi_engine_play_contains(mm->msg_data[1], mm->msg_data[2], MUDI_KEYBED_MODULE_ID)) {
						mudi_engine_play_add_note(mm->msg_data[1], mm->msg_data[2], MUDI_KEYBED_MODULE_ID);
						mudi_engine_play_reorder_arrays();
					}
				} else if (mudi_utils_is_note_off(mm->msg_data[0], mm->msg_data[2])) {
					mm->msg_data[2] = config_ptr->keybed_config.velocity_noteoff_value;

					mudi_engine_play_remove_note(mm->msg_data[1], MUDI_KEYBED_MODULE_ID);
				}

				if (config_ptr->transport_play.status != MT_STATUS_PLAY) {
					mudi_engine_play_update_stats();
				}

				/*if(config_ptr->mudi_play_status.playing_notes_count > 0) {
					mudi_leds_drive_led(SWING_LED_OCTP_NUM, 1);
				} else {
					mudi_leds_drive_led(SWING_LED_OCTP_NUM, 0);
				}
				if(config_ptr->mudi_play_status.pressed_keys_count > 0) {
					mudi_leds_drive_led(SWING_LED_OCTM_NUM, 1);
				} else {
					mudi_leds_drive_led(SWING_LED_OCTM_NUM, 0);
				}
				if(config_ptr->mudi_play_status.active_notes_count > 0) {
					mudi_leds_drive_led(SWING_LED_HOLD_NUM, 1);
				} else {
					mudi_leds_drive_led(SWING_LED_HOLD_NUM, 0);
				}

				if (config_ptr->debug.active) {
					dbgm.msg_data[0] = 0x70;
					dbgm.msg_data[1] = config_ptr->mudi_play_status.playing_notes_count;
					dbgm.msg_data[2] = config_ptr->mudi_play_status.pressed_keys_count;
					dbgm.msg_data[3] = config_ptr->mudi_play_status.active_notes_count;
					dbgm.msg_data[4] = config_ptr->mudi_play_status.highest_note;
					dbgm.msg_len = 5;
					mudi_midi_usb_send_sysexclusive(1, &dbgm.msg_data[0], dbgm.msg_len);
				}*/

				(*cb_ptr)(mm);
#endif
				break;
			}
			case (MUDI_MSG_CODE_CUSTOM_EVENT): {
				if (config_ptr->debug.active) {
					//Sends a Debug message on each Custom message if DEBUG is enabled
					dbgm.msg_data[0] = 0x70;
					dbgm.msg_len = 1;

					for (uint8_t i = 0; i < mm->msg_len; i++) {
						dbgm.msg_data[i + 1] = mm->msg_data[i];
						dbgm.msg_len++;
					}

					uint8_t msg[100];
					memcpy(&msg[0], &dbgm.msg_data[0], dbgm.msg_len);
					uint8_t msg_len_7encoded = mudi_utils_data_to_sysex(msg, &dbgm.msg_data[0], dbgm.msg_len);
					dbgm.msg_len = msg_len_7encoded;

					mudi_midi_usb_send_sysexclusive(1, &dbgm.msg_data[0], dbgm.msg_len);
				}
				(*cb_ptr)(mm);
				break;
			}
			}

			(void) chMBPostTimeout(&free_buffers, (msg_t) mm, TIME_IMMEDIATE);
		}
	}
}

void mudi_engine_init(void (*ptr)(mudi_message_t*), mudi_config_t *config) {
	cb_ptr = ptr;
	config_ptr = config;

	chMBObjectInit(&filled_buffers, filled_buffers_queue, MUDI_MAILBOX_NUM_BUFFERS);
	chMBObjectInit(&free_buffers, free_buffers_queue, MUDI_MAILBOX_NUM_BUFFERS);

	for (uint8_t i = 0; i < MUDI_MAILBOX_NUM_BUFFERS; i++) {
		(void) chMBPostTimeout(&free_buffers, (msg_t) &buffers[i], TIME_IMMEDIATE);
	}

	chThdCreateStatic(waProcessMessageThread, sizeof(waProcessMessageThread), NORMALPRIO + 5, ProcessMessageThread, NULL);

#if defined(MUDI_USE_TRANSPORT) && MUDI_USE_TRANSPORT == TRUE
	mudi_transport_init();
	mudi_transport_configure(config->transport_config.sync_source, config->transport_config.sync_out_ppq, config->transport_config.tap_messages);
	mudi_transport_set_scale(config->transport_config.scale);
#endif

#if defined(MUDI_USE_LEDS) && MUDI_USE_LEDS == TRUE
#if defined(MUDI_LEDS_USE_WS2812B) && MUDI_LEDS_USE_WS2812B == TRUE
	mudi_leds_ws2812b_init();
#endif
#if defined(MUDI_LEDS_USE_I2C) && MUDI_LEDS_USE_I2C == TRUE
	mudi_leds_i2c_init();
#endif
#if defined(MUDI_LEDS_USE_SHIFT) && MUDI_LEDS_USE_SHIFT == TRUE
	mudi_leds_init();
#endif
#endif

#if defined(MUDI_USE_MIDI_SERIAL) && MUDI_USE_MIDI_SERIAL == TRUE
	mudi_midi_serial_init();
#endif

#if defined(MUDI_USE_KEYBED) && MUDI_USE_KEYBED == TRUE
	mudi_keybed_init();
#endif

#if defined(MUDI_USE_CV) && MUDI_USE_CV == TRUE
	mudi_cv_init();
#endif
}

void mudi_engine_send_message(mudi_message_t *mm, uint8_t interruptContext) {
	mudi_message_t *mmm;
	msg_t fr;

	if (interruptContext) {
		fr = chMBFetchI(&free_buffers, (msg_t *) &mmm);
	} else {
		fr = chMBFetchTimeout(&free_buffers, (msg_t *) &mmm,
		TIME_IMMEDIATE);
	}

	if (fr == MSG_OK) {
		memcpy(mmm, mm, sizeof(mudi_message_t));

		if (interruptContext) {
			(void) chMBPostI(&filled_buffers, (msg_t) mmm);
		} else {
			(void) chMBPostTimeout(&filled_buffers, (msg_t) mmm,
			TIME_IMMEDIATE);
		}
	} else if (fr == MSG_RESET) {
		//Reset
		config_ptr->debug.mailboxes_reset_cnt++;
	} else {
		//Mailbox full
		config_ptr->debug.mailboxes_full_cnt++;
	}

	config_ptr->debug.mailboxes_free_cnt = chMBGetFreeCountI(&free_buffers);
}

void mudi_engine_start() {
#if defined(MUDI_USE_MIDI_USB) && MUDI_USE_MIDI_USB == TRUE
	mudi_midi_usb_start();
	chThdSleepMilliseconds(500);
#endif

#if defined(MUDI_USE_LEDS) && MUDI_USE_LEDS == TRUE
#if defined(MUDI_LEDS_USE_SHIFT) && MUDI_LEDS_USE_SHIFT == TRUE
	mudi_leds_start();
#endif
#if defined(MUDI_LEDS_USE_I2C) && MUDI_LEDS_USE_I2C == TRUE
	mudi_leds_i2c_start();
#endif
#if defined(MUDI_LEDS_USE_WS2812B) && MUDI_LEDS_USE_WS2812B == TRUE
	mudi_leds_ws2812b_start();
#endif
#endif

#if defined(MUDI_USE_TRANSPORT) && MUDI_USE_TRANSPORT == TRUE
	mudi_transport_start();
#endif

#if defined(MUDI_USE_MIDI_SERIAL) && MUDI_USE_MIDI_SERIAL == TRUE
	mudi_midi_serial_start();
#endif

#if defined(MUDI_USE_KEYBED) && MUDI_USE_KEYBED == TRUE
	mudi_keybed_start();
#endif

#if defined(MUDI_USE_CV) && MUDI_USE_CV == TRUE
	mudi_cv_start();
#endif
}

void mudi_engine_play_clean_on_hold_notes() {
	for (int8_t y = 0; y < config_ptr->mudi_play_status.playing_notes_count; y++) {
		if (config_ptr->mudi_play_status.playing_notes_status[y] == KEY_HOLD_STATE) {

			//sends NOTE_OFF...
			mudi_message_t msg;
			msg.sender = MUDI_ENGINE_MODULE_ID;
			msg.messageCode = MUDI_MSG_CODE_MIDI_OUT_MSG_EVENT;
			msg.msg_data[0] = MIDI_NOTE_OFF | mudi_engine_get_midi_ch_for_source(MUDI_ENGINE_MODULE_ID);
			msg.msg_data[1] = config_ptr->mudi_play_status.playing_notes[y];
			msg.msg_data[2] = config_ptr->keybed_config.velocity_noteoff_value;
			msg.msg_len = 3;
			mudi_engine_send_message(&msg, 1);

			//Remove from arrays
			for (uint8_t t = 0; t < (config_ptr->mudi_play_status.playing_notes_count - y - 0); t++) {
				config_ptr->mudi_play_status.playing_notes[y + t] = config_ptr->mudi_play_status.playing_notes[y + t + 1];
				config_ptr->mudi_play_status.playing_vel[y + t] = config_ptr->mudi_play_status.playing_vel[y + t + 1];
				config_ptr->mudi_play_status.playing_order[y + t] = config_ptr->mudi_play_status.playing_order[y + t + 1];
				config_ptr->mudi_play_status.playing_notes_status[y + t] = config_ptr->mudi_play_status.playing_notes_status[y + t + 1];
				config_ptr->mudi_play_status.playing_notes_source[y + t] = config_ptr->mudi_play_status.playing_notes_source[y + t + 1];
			}
			y--;
			config_ptr->mudi_play_status.playing_notes_count--;
		}
	}
}

uint8_t mudi_engine_play_contains(uint8_t note, uint8_t velocity, uint8_t source) {
	uint8_t out = 0;

	for (uint8_t i = 0; i < config_ptr->mudi_play_status.playing_notes_count; i++) {
		if (config_ptr->mudi_play_status.playing_notes[i] == note) {
			if (source == MUDI_KEYBED_MODULE_ID) {
				config_ptr->mudi_play_status.playing_notes_source[i] = source;
				config_ptr->mudi_play_status.playing_vel[i] = velocity; //update velocity
				if (config_ptr->mudi_play_status.playing_notes_status[i] != KEY_HOLD_STATE) {
					out = 1;
				}
				config_ptr->mudi_play_status.playing_notes_status[i] = KEY_MK_STATE;
			}
			config_ptr->mudi_play_status.playing_notes_midi_status[i] = MIDI_NOTE_ON;
		}
	}
	return out;
}

uint8_t mudi_engine_get_midi_ch_for_source(uint8_t sourceID) {
	uint8_t channel = 0;
	switch (sourceID) {
	case (MUDI_ENGINE_MODULE_ID): {
		channel = config_ptr->out_midi_channel;
		break;
	}
	}
}

void mudi_engine_play_add_note(uint8_t note, uint8_t velocity, uint8_t source) {
	uint8_t playing_num = config_ptr->mudi_play_status.playing_notes_count;

	config_ptr->mudi_play_status.playing_notes[playing_num] = note;
	config_ptr->mudi_play_status.playing_vel[playing_num] = velocity;

	//config_ptr->mudi_play_status.playing_order[playing_num] = mudi_engine_play_get_max_order();
	config_ptr->mudi_play_status.playing_order[playing_num] = playing_num;

	config_ptr->mudi_play_status.playing_notes_status[playing_num] = KEY_MK_STATE;
	config_ptr->mudi_play_status.playing_notes_source[playing_num] = source;
	config_ptr->mudi_play_status.playing_notes_offset[playing_num] = 0;

	config_ptr->mudi_play_status.playing_notes_midi_status[playing_num] = MIDI_NOTE_ON;
	if ((source == MUDI_ENGINE_MODULE_ID) && mudi_utils_is_sequencer_playing_in_transposition_mode()) {
		//Mark the note as OFF because it is driving the Sequencer transposition
		config_ptr->mudi_play_status.playing_notes_midi_status[playing_num] = MIDI_NOTE_OFF;
	}

	if ((source == MUDI_ENGINE_MODULE_ID) && mudi_utils_is_arpeggiator_playing()) {
		//Mark the note as OFF because it is driving the Arpeggiator
		config_ptr->mudi_play_status.playing_notes_midi_status[playing_num] = MIDI_NOTE_OFF;
	}

	if (config_ptr->mudi_play_status.playing_notes_count < MUDI_KEYBOARD_POLIPHONY) {
		config_ptr->mudi_play_status.playing_notes_count++;
	}
}

uint8_t mudi_engine_play_get_max_order() {
	uint8_t out = 0;
	for (uint8_t ind = 0; ind < config_ptr->mudi_play_status.playing_notes_count; ind++) {
		out++;
	}
	return out;
}

void mudi_engine_play_reorder_arrays() {
	uint8_t i, j;
	uint8_t temp1, temp2, temp3, temp4, temp5, temp6, temp7;

	for (i = 0; i < config_ptr->mudi_play_status.playing_notes_count; i++) {
		for (j = (config_ptr->mudi_play_status.playing_notes_count - 1); j > 0; j--) {
			if ((j > i) && (config_ptr->mudi_play_status.playing_notes[i] > config_ptr->mudi_play_status.playing_notes[j])) {
				temp1 = config_ptr->mudi_play_status.playing_notes[i];
				temp2 = config_ptr->mudi_play_status.playing_vel[i];
				temp3 = config_ptr->mudi_play_status.playing_order[i];
				temp4 = config_ptr->mudi_play_status.playing_notes_status[i];
				temp5 = config_ptr->mudi_play_status.playing_notes_source[i];
				temp6 = config_ptr->mudi_play_status.playing_notes_midi_status[i];
				temp7 = config_ptr->mudi_play_status.playing_notes_offset[i];
				config_ptr->mudi_play_status.playing_notes[i] = config_ptr->mudi_play_status.playing_notes[j];
				config_ptr->mudi_play_status.playing_vel[i] = config_ptr->mudi_play_status.playing_vel[j];
				config_ptr->mudi_play_status.playing_order[i] = config_ptr->mudi_play_status.playing_order[j];
				config_ptr->mudi_play_status.playing_notes_status[i] = config_ptr->mudi_play_status.playing_notes_status[j];
				config_ptr->mudi_play_status.playing_notes_source[i] = config_ptr->mudi_play_status.playing_notes_source[j];
				config_ptr->mudi_play_status.playing_notes_midi_status[i] = config_ptr->mudi_play_status.playing_notes_midi_status[j];
				config_ptr->mudi_play_status.playing_notes_offset[i] = config_ptr->mudi_play_status.playing_notes_offset[j];
				config_ptr->mudi_play_status.playing_notes[j] = temp1;
				config_ptr->mudi_play_status.playing_vel[j] = temp2;
				config_ptr->mudi_play_status.playing_order[j] = temp3;
				config_ptr->mudi_play_status.playing_notes_status[j] = temp4;
				config_ptr->mudi_play_status.playing_notes_source[j] = temp5;
				config_ptr->mudi_play_status.playing_notes_midi_status[j] = temp6;
				config_ptr->mudi_play_status.playing_notes_offset[j] = temp7;
			}
		}
	}
}

void mudi_engine_play_remove_note(uint8_t note, uint8_t source) {
	uint8_t deleteNoteOrder = -1;

	uint8_t playing_count = config_ptr->mudi_play_status.playing_notes_count;

	for (uint8_t y = 0; y < MUDI_KEYBOARD_POLIPHONY; y++) {
		if (config_ptr->mudi_play_status.playing_notes[y] == (note - config_ptr->mudi_play_status.playing_notes_offset[y])) {

			//updates note in order to send correct NOTE_OFF event
			note -= config_ptr->mudi_play_status.playing_notes_offset[y];
			config_ptr->mudi_play_status.playing_notes_midi_status[y] = MIDI_NOTE_OFF;

			if (config_ptr->hold && (config_ptr->mudi_play_status.playing_notes_source[y] == MUDI_ENGINE_MODULE_ID) && (source == MUDI_ENGINE_MODULE_ID)) {
				//if (swing_settings.hold_switch_function != HOLD_SWITCH_FUNCTION_SUSTAIN) {
				// don't remove the note... mark as Held
				config_ptr->mudi_play_status.playing_notes_status[y] = KEY_HOLD_STATE;
				//}
			} else {
				if ((source == MUDI_ENGINE_MODULE_ID) && (!config_ptr->hold)) {
					deleteNoteOrder = config_ptr->mudi_play_status.playing_order[y];
				}
				if (source == config_ptr->mudi_play_status.playing_notes_source[y]) {
					//remove
					if (config_ptr->mudi_play_status.playing_notes_count > 0) {
						for (uint8_t t = 0; t < (config_ptr->mudi_play_status.playing_notes_count - y); t++) {
							config_ptr->mudi_play_status.playing_notes[y + t] = config_ptr->mudi_play_status.playing_notes[y + t + 1];
							config_ptr->mudi_play_status.playing_vel[y + t] = config_ptr->mudi_play_status.playing_vel[y + t + 1];
							config_ptr->mudi_play_status.playing_order[y + t] = config_ptr->mudi_play_status.playing_order[y + t + 1];
							config_ptr->mudi_play_status.playing_notes_status[y + t] = config_ptr->mudi_play_status.playing_notes_status[y + t + 1];
							config_ptr->mudi_play_status.playing_notes_source[y + t] = config_ptr->mudi_play_status.playing_notes_source[y + t + 1];
							config_ptr->mudi_play_status.playing_notes_midi_status[y + t] = config_ptr->mudi_play_status.playing_notes_midi_status[y + t + 1];
							config_ptr->mudi_play_status.playing_notes_offset[y + t] = config_ptr->mudi_play_status.playing_notes_offset[y + t + 1];
						}
						config_ptr->mudi_play_status.playing_notes_count--;
					}
				}
			}
		}
	}

	if (deleteNoteOrder != -1) {
		for (uint8_t y = 0; y < MUDI_KEYBOARD_POLIPHONY; y++) {
			if (config_ptr->mudi_play_status.playing_order[y] > deleteNoteOrder) {
				config_ptr->mudi_play_status.playing_order[y] = config_ptr->mudi_play_status.playing_order[y] - 1;
			}
		}
	}
}

void mudi_engine_play_update_stats() {
	config_ptr->mudi_play_status.highest_pressed_note = 0;
	config_ptr->mudi_play_status.lowest_note = 255;
	config_ptr->mudi_play_status.highest_note = 0;
	config_ptr->mudi_play_status.active_notes_count = 0;
	config_ptr->mudi_play_status.pressed_keys_count = 0;

	int order_counter = -1;

	for (uint8_t y = 0; y < MUDI_KEYBOARD_POLIPHONY; y++) {
		if (config_ptr->mudi_play_status.playing_notes_status[y] == KEY_MK_STATE) {
			config_ptr->mudi_play_status.pressed_keys_count++;
			if (config_ptr->mudi_play_status.playing_notes[y] > config_ptr->mudi_play_status.highest_pressed_note) {
				config_ptr->mudi_play_status.highest_pressed_note = config_ptr->mudi_play_status.playing_notes[y];
			}
		}

		if (config_ptr->mudi_play_status.playing_notes_midi_status[y] == MIDI_NOTE_ON) {
			if (config_ptr->mudi_play_status.playing_notes[y] > config_ptr->mudi_play_status.highest_note) {
				config_ptr->mudi_play_status.highest_note = config_ptr->mudi_play_status.playing_notes[y];
			}
			if (config_ptr->mudi_play_status.playing_notes[y] < config_ptr->mudi_play_status.lowest_note) {
				config_ptr->mudi_play_status.lowest_note = config_ptr->mudi_play_status.playing_notes[y];
			}
			if (config_ptr->mudi_play_status.playing_order[y] > order_counter) {
				config_ptr->mudi_play_status.last_note = config_ptr->mudi_play_status.playing_notes[y];
				order_counter = config_ptr->mudi_play_status.playing_order[y];
			}
			config_ptr->mudi_play_status.active_notes_count++;
		}
	}
}
