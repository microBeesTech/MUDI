/*
 * mudi_engine.c
 *
 *  Created on: 15/apr/2021
 *      Author: MarcoLetteri
 */

#include "mudi.h"

mudi_play_status_t mudi_play_status;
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
				break;
			}
			case (MUDI_MSG_CODE_HALF_BEAT_EVENT): {
				(*cb_ptr)(mm);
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
				(*cb_ptr)(mm);
				uint8_t level = mm->msg_data[0];
				if (config_ptr->transport_config.sync_out_enabled) {
					if (level) {
						palClearLine(config_ptr->transport_config.sync_out_clock_line);
					} else {
						palSetLine(config_ptr->transport_config.sync_out_clock_line);
					}
				}
				break;
			}
			case (MUDI_MSG_CODE_SYNC_CLOCK_IN_EVENT):
			case (MUDI_MSG_CODE_SYNC_GATE_IN_EVENT): {
				break;
			}
			case (MUDI_MSG_CODE_CUSTOM_EVENT): {
				if (config_ptr->debug.active) {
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
			case (MUDI_MSG_CODE_KEYBED_EVENT): {
#if defined(MUDI_USE_KEYBED) && MUDI_USE_KEYBED == TRUE
				//Note Transposition
				mm->msg_data[1] = mm->msg_data[1] + config_ptr->keybed_config.note_transposition;

				if (mm->msg_data[0] == MIDI_NOTE_ON) {
					//Clean Held notes if no other key is already pressed
					if (mudi_play_status.pressed_keys_count == 0) {
						mudi_engine_play_clean_on_hold_notes();
					}

					uint8_t contVal = mudi_engine_play_contains(mm->msg_data[1], mm->msg_data[2], MUDI_KEYBED_MODULE_ID);

					switch (contVal) {
					case (NOT_PRESENT):
						//swing_play_add_note(mm->msg_data[1], mm->msg_data[2], MUDI_KEYBED_MODULE_ID);
						//swing_play_reorder_arrays();
						break;
					case (PRESENT):
						break;
					case (ON_HOLD):
						//Mark to not send a NOTE ON message
						//sm->sysex_data[0] = 0xFF;
						break;
					}
				} else {

				}

				(*cb_ptr)(mm);
#endif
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
	mudi_leds_init(config->leds_config.leds_line_CS, config->leds_config.leds_line_SDO, config->leds_config.leds_line_SCLK, config->leds_config.leds_line_OE, config->leds_config.leds_polarity);
#endif
#endif

#if defined(MUDI_USE_MIDI_SERIAL) && MUDI_USE_MIDI_SERIAL == TRUE
	mudi_midi_serial_init();
#endif

#if defined(MUDI_USE_KEYBED) && MUDI_USE_KEYBED == TRUE
	mudi_keybed_init();
#endif

#if defined(MUDI_USE_LCD) && MUDI_USE_LCD == TRUE
	mudi_lcd_hd44780_lcdInit();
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

#if defined(MUDI_USE_LCD) && MUDI_USE_LCD == TRUE
	mudi_lcd_hd44780_lcdStart(&LCDD1, config_ptr->lcd_config.lcdConfig);
#endif

#if defined(MUDI_USE_CV) && MUDI_USE_CV == TRUE
	mudi_cv_start();
#endif
}

void mudi_engine_play_clean_on_hold_notes() {
	for (int8_t y = 0; y < mudi_play_status.playing_notes_count; y++) {
		if (mudi_play_status.playing_notes_status[y] == KEY_HOLD_STATE) {

			//sends NOTE_OFF...
			mudi_message_t msg;
			msg.sender = MUDI_ENGINE_MODULE_ID;
			msg.messageCode = MUDI_MSG_CODE_MIDI_OUT_MSG_EVENT;
			//msg.msg_data[0] = MIDI_NOTE_OFF | mudi_engine_get_midi_ch_for_source();
			msg.msg_data[1] = mudi_play_status.playing_notes[y];
			msg.msg_data[2] = config_ptr->keybed_config.velocity_noteoff_value;
			msg.msg_len = 3;
			mudi_engine_send_message(&msg, 1);
			/*uint8_t s_data[4];
			 s_data[0] = SWING_MSG_CODE_MIDI_MSG_READY_EVENT;
			 s_data[1] = MIDI_NOTE_OFF | realSusMidiChannel;
			 //remote transpose value because it will be applied when NOTE OFF is precessed
			 s_data[2] = sw_keys.playing_notes[y];
			 s_data[3] = VELOCITY_ON_NOTE_OFF_VALUE;
			 swing_mm_send_message(&s_data[0], 4, 1);*/

			//Remove from arrays
			for (uint8_t t = 0; t < (mudi_play_status.playing_notes_count - y - 0); t++) {
				mudi_play_status.playing_notes[y + t] = mudi_play_status.playing_notes[y + t + 1];
				mudi_play_status.playing_vel[y + t] = mudi_play_status.playing_vel[y + t + 1];
				mudi_play_status.playing_order[y + t] = mudi_play_status.playing_order[y + t + 1];
				mudi_play_status.playing_notes_status[y + t] = mudi_play_status.playing_notes_status[y + t + 1];
				mudi_play_status.playing_notes_source[y + t] = mudi_play_status.playing_notes_source[y + t + 1];
			}
			y--;
			mudi_play_status.playing_notes_count--;
		}
	}
}

uint8_t mudi_engine_play_contains(uint8_t note, uint8_t velocity, uint8_t source) {
	uint8_t out = NOT_PRESENT;

	for (uint8_t i = 0; i < mudi_play_status.playing_notes_count; i++) {
		if (mudi_play_status.playing_notes[i] == note) {
			if (source == MUDI_KEYBED_MODULE_ID) {
				mudi_play_status.playing_notes_source[i] = source;
				mudi_play_status.playing_vel[i] = velocity; //update velocity
				if (mudi_play_status.playing_notes_status[i] == KEY_HOLD_STATE) {
					out = ON_HOLD;
				} else {
					out = PRESENT;
				}
				mudi_play_status.playing_notes_status[i] = KEY_MK_STATE;
			}
			mudi_play_status.playing_notes_midi_status[i] = MIDI_NOTE_ON;
		}
	}
	return out;
}
