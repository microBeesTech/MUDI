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

void (*cb_ptr)(mudi_message_t*);
void (*sysex_cb_ptr)(uint8_t*, size_t);

void _mudi_engine_play_add_note(uint8_t note, uint8_t velocity, uint8_t source);
void _mudi_engine_play_reorder_arrays(void);
void _mudi_engine_play_remove_note(mudi_message_t*);
void _mudi_engine_play_update_stats(mudi_message_t *mm);

uint8_t ignore_keybed_event = 0;

#if HAL_USE_WDG == TRUE
/*
 * Watchdog deadline set to more than one second (LSI=40000 / (64 * 1000)).
 */
static const WDGConfig wdgcfg = {.pr = STM32_IWDG_PR_64, .rlr = STM32_IWDG_RL(1000),
#if STM32_IWDG_IS_WINDOWED
																	.winr = STM32_IWDG_WIN_DISABLED,
#endif
		};

static THD_WORKING_AREA(wdg_thread_wa, 128);
static THD_FUNCTION(wdg_thread, arg) {
	(void)arg;
	chRegSetThreadName("wdg_resetter");

	while (1) {
		wdgReset(&WDGD1);
		chThdSleepMilliseconds(50);
	}
}
#endif

static THD_WORKING_AREA(waProcessMessageThread, 2048);
static THD_FUNCTION( ProcessMessageThread, arg) {
	(void)arg;

	mudi_message_t *mm;

	while (true) {
		//msg_t msg = chMBFetchTimeout(&filled_buffers, (msg_t*)&mm, chTimeMS2I(10));
		msg_t msg = chMBFetchTimeout(&filled_buffers, (msg_t*)&mm, TIME_INFINITE);

		if (msg == MSG_OK) {
			switch (mm->messageCode) {
			case (MUDI_MSG_CODE_START_BEAT_EVENT): {
				(*cb_ptr)(mm);
				break;
			}
			case (MUDI_MSG_CODE_HALF_BEAT_EVENT): {
				(*cb_ptr)(mm);
				break;
			}
			case (MUDI_MSG_CODE_ROTARY_ENCODER_EVENT): {
				(*cb_ptr)(mm);
				break;
			}
			case (MUDI_MSG_CODE_TAP_RESETTED_EVENT): {
				(*cb_ptr)(mm);
				break;
			}
			case (MUDI_MSG_CODE_BPM_CHANGED_EVENT): {
				(*cb_ptr)(mm);
				break;
			}
			case (MUDI_MSG_CODE_TRANSPORT_TICK_EVENT): {
				(*cb_ptr)(mm);
				break;
			}
			case (MUDI_MSG_CODE_TRANSPORT_STOP_EVENT): {
#if defined(MUDI_USE_ARPEGGIATOR) && MUDI_USE_ARPEGGIATOR == TRUE
				mudi_arp_reset();
#endif
				(*cb_ptr)(mm);
				break;
			}
			case (MUDI_MSG_CODE_BUTTON_EVENT): {
				(*cb_ptr)(mm);
				break;
			}
			case (MUDI_MSG_CODE_TRIG_IN_CLOCK_EVENT): {
#if defined(MUDI_USE_TRANSPORT) && MUDI_USE_TRANSPORT == TRUE
				mudi_transport_parse_timing_message(mm->sender);
#endif
				(*cb_ptr)(mm);
				break;
			}
			case (MUDI_MSG_CODE_MIDI_OUT_MSG_EVENT): {

#if defined(MUDI_USE_MIDI_SERIAL) && MUDI_USE_MIDI_SERIAL == TRUE
				mudi_midi_serial_send(mm);
#endif

#if defined(MUDI_USE_MIDI_USB) && MUDI_USE_MIDI_USB == TRUE
				mudi_midi_usb_send(mm);
#endif

#if defined(MUDI_USE_CV) && MUDI_USE_CV == TRUE
				//If message is Aftertouch check if we have to drive MOD voltage out
				// Status nibble only: the product may send on any MIDI channel, not just channel 1
				if (((mm->msg_data[0] & 0xF0) == MUDI_MIDI_CHANNEL_PRESSURE)) {
					if (config_ptr->cv_config.mod_cv_source == MOD_CV_SOURCE_AFTERTOUCH) {
						mudi_cv_set_mod_value(mm->msg_data[1]);
					}
				}
				if (((mm->msg_data[0] & 0xF0) == MUDI_MIDI_PITCH_BEND)) {
					mudi_cv_apply_pb_variation((mm->msg_data[2] << 7) | mm->msg_data[1]);
				}
				mudi_engine_drive_cv(mm);
#endif

#if defined(MUDI_USE_CHORD) && MUDI_USE_CHORD == TRUE
				if((mm->sender == MUDI_KEYBED_MODULE_ID) ||
						(mm->sender == MUDI_ARPEGGIATOR_MODULE_ID)) {
					//Chord applied only to KEYBED and ARPEGGIATOR notes
					if(mudi_chord_is_enabled()) {
						//9 - If CHORD mode enabled play chord notes...
						if(mm->msg_data[0] == MUDI_MIDI_NOTE_ON) {
							mudi_chord_play(mm->msg_data[1], mm->msg_data[2]);
						} else {
							mudi_chord_stop(mm->msg_data[1]);
						}
					}
				}
#endif

				(*cb_ptr)(mm);
				break;
			}
			case (MUDI_MSG_CODE_MIDI_OUT_CLOCK_EVENT): {
#if defined(MUDI_USE_TRANSPORT) && MUDI_USE_TRANSPORT == TRUE
				if (config_ptr->transport_config.sync_source == MT_SYNC_SOURCE_INT) {
#if defined(MUDI_USE_MIDI_SERIAL) && MUDI_USE_MIDI_SERIAL == TRUE
					mudi_midi_serial_send(mm);
#endif
#if defined(MUDI_USE_MIDI_USB) && MUDI_USE_MIDI_USB == TRUE
					mudi_midi_usb_send(mm);
#endif
				}
#endif
				//(*cb_ptr)(mm);
				break;
			}
			case (MUDI_MSG_CODE_MIDI_IN_CLOCK_EVENT): {
				switch (mm->sender) {
				case (MUDI_MIDI_USB_MODULE_ID): {
					/**
					 * MIDI timing messages coming from USB must be routed to MIDI serial OUT
					 * to enable daisy chaining of instruments on 5 DIN port
					 * when MIDI thru is enabled and machine is NOT Master
					 */
#if defined(MUDI_USE_MIDI_SERIAL) && MUDI_USE_MIDI_SERIAL == TRUE
#if defined(MUDI_USE_TRANSPORT) && MUDI_USE_TRANSPORT == TRUE
					if ((config_ptr->midi_thru_enabled) && (config_ptr->transport_config.sync_source != MT_SYNC_SOURCE_INT)) {
						mudi_midi_serial_send(mm);
					}
#endif
#endif
					(*cb_ptr)(mm);

					break;
				}
				case (MUDI_MIDI_SERIAL_MODULE_ID): {
#if defined(MUDI_USE_MIDI_SERIAL) && MUDI_USE_MIDI_SERIAL == TRUE
#if defined(MUDI_USE_TRANSPORT) && MUDI_USE_TRANSPORT == TRUE
					if ((config_ptr->midi_thru_enabled) && (config_ptr->transport_config.sync_source != MT_SYNC_SOURCE_INT)) {
						mudi_midi_serial_send(mm);
					}
#endif
#endif
					break;
				}
				}

#if defined(MUDI_USE_TRANSPORT) && MUDI_USE_TRANSPORT == TRUE
				if ((config_ptr->transport_config.sync_source == MT_SYNC_SOURCE_USB) || (config_ptr->transport_config.sync_source == MT_SYNC_SOURCE_MIDI)) {
					if (config_ptr->transport_config.use_midi_start) {
						(*cb_ptr)(mm);
					}
				}
#endif
				break;
			}
			case (MUDI_MSG_CODE_MIDI_IN_CH_VOICE_MODE_MSG_EVENT): {
#if defined(MUDI_USE_MIDI_SERIAL) && MUDI_USE_MIDI_SERIAL == TRUE
				if (config_ptr->midi_thru_enabled) {
					mudi_midi_serial_send(mm);
				}
#endif
				(*cb_ptr)(mm);
				break;
			}
			case (MUDI_MSG_CODE_MIDI_IN_NOTE_MSG_EVENT): {
#if defined(MUDI_USE_MIDI_SERIAL) && MUDI_USE_MIDI_SERIAL == TRUE
				if (config_ptr->midi_thru_enabled) {
					mudi_midi_serial_send(mm);
				}
#endif
				(*cb_ptr)(mm);
				break;
			}
			case (MUDI_MSG_CODE_MIDI_IN_CONTROL_CHANGE_MSG_EVENT): {
#if defined(MUDI_USE_MIDI_SERIAL) && MUDI_USE_MIDI_SERIAL == TRUE
				if (config_ptr->midi_thru_enabled) {
					mudi_midi_serial_send(mm);
				}
#endif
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
			case (MUDI_MSG_CODE_SYNC_CLOCK_IN_EVENT): {
				(*cb_ptr)(mm);
				break;
			}
			case (MUDI_MSG_CODE_SYNC_GATE_IN_EVENT): {
				(*cb_ptr)(mm);
				break;
			}
			case (MUDI_MSG_CODE_KEYBED_EVENT): {
#if defined(MUDI_USE_KEYBED) && MUDI_USE_KEYBED == TRUE

				(*cb_ptr)(mm);

				uint8_t play_this_note = 0;

				if (((mm->msg_data[0] == MUDI_MIDI_NOTE_ON) || (mm->msg_data[0] == MUDI_MIDI_NOTE_OFF)) && !ignore_keybed_event) {
					//Notes from Keybed start from 0 (that is the first key index)...
					//1 - Apply board specific offset
					mm->msg_data[1] = mm->msg_data[1] + config_ptr->keybed_config.keynum_offset;

					//2 - Apply Note Transposition
					int16_t transposedNoteValue = mm->msg_data[1] + (config_ptr->note_octave_transpose * 12) + config_ptr->note_transpose;

					if (transposedNoteValue > 127) {
						mm->msg_data[1] = 127;
					}
					else if (transposedNoteValue < 0) {
						mm->msg_data[1] = 0;
					}
					else {
						mm->msg_data[1] = transposedNoteValue;
					}

					//3 - Velocity calculation based on velocity curve setting
					mm->msg_data[2] = mudi_utils_US2VelocityByte(chTimeI2US(mm->time));

					//4 - Clean ON HOLD notes if no other key is already pressed
					if (config_ptr->mudi_play_status.stats.playing_notes_count == 0) {
						mudi_engine_play_clean_on_hold_notes();
					}

					//5 - set configured MIDI OUT Channel
					mm->msg_data[0] += config_ptr->out_midi_channel;

					switch (config_ptr->machine_status) {
					case (ME_MODE_KEYBOARD): {
						play_this_note = 1;

						//5 - Process keybed event scanning for statistics, hold notes etc...
						mudi_engine_play_process_keybed_event(mm);
						break;
					}
					case (ME_MODE_ARPEGGIATOR): {
						play_this_note = 0;

						//5 - Process keybed event scanning for statistics, hold notes etc...
						mudi_engine_play_process_keybed_event(mm);

						break;
					}
					case (ME_MODE_SEQUENCER): {
						switch (config_ptr->keybed_config.keybed_function) {
						case (ME_KEYBED_FUNCTION_RECORD): {
							play_this_note = 0;

							if (mm->msg_data[0] == MUDI_MIDI_NOTE_ON) {
								//TODO Add note to sequencer...
							}
							else {
								//TODO
							}
							break;
						}
						case (ME_KEYBED_FUNCTION_TRANSPOSE): {
							play_this_note = 0;

							//5 - Transpose sequence notes... TODO
							//mudi_sequence_transpose();

							break;
						}
						case (ME_KEYBED_FUNCTION_PLAY_NOTES): {
							play_this_note = 1;

							//5 - Process keybed event scanning for statistics, hold notes etc...
							mudi_engine_play_process_keybed_event(mm);
							break;
						}
						}
						break;
					}
					}

					if (play_this_note) {
						mm->sender = MUDI_KEYBED_MODULE_ID;
						mm->messageCode = MUDI_MSG_CODE_MIDI_OUT_MSG_EVENT;
						mudi_engine_send_message(mm, 0);
					}
				}
#endif
				break;
			}
			case (MUDI_MSG_CODE_NOTE_GENERATOR_EVENT): {
				//Notes generated by modules like sequencer, arpeggiator etc...
				(*cb_ptr)(mm);
				break;
			}
			case (MUDI_MSG_CODE_FOOTSWITCH_EVENT): {
				(*cb_ptr)(mm);
				break;
			}
			case (MUDI_MSG_CODE_CUSTOM_EVENT): {
				(*cb_ptr)(mm);
				break;
			}
			default: {
				break;
			}
			}
			(void)chMBPostTimeout(&free_buffers, (msg_t)mm, TIME_INFINITE);
		}
	}
}

void mudi_engine_ignore_keybed(uint8_t shouldIgnore) {
	ignore_keybed_event = shouldIgnore;
}

void mudi_engine_change_status(uint8_t newStatus) {
	config_ptr->machine_status = newStatus;
}

void mudi_engine_parse_sysex(uint8_t *msg, size_t size) {
	(*sysex_cb_ptr)(msg, size);
}

void mudi_engine_init(void (*ptr)(mudi_message_t*), mudi_config_t *config, void (*sysex_ptr)(uint8_t*, size_t)) {
	cb_ptr = ptr;
	sysex_cb_ptr = sysex_ptr;
	config_ptr = config;
	ignore_keybed_event = 0;

	chMBObjectInit(&filled_buffers, filled_buffers_queue, MUDI_MAILBOX_NUM_BUFFERS);
	chMBObjectInit(&free_buffers, free_buffers_queue, MUDI_MAILBOX_NUM_BUFFERS);

	for (uint8_t i = 0; i < MUDI_MAILBOX_NUM_BUFFERS; i++) {
		(void)chMBPostTimeout(&free_buffers, (msg_t)&buffers[i], TIME_IMMEDIATE);
	}

	chThdCreateStatic(waProcessMessageThread, sizeof(waProcessMessageThread), NORMALPRIO + 4, ProcessMessageThread, NULL);

	config_ptr->debug.mailboxes_free_cnt = chMBGetFreeCountI(&filled_buffers);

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
#if defined(MUDI_USE_STORAGE) && MUDI_STORAGE_USE_24C256 == TRUE
	mudi_eeprom_init();
#endif
#if defined(MUDI_USE_FOOTSWITCH) && MUDI_USE_FOOTSWITCH == TRUE
	mudi_footswitch_init();
#endif
#if defined(MUDI_USE_INTERRUPT_BUTTONS) && MUDI_USE_INTERRUPT_BUTTONS == TRUE
	mudi_interrupt_buttons_init();
#endif
#if defined(MUDI_USE_ROTARY_ENCODERS) && MUDI_USE_ROTARY_ENCODERS == TRUE
	mudi_rotary_encoders_init();
#endif
#if defined(MUDI_USE_DMX) && MUDI_USE_DMX == TRUE
	mudi_dmx_init();
#endif
#if defined(MUDI_USE_LCD) && MUDI_USE_LCD == TRUE
	#if defined(MUDI_USE_LCD_ILI9341) && MUDI_USE_LCD_ILI9341 == TRUE
	ili9341_init();
	#endif
#endif
}

void mudi_engine_send_message(mudi_message_t *mm, uint8_t interruptContext) {
	mudi_message_t *mmm;
	msg_t fr;

	if (interruptContext) {
		fr = chMBFetchI(&free_buffers, (msg_t*)&mmm);
	}
	else {
		fr = chMBFetchTimeout(&free_buffers, (msg_t*)&mmm, TIME_IMMEDIATE);
	}

	if (fr == MSG_OK) {
		memcpy(mmm, mm, sizeof(mudi_message_t));

		if (interruptContext) {
			(void)chMBPostI(&filled_buffers, (msg_t)mmm);
		}
		else {
			(void)chMBPostTimeout(&filled_buffers, (msg_t)mmm, TIME_IMMEDIATE);
		}
	}
	else if (fr == MSG_RESET) {
		//Reset
		config_ptr->debug.mailboxes_reset_cnt++;
	}
	else {
		//Mailbox full
		//chMBReset(&free_buffers);
		//chMBResumeX(&free_buffers);

		config_ptr->debug.mailboxes_full_cnt++;
	}

	config_ptr->debug.mailboxes_free_cnt = chMBGetFreeCountI(&filled_buffers);
}

void mudi_engine_start(uint8_t startUSB) {
#if defined(MUDI_USE_MIDI_USB) && MUDI_USE_MIDI_USB == TRUE
	if(startUSB == 1) {
		mudi_midi_usb_start();
	}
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
#if defined(MUDI_USE_STORAGE) && MUDI_STORAGE_USE_24C256 == TRUE
	mudi_eeprom_start();
#endif
#if defined(MUDI_USE_FOOTSWITCH) && MUDI_USE_FOOTSWITCH == TRUE
	mudi_footswitch_start();
#endif
#if defined(MUDI_USE_ROTARY_ENCODERS) && MUDI_USE_ROTARY_ENCODERS == TRUE
	mudi_rotary_encoders_start();
#endif
#if defined(MUDI_USE_DMX) && MUDI_USE_DMX == TRUE
	mudi_dmx_start();
	mudi_dmx_rx_start();
#endif

#if HAL_USE_WDG == TRUE
	wdgStart(&WDGD1, &wdgcfg);
	chThdCreateStatic(wdg_thread_wa, sizeof(wdg_thread_wa), NORMALPRIO, wdg_thread, NULL);
#endif

#if defined(MUDI_USE_LCD) && MUDI_USE_LCD == TRUE
	#if defined(MUDI_USE_LCD_ILI9341) && MUDI_USE_LCD_ILI9341 == TRUE
	ili9341_start();
	#endif
#endif
}

void mudi_engine_play_clean_on_hold_notes() {
#if defined(MUDI_USE_KEYBED) && MUDI_USE_KEYBED == TRUE
	for (int8_t y = 0; y < config_ptr->mudi_play_status.stats.playing_notes_count; y++) {
		if (config_ptr->mudi_play_status.playing_notes_status[y] == KEY_ON_HOLD_STATE) {

			//sends NOTE_OFF...
			mudi_message_t msg;
			msg.sender = MUDI_ENGINE_MODULE_ID;
			msg.messageCode = MUDI_MSG_CODE_MIDI_OUT_MSG_EVENT;
			msg.msg_data[0] = MUDI_MIDI_NOTE_OFF | mudi_engine_get_midi_ch_for_source(MUDI_ENGINE_MODULE_ID);
			msg.msg_data[1] = config_ptr->mudi_play_status.playing_notes[y];
			msg.msg_data[2] = config_ptr->keybed_config.velocity_noteoff_value;
			msg.msg_len = 3;
			mudi_engine_send_message(&msg, 1);

			//Remove from arrays
			for (uint8_t t = 0; t < (config_ptr->mudi_play_status.stats.playing_notes_count - y - 0); t++) {
				config_ptr->mudi_play_status.playing_notes[y + t] = config_ptr->mudi_play_status.playing_notes[y + t + 1];
				config_ptr->mudi_play_status.playing_vel[y + t] = config_ptr->mudi_play_status.playing_vel[y + t + 1];
				config_ptr->mudi_play_status.playing_order[y + t] = config_ptr->mudi_play_status.playing_order[y + t + 1];
				config_ptr->mudi_play_status.playing_notes_status[y + t] = config_ptr->mudi_play_status.playing_notes_status[y + t + 1];
			}
			y--;
			config_ptr->mudi_play_status.stats.playing_notes_count--;
		}
	}
#endif
}

uint8_t _mudi_engine_play_contains(uint8_t note, uint8_t velocity, uint8_t source) {
	uint8_t found = 0;

#if defined(MUDI_USE_KEYBED) && MUDI_USE_KEYBED == TRUE
	for (uint8_t i = 0; i < config_ptr->mudi_play_status.stats.playing_notes_count; i++) {
		if (config_ptr->mudi_play_status.playing_notes[i] == note) {
			found = 1;
			config_ptr->mudi_play_status.playing_vel[i] = velocity; //update velocity

			if (config_ptr->mudi_play_status.playing_notes_status[i] == KEY_ON_HOLD_STATE) {
				//If the note was in ON HOLD state... now become PRESSED state
				config_ptr->mudi_play_status.playing_notes_status[i] = KEY_MK_STATE;
			}

		}
	}
#else
	(void)note;
	(void)velocity;
	(void)source;
#endif
	return found;
}

uint8_t mudi_engine_get_midi_ch_for_source(uint8_t sourceID) {
	uint8_t channel = 0;
	switch (sourceID) {
	case (MUDI_ENGINE_MODULE_ID): {
		channel = config_ptr->out_midi_channel;
		break;
	}
	}
	return channel;
}

void _mudi_engine_play_add_note(uint8_t note, uint8_t velocity, uint8_t source) {
#if defined(MUDI_USE_KEYBED) && MUDI_USE_KEYBED == TRUE
	uint8_t playing_num = config_ptr->mudi_play_status.stats.playing_notes_count;

	/* Polyphony exceeded -> Last-In-Last-Out (FIFO) note stealing.
	 * The playing_* arrays are fixed size (MUDI_KEYBOARD_POLIPHONY). Holding
	 * more keys than the polyphony used to write past the arrays and reboot the
	 * board. Drop the OLDEST note (index 0), shift the buffer down, and append
	 * the new note, so the most recent MUDI_KEYBOARD_POLIPHONY notes are kept.
	 * MIDI OUT is emitted independently of this buffer, so no note is stuck. */
	if (playing_num >= MUDI_KEYBOARD_POLIPHONY) {
		for (uint8_t k = 0; k < (MUDI_KEYBOARD_POLIPHONY - 1); k++) {
			config_ptr->mudi_play_status.playing_notes[k]        = config_ptr->mudi_play_status.playing_notes[k + 1];
			config_ptr->mudi_play_status.playing_vel[k]          = config_ptr->mudi_play_status.playing_vel[k + 1];
			config_ptr->mudi_play_status.playing_order[k]        = config_ptr->mudi_play_status.playing_order[k + 1];
			config_ptr->mudi_play_status.playing_notes_status[k] = config_ptr->mudi_play_status.playing_notes_status[k + 1];
			config_ptr->mudi_play_status.playing_notes_offset[k] = config_ptr->mudi_play_status.playing_notes_offset[k + 1];
		}
		playing_num = MUDI_KEYBOARD_POLIPHONY - 1;
		config_ptr->mudi_play_status.stats.playing_notes_count = playing_num;
	}

	config_ptr->mudi_play_status.playing_notes[playing_num] = note;
	config_ptr->mudi_play_status.playing_vel[playing_num] = velocity;
	config_ptr->mudi_play_status.playing_order[playing_num] = playing_num;
	config_ptr->mudi_play_status.playing_notes_status[playing_num] = KEY_MK_STATE;
	config_ptr->mudi_play_status.playing_notes_offset[playing_num] = config_ptr->note_transpose;

	config_ptr->mudi_play_status.stats.playing_notes_count++;
#else
	(void)note;
	(void)velocity;
	(void)source;
#endif
}

void _mudi_engine_play_reorder_arrays() {
	uint8_t i, j;
	uint8_t temp1, temp2, temp3, temp4, temp5;

	for (i = 0; i < config_ptr->mudi_play_status.stats.playing_notes_count; i++) {
		for (j = (config_ptr->mudi_play_status.stats.playing_notes_count - 1); j > 0; j--) {
			if ((j > i) && (config_ptr->mudi_play_status.playing_notes[i] > config_ptr->mudi_play_status.playing_notes[j])) {
				temp1 = config_ptr->mudi_play_status.playing_notes[i];
				temp2 = config_ptr->mudi_play_status.playing_vel[i];
				temp3 = config_ptr->mudi_play_status.playing_order[i];
				temp4 = config_ptr->mudi_play_status.playing_notes_status[i];
				temp5 = config_ptr->mudi_play_status.playing_notes_offset[i];
				config_ptr->mudi_play_status.playing_notes[i] = config_ptr->mudi_play_status.playing_notes[j];
				config_ptr->mudi_play_status.playing_vel[i] = config_ptr->mudi_play_status.playing_vel[j];
				config_ptr->mudi_play_status.playing_order[i] = config_ptr->mudi_play_status.playing_order[j];
				config_ptr->mudi_play_status.playing_notes_status[i] = config_ptr->mudi_play_status.playing_notes_status[j];
				config_ptr->mudi_play_status.playing_notes_offset[i] = config_ptr->mudi_play_status.playing_notes_offset[j];
				config_ptr->mudi_play_status.playing_notes[j] = temp1;
				config_ptr->mudi_play_status.playing_vel[j] = temp2;
				config_ptr->mudi_play_status.playing_order[j] = temp3;
				config_ptr->mudi_play_status.playing_notes_status[j] = temp4;
				config_ptr->mudi_play_status.playing_notes_offset[j] = temp5;
			}
		}
	}
}

void _mudi_engine_play_remove_note(mudi_message_t* mm) {
#if defined(MUDI_USE_KEYBED) && MUDI_USE_KEYBED == TRUE
	uint8_t deleteNoteOrder = -1;

	for (uint8_t y = 0; y < MUDI_KEYBOARD_POLIPHONY; y++) {
		int8_t transposeDelta = config_ptr->note_octave_transpose - config_ptr->mudi_play_status.playing_notes_offset[y];

		if (config_ptr->mudi_play_status.playing_notes[y] == (mm->msg_data[1] - (transposeDelta * 12))) {

			mm->msg_data[1] = mm->msg_data[1] - (transposeDelta * 12);

			if (config_ptr->keybed_config.hold) {
				//Don't remove the note... Mark as ON_HOLD
				config_ptr->mudi_play_status.playing_notes_status[y] = KEY_ON_HOLD_STATE;
			}
			else {
				//Saves the Note Order
				deleteNoteOrder = config_ptr->mudi_play_status.playing_order[y];
				//Remove
				if (config_ptr->mudi_play_status.stats.playing_notes_count > 0) {
					for (uint8_t t = 0; t < (config_ptr->mudi_play_status.stats.playing_notes_count - y); t++) {
						config_ptr->mudi_play_status.playing_notes[y + t] = config_ptr->mudi_play_status.playing_notes[y + t + 1];
						config_ptr->mudi_play_status.playing_vel[y + t] = config_ptr->mudi_play_status.playing_vel[y + t + 1];
						config_ptr->mudi_play_status.playing_order[y + t] = config_ptr->mudi_play_status.playing_order[y + t + 1];
						config_ptr->mudi_play_status.playing_notes_status[y + t] = config_ptr->mudi_play_status.playing_notes_status[y + t + 1];
						config_ptr->mudi_play_status.playing_notes_offset[y + t] = config_ptr->mudi_play_status.playing_notes_offset[y + t + 1];
					}
					config_ptr->mudi_play_status.stats.playing_notes_count--;
				}
			}
		}
	}

	//Recalculate Note order array
	if (deleteNoteOrder != -1) {
		for (uint8_t y = 0; y < MUDI_KEYBOARD_POLIPHONY; y++) {
			if (config_ptr->mudi_play_status.playing_order[y] > deleteNoteOrder) {
				config_ptr->mudi_play_status.playing_order[y] = config_ptr->mudi_play_status.playing_order[y] - 1;
			}
		}
	}
#else
	(void)mm;
#endif
}

void _mudi_engine_play_update_stats(mudi_message_t *mm) {
	config_ptr->mudi_play_status.stats.last_note = mm->msg_data[1];

	config_ptr->mudi_play_status.stats.lowest_note = 255;
	config_ptr->mudi_play_status.stats.highest_note = 0;

	for (uint8_t y = 0; y < MUDI_KEYBOARD_POLIPHONY; y++) {
		if (config_ptr->mudi_play_status.playing_notes[y] > config_ptr->mudi_play_status.stats.highest_note) {
			config_ptr->mudi_play_status.stats.highest_note = config_ptr->mudi_play_status.playing_notes[y];
		}
		if (config_ptr->mudi_play_status.playing_notes[y] < config_ptr->mudi_play_status.stats.lowest_note) {
			config_ptr->mudi_play_status.stats.lowest_note = config_ptr->mudi_play_status.playing_notes[y];
		}
	}

	if (config_ptr->debug.active) {
		mudi_message_t msg;
		msg.sender = MUDI_ENGINE_MODULE_ID;
		msg.messageCode = MUDI_MSG_CODE_CUSTOM_EVENT;
		msg.msg_data[0] = MUDI_DGB_MSG_CODE_STATS;
		msg.msg_len = 1;
		for (uint8_t i = 0; i < sizeof(mudi_play_stats_t); i++) {
			msg.msg_data[1 + i] = *((uint8_t*)&config_ptr->mudi_play_status.stats + i);
			msg.msg_len++;
		}
		mudi_engine_send_message(&msg, 1);
	}
}

void mudi_engine_play_process_keybed_event(mudi_message_t *mm) {
#if defined(MUDI_USE_KEYBED) && MUDI_USE_KEYBED == TRUE

	if (mudi_utils_is_note_on(mm->msg_data[0], mm->msg_data[2])) {
		if (!_mudi_engine_play_contains(mm->msg_data[1], mm->msg_data[2], mm->sender)) {
			_mudi_engine_play_add_note(mm->msg_data[1], mm->msg_data[2], mm->sender);
			_mudi_engine_play_reorder_arrays();
		}
	}
	else if (mudi_utils_is_note_off(mm->msg_data[0], mm->msg_data[2])) {
		mm->msg_data[2] = config_ptr->keybed_config.velocity_noteoff_value;

		_mudi_engine_play_remove_note(mm);
	}

	_mudi_engine_play_update_stats(mm);
#else
	(void)mm;
#endif
}

void mudi_engine_drive_cv(mudi_message_t *mm) {
#if defined(MUDI_USE_CV) && MUDI_USE_CV == TRUE
	if (mudi_utils_is_note_on(mm->msg_data[0], mm->msg_data[2])) {
		switch (config_ptr->cv_config.pitch_note_priority) {
		case (NOTE_PRIORITY_HIGH): {
			mudi_cv_set_pitch_value(config_ptr->mudi_play_status.stats.highest_note);
			break;
		}
		case (NOTE_PRIORITY_LOW): {
			mudi_cv_set_pitch_value(config_ptr->mudi_play_status.stats.lowest_note);
			break;
		}
		case (NOTE_PRIORITY_LAST): {
			mudi_cv_set_pitch_value(config_ptr->mudi_play_status.stats.last_note);
			break;
		}
		}

		//MODULATION
		if (config_ptr->cv_config.mod_cv_source == MOD_CV_SOURCE_VELOCITY) {
			mudi_cv_set_mod_value(mm->msg_data[2]);
		}
	}

	mudi_cv_drive_gate();
#else
	(void)mm;
#endif
}
