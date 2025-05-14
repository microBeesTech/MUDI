/*
 * sync_engine.c
 *
 *  Created on: 09/apr/2021
 *      Author: MarcoLetteri
 */
#include "mudi.h"

extern mudi_config_t *config_ptr;
mudi_message_t msg;

uint64_t last_gpt_msg = 0xFFFFFFFFFFFFFFFF;
uint8_t ignoreMetronomeTick = 0;
uint8_t paused = 0;
uint8_t trig_message_high = 0;
uint8_t send_trig_message = 0;

uint8_t tap_pressed_counter = 0;
time_msecs_t first_tap_time, tap_time_gap;

systime_t sync_out_trig_time;

void _mudi_transport_recalc_gate_ticks(void);
void _mudi_transport_recalc_swing_ticks(void);

#if defined(HAL_USE_GPT) && HAL_USE_GPT == TRUE
static void transport_engine_timer_cb(GPTDriver *gptp) {
	(void) gptp;

	chSysLockFromISR();
	/**
	 * If STOP was requested, we do it only when tick index is 0 to ensure
	 * all the modules playing (e.g. arpeggiator, sequencer) complete the beat stuffs (e.g. send NOTE OFF)
	 */
	if (config_ptr->transport_play.stopRequest) {
		if ((config_ptr->transport_play.ticks % MT_ENGINE_TPQN) == 0) {
			mudi_transport_stop(0);
		}
	}

	if ((config_ptr->transport_play.status == MT_STATUS_PLAY) && (config_ptr->transport_play.synchronized)) {

		if (!paused) {
			if ((config_ptr->transport_config.sync_source != MT_SYNC_SOURCE_TRIG) &&
					(config_ptr->transport_config.use_gate_start == 1))
			{
				mudi_transport_set_out_gate_line();
			}

			if(config_ptr->transport_config.scale == 0) {
				config_ptr->transport_config.scale = 1;
			}

			uint16_t tm = config_ptr->transport_play.ticks % ((uint8_t)(MT_ENGINE_TPQN / config_ptr->transport_config.scale));

			//******************** TICK MESSAGES ******************************
			msg.sender = MUDI_TRANSPORT_MODULE_ID;
			msg.messageCode = MUDI_MSG_CODE_TRANSPORT_TICK_EVENT;
			msg.msg_data[0] = tm >> 8;
			msg.msg_data[1] = tm;
			msg.msg_data[2] = 0;//config_ptr->transport_play.beats >> 8;
			msg.msg_data[3] = 0;//config_ptr->transport_play.beats;
			msg.msg_len = 4;
			mudi_engine_send_message(&msg, 1);

			// BEAT Messages (start and half time)
			if ((config_ptr->transport_play.metronome_ticks % MT_ENGINE_TPQN) == 0) {
				config_ptr->transport_play.beats++;
				msg.sender = MUDI_TRANSPORT_MODULE_ID;
				msg.messageCode = MUDI_MSG_CODE_START_BEAT_EVENT;
				msg.msg_data[0] = config_ptr->transport_play.beats >> 8;
				msg.msg_data[1] = config_ptr->transport_play.beats;
				msg.msg_len = 2;
				mudi_engine_send_message(&msg, 1);
			} else if ((config_ptr->transport_play.metronome_ticks % MT_ENGINE_TPQN) == (MT_ENGINE_TPQN / 2)) {
				msg.sender = MUDI_TRANSPORT_MODULE_ID;
				msg.messageCode = MUDI_MSG_CODE_HALF_BEAT_EVENT;
				msg.msg_data[0] = config_ptr->transport_play.beats >> 8;
				msg.msg_data[1] = config_ptr->transport_play.beats;
				msg.msg_len = 2;
				mudi_engine_send_message(&msg, 1);

				if (config_ptr->mudi_play_status.gate_percentage == MT_GATE_MODE_RANDOM) {
					_mudi_transport_recalc_gate_ticks();
				}
				if (config_ptr->mudi_play_status.swing_percentage == MT_SWING_MODE_RANDOM) {
					_mudi_transport_recalc_swing_ticks();
				}
			}

			/**
			 * MIDI TIMING CLOCK Messages (sent 24 times per quarter).
			 */
			if (!(config_ptr->transport_play.metronome_ticks % (MT_ENGINE_TPQN / 24))) {
				//MIDI time clock message...
				msg.sender = MUDI_TRANSPORT_MODULE_ID;
				msg.messageCode = MUDI_MSG_CODE_MIDI_OUT_CLOCK_EVENT;
				msg.msg_data[0] = MUDI_MIDI_TIMING_CLOCK;
				msg.msg_len = 1;
				mudi_engine_send_message(&msg, 1);
			}

			/**
			 * TRIG CLOCK Messages (sent 'transport_config.sync_out_ppq' times per quarter).
			 * Messages are sent only when not in TRIG slave mode because they
			 * are already sent on the OUT port as they arrive by the master.
			 */
			if (config_ptr->transport_config.sync_source != MT_SYNC_SOURCE_TRIG) {
				uint16_t sync_tick = config_ptr->transport_play.metronome_ticks % (MT_ENGINE_TPQN / config_ptr->transport_config.sync_out_ppq);

				if (sync_tick == 0) {
					trig_message_high = 1;
					send_trig_message = 1;
					sync_out_trig_time = chVTGetSystemTimeX();
				} else {
					if (config_ptr->transport_config.sync_out_pulse_duration_ms) {
						if (trig_message_high == 1) {
							if ((chVTGetSystemTimeX() - sync_out_trig_time) > chTimeMS2I(config_ptr->transport_config.sync_out_pulse_duration_ms)) {
								sync_out_trig_time = chVTGetSystemTimeX();
								trig_message_high = 0;
								send_trig_message = 1;
							}
						}
					} else {
						if (sync_tick == (MT_ENGINE_TPQN / (2 * config_ptr->transport_config.sync_out_ppq))) {
							trig_message_high = 0;
							send_trig_message = 1;
						}
					}
				}

				if (send_trig_message) {
					send_trig_message = 0;
					msg.sender = MUDI_TRANSPORT_MODULE_ID;
					msg.messageCode = MUDI_MSG_CODE_TRIG_OUT_CLOCK_EVENT;
					msg.msg_data[0] = trig_message_high;
					msg.msg_len = 1;
					mudi_engine_send_message(&msg, 1);
				}
			} //trig out messages

			config_ptr->transport_play.metronome_ticks++;
		} //paused

		/************************* PLL CALCULATION ***************************
		 * PLL Calculation. We evaluate the difference between 'config_ptr->transport_play.ref_ticks' that
		 * represents the reference count (counted every sync in message) and 'config_ptr->transport_play.metronome_ticks'
		 * that represents the actual count (ignoring SCALE and RATCHETs).
		 * When INTERNAL SYNC... we are always in phase so force gap to zero.
		 */
		if ((config_ptr->transport_config.sync_source != MT_SYNC_SOURCE_INT) && (config_ptr->transport_play.ref_ticks > 0)) {
			if (!config_ptr->transport_play.stopRequest) {
				config_ptr->transport_play.tick_gap = config_ptr->transport_play.ref_ticks - (config_ptr->transport_play.metronome_ticks - 0);
			} else {
				//force to reach rapidly the end of beat to STOP
				config_ptr->transport_play.tick_gap = 1;
			}
		} else {
			config_ptr->transport_play.tick_gap = 0;
		}

		if ((config_ptr->transport_play.tick_gap < (-(MT_ENGINE_TPQN / config_ptr->transport_config.sync_in_ppq)))) {
			paused = 1;
		} else if (config_ptr->transport_play.tick_gap > 0) {
			config_ptr->transport_play.ticks++;
			paused = 0;
			gptChangeInterval(config_ptr->transport_config.gptDriver, MT_ENGINE_MIN_INTERVAL);
		} else {
			paused = 0;
			config_ptr->transport_play.ticks = config_ptr->transport_play.ticks % MT_ENGINE_TPQN;

			config_ptr->transport_play.ticks++;
			gptChangeInterval(config_ptr->transport_config.gptDriver, config_ptr->transport_play.scaled_bpm_interval);
		}
	} else {
		if (config_ptr->transport_config.sync_source != MT_SYNC_SOURCE_TRIG) {
			//Ensure Trigger Clock Level is always ZERO
			/*msg.sender = MUDI_TRANSPORT_MODULE_ID;
			 msg.messageCode = MUDI_MSG_CODE_TRIG_OUT_CLOCK_EVENT;
			 msg.msg_data[0] = 0;
			 msg.msg_len = 1;
			 mudi_engine_send_message(&msg, 1);*/
			palWriteLine(config_ptr->transport_config.sync_out_clock_line, 0);
			mudi_transport_clear_out_gate_line();
		}
	}
	chSysUnlockFromISR();
}

static void transport_engine_gateSyncCallBack(void *arg) {
	(void) arg;
	chSysLockFromISR();

	uint8_t gate_level = !palReadLine(config_ptr->transport_config.sync_in_gate_line);

	if(config_ptr->transport_config.sync_in_gate_line_polarity == 0) {
		gate_level = palReadLine(config_ptr->transport_config.sync_in_gate_line);
	}

	if (gate_level) {
		mudi_transport_set_out_gate_line();
		mudi_transport_play(0, 1);
	} else {
		mudi_transport_clear_out_gate_line();
		mudi_transport_stop(1);
	}

	msg.sender = MUDI_TRIG_MODULE_ID;
	msg.messageCode = MUDI_MSG_CODE_SYNC_GATE_IN_EVENT;
	msg.msg_data[0] = gate_level;
	msg.msg_len = 1;
	mudi_engine_send_message(&msg, 1);

	chSysUnlockFromISR();
}

static void transport_engine_clockSyncCallBack(void *arg) {
	(void) arg;
	chSysLockFromISR();

	uint8_t sync_clock_level = 0;
	sync_clock_level = (palReadLine(config_ptr->transport_config.sync_in_clock_line) == PAL_HIGH) ? 0 : 1;

	if (config_ptr->transport_config.sync_source == MT_SYNC_SOURCE_TRIG) {
		msg.sender = MUDI_TRIG_MODULE_ID;
		msg.messageCode = MUDI_MSG_CODE_SYNC_CLOCK_IN_EVENT;

		if (sync_clock_level) {
			palSetLine(config_ptr->transport_config.sync_out_clock_line);
			mudi_transport_parse_timing_message(MUDI_TRIG_MODULE_ID);
			msg.msg_data[0] = 1;
		} else {
			palClearLine(config_ptr->transport_config.sync_out_clock_line);
			msg.msg_data[0] = 0;
		}

		msg.msg_len = 1;
		mudi_engine_send_message(&msg, 1);
	}
	chSysUnlockFromISR();
}

static GPTConfig transport_engine_timer_cfg = { MT_ENGINE_FREQUENCY, transport_engine_timer_cb, 0, 0 };

void mudi_transport_init() {

	//Default values
	config_ptr->transport_play.bpm = MUDI_DEFAULT_BPM;
	config_ptr->transport_play.status = MT_STATUS_STOP;
	config_ptr->mudi_play_status.gate_percentage = 50;
	config_ptr->mudi_play_status.swing_percentage = 0;

	if (config_ptr->transport_config.scale == 0) {
		config_ptr->transport_config.scale = 1.0f;
	}

	mudi_transport_reset();
	//mudi_transport_configure_timer();

	if (config_ptr->transport_config.use_gate_start) {
		if (config_ptr->transport_config.sync_in_gate_line) {
#if defined(PAL_USE_CALLBACKS) && PAL_USE_CALLBACKS == TRUE
			palEnableLineEvent(config_ptr->transport_config.sync_in_gate_line, PAL_EVENT_MODE_BOTH_EDGES);
			palSetLineCallback(config_ptr->transport_config.sync_in_gate_line, transport_engine_gateSyncCallBack, NULL);
#else
#error "You must enable PAL_USE_CALLBACKS in halconf.h"
#endif
		}
	}

	if (config_ptr->transport_config.sync_in_clock_line) {
#if defined(PAL_USE_CALLBACKS) && PAL_USE_CALLBACKS == TRUE
		palEnableLineEvent(config_ptr->transport_config.sync_in_clock_line, PAL_EVENT_MODE_BOTH_EDGES);
		palSetLineCallback(config_ptr->transport_config.sync_in_clock_line, transport_engine_clockSyncCallBack, NULL);
#else
#error "You must enable PAL_USE_CALLBACKS in halconf.h"
#endif
	}
}

void mudi_transport_reset() {
	config_ptr->transport_play.ref_ticks = 0;
	config_ptr->transport_play.ticks = 0;
	config_ptr->transport_play.beats = 0;
	config_ptr->transport_play.sync_in_msg_counter = 0;
	config_ptr->transport_play.tick_gap = 0;
	config_ptr->transport_play.metronome_ticks = 0;
	config_ptr->transport_play.stopRequest = 0;
	config_ptr->transport_play.synchronized = 0;
	config_ptr->transport_play.playArmed = 0;

	/*msg.sender = MUDI_TRANSPORT_MODULE_ID;
	msg.messageCode = MUDI_MSG_CODE_MIDI_OUT_MSG_EVENT;
	msg.msg_data[0] = MIDI_C_ALL_NOTES_OFF;
	msg.msg_data[1] = 123;
	msg.msg_data[2] = 0;
	msg.msg_len = 3;
	mudi_engine_send_message(&msg, 1);*/
}

void mudi_transport_configure(uint8_t sync_source, uint8_t sync_ppq, uint8_t tap_count) {
	mudi_transport_set_sync_source(sync_source, sync_ppq);
	mudi_transport_set_sync_ppq(sync_ppq); //Configure SYNC OUT pulses
	mudi_transport_set_taps(tap_count);
}

void mudi_transport_set_gate_percentage(uint8_t value) {
	config_ptr->mudi_play_status.gate_percentage = value;
	_mudi_transport_recalc_gate_ticks();
}

void mudi_transport_set_swing_percentage(uint8_t value) {
	config_ptr->mudi_play_status.swing_percentage = value;
	_mudi_transport_recalc_swing_ticks();
}

void mudi_transport_set_scale(float scale) {
	if(scale <= 1) {
		scale = 1;
	}

	config_ptr->transport_config.scale = scale;

	config_ptr->mudi_play_status.ticks_per_step = MT_ENGINE_TPQN / scale;

	_mudi_transport_recalc_gate_ticks();
	_mudi_transport_recalc_swing_ticks();

	mudi_transport_ensure_min_timer_interval();
}

void _mudi_transport_recalc_gate_ticks() {
	if (config_ptr->mudi_play_status.gate_percentage == MT_GATE_MODE_RANDOM) {
		srand(chTimeI2MS(chVTGetSystemTimeX()));
		config_ptr->mudi_play_status.gate_ticks = (rand() % config_ptr->mudi_play_status.ticks_per_step);
	} else {
		config_ptr->mudi_play_status.gate_ticks = config_ptr->mudi_play_status.ticks_per_step * ((float) config_ptr->mudi_play_status.gate_percentage / 100);
	}
	if(config_ptr->mudi_play_status.gate_ticks < MT_MIN_GATE_SWING_TICKS) {
		config_ptr->mudi_play_status.gate_ticks = MT_MIN_GATE_SWING_TICKS;
	}
}

void _mudi_transport_recalc_swing_ticks() {
	if(config_ptr->mudi_play_status.swing_percentage < 50) {
		config_ptr->mudi_play_status.swing_percentage = 50;
	}

	if (config_ptr->mudi_play_status.swing_percentage == MT_SWING_MODE_RANDOM) {
		srand(chTimeI2MS(chVTGetSystemTimeX()));
		config_ptr->mudi_play_status.swing_ticks = (rand() % config_ptr->mudi_play_status.ticks_per_step);
	} else {
		config_ptr->mudi_play_status.swing_ticks = config_ptr->mudi_play_status.ticks_per_step * ((float) (config_ptr->mudi_play_status.swing_percentage - 50) / 100);
	}
	//if(config_ptr->mudi_play_status.swing_ticks > (MT_MIN_GATE_SWING_TICKS - 4)) {
		//config_ptr->mudi_play_status.swing_ticks = (MT_MIN_GATE_SWING_TICKS - 4);
	//}
}

void mudi_transport_set_sync_source(uint8_t sync_source, uint8_t sync_ppq) {
	config_ptr->transport_config.sync_source = sync_source;

	switch (config_ptr->transport_config.sync_source) {
	case (MT_SYNC_SOURCE_MIDI):
	case (MT_SYNC_SOURCE_USB): {
		config_ptr->transport_config.sync_in_ppq = 24;
	    config_ptr->transport_config.sync_out_ppq = sync_ppq;
		break;
	}
	case (MT_SYNC_SOURCE_TRIG): {
		config_ptr->transport_config.sync_in_ppq = sync_ppq;
	    config_ptr->transport_config.sync_out_ppq = sync_ppq;
		break;
	}
	case (MT_SYNC_SOURCE_INT): {
	    config_ptr->transport_config.sync_out_ppq = sync_ppq;
		break;
	}
	}

	//config_ptr->transport_config.sync_out_ppq = sync_ppq;
	mudi_transport_reset();
}

uint8_t mudi_transport_get_sync_source() {
	return config_ptr->transport_config.sync_source;
}

float mudi_transport_get_bpm(void) {
	return config_ptr->transport_play.bpm;
}

int16_t mudi_transport_get_ticks_gap() {
	return config_ptr->transport_play.tick_gap;
}

void mudi_transport_set_sync_ppq(uint8_t sync_ppq) {

  if ((config_ptr->transport_config.sync_source == MT_SYNC_SOURCE_TRIG) || (config_ptr->transport_config.sync_source == MT_SYNC_SOURCE_INT)) {
      config_ptr->transport_config.sync_out_ppq = sync_ppq;
      config_ptr->transport_config.sync_in_ppq = sync_ppq;
  }
  else {
      config_ptr->transport_config.sync_out_ppq = sync_ppq;
      config_ptr->transport_config.sync_in_ppq = MT_SYNC_PPQ_24;
  }

  //mudi_transport_reset();
}

void mudi_transport_set_taps(uint8_t tap_count) {
	config_ptr->transport_config.tap_messages = tap_count;
}

void mudi_transport_manage_tap_pressed() {
	if(config_ptr->transport_config.tap_messages > 0) {
		time_msecs_t now = chTimeI2MS(chVTGetSystemTimeX());

		if (tap_pressed_counter < (config_ptr->transport_config.tap_messages - 1)) {

			if (tap_pressed_counter == 0) {
				first_tap_time = now;
				config_ptr->mudi_play_status.tap_status = MUDI_TAP_STATUS_TAPPING;
			}

			tap_pressed_counter++;
			tap_time_gap = now - first_tap_time;
		} else {

			tap_pressed_counter = 0;
			tap_time_gap = 0;
			config_ptr->mudi_play_status.tap_status = MUDI_TAP_STATUS_IDLE;

			float total_taps_time = (float) (now - first_tap_time);
			float quarter_tempo = total_taps_time / ((float) (config_ptr->transport_config.tap_messages - 1));

			mudi_transport_change_bpm(60000.00f / quarter_tempo);
		}
	}
}

void mudi_transport_check_tap_reset() {
	if (config_ptr->mudi_play_status.tap_status == MUDI_TAP_STATUS_TAPPING) {
		time_msecs_t now = chTimeI2MS(chVTGetSystemTimeX());

		if ((now - first_tap_time) > MUDI_TAP_MAX_TIMEOUT_MS) {
			config_ptr->mudi_play_status.tap_status = MUDI_TAP_STATUS_IDLE;
			tap_pressed_counter = 0;
			tap_time_gap = 0;

			msg.sender = MUDI_TRANSPORT_MODULE_ID;
			msg.messageCode = MUDI_MSG_CODE_TAP_RESETTED_EVENT;
			msg.msg_len = 0;
			mudi_engine_send_message(&msg, 1);
		}
	}
}

void mudi_transport_start() {
	mudi_transport_reset();
	gptStart(config_ptr->transport_config.gptDriver, &transport_engine_timer_cfg);
	if (config_ptr->transport_play.main_bpm_interval == 0) {
		config_ptr->transport_play.main_bpm_interval = 1000;
	}
	gptStartContinuous(config_ptr->transport_config.gptDriver, config_ptr->transport_play.main_bpm_interval);
	mudi_transport_configure_timer();
}

uint8_t mudi_transport_isPlaying() {
	return (config_ptr->transport_play.status == MT_STATUS_PLAY);
}

void mudi_transport_play(uint8_t immediate, uint8_t armed) {
	config_ptr->transport_play.stopRequest = 0;

	if (immediate) {
		config_ptr->transport_play.playArmed = 1;
		config_ptr->transport_play.status = MT_STATUS_PLAY;
	} else {
		switch (config_ptr->transport_config.sync_source) {
		case (MT_SYNC_SOURCE_MIDI):
		case (MT_SYNC_SOURCE_USB): {
			config_ptr->transport_play.status = MT_STATUS_PLAY;

			if (!config_ptr->transport_config.use_midi_start) {
				config_ptr->transport_play.playArmed = 1;
			} else {
				config_ptr->transport_play.playArmed = armed;
			}
			break;
		}
		case (MT_SYNC_SOURCE_TRIG): {
			//Exclude the case when transport setting if @1PPS (in this case timer does not start)
			//and modules are drived externally based on Clock signal
			if (config_ptr->transport_config.sync_in_ppq > 1) {
				config_ptr->transport_play.status = MT_STATUS_PLAY;

				if (!config_ptr->transport_config.use_gate_start) {
					config_ptr->transport_play.playArmed = 1;
				} else {
					config_ptr->transport_play.playArmed = armed;
				}
			}
			break;
		}
		case (MT_SYNC_SOURCE_INT): {
			config_ptr->transport_play.playArmed = 1;
			config_ptr->transport_play.status = MT_STATUS_PLAY;
			config_ptr->transport_play.synchronized = 1;
			break;
		}
		}
	}

	if ((config_ptr->transport_config.sync_source == MT_SYNC_SOURCE_INT) &&
			(config_ptr->transport_config.use_midi_start)) {
		//Sends MIDI Stop message
		msg.sender = MUDI_TRANSPORT_MODULE_ID;
		msg.messageCode = MUDI_MSG_CODE_MIDI_OUT_MSG_EVENT;
		msg.msg_data[0] = MUDI_MIDI_START;
		msg.msg_len = 1;
		mudi_engine_send_message(&msg, 1);
	}

}

void mudi_transport_stop(uint8_t safe) {
	if (safe) {
		switch (config_ptr->transport_config.sync_source) {
		case (MT_SYNC_SOURCE_MIDI):
		case (MT_SYNC_SOURCE_USB): {
			//if (config_ptr->transport_config.use_midi_start) {
				config_ptr->transport_play.stopRequest = 1;
			//}
			break;
		}
		case (MT_SYNC_SOURCE_TRIG): {
			//if (config_ptr->transport_config.use_gate_start) {
				config_ptr->transport_play.stopRequest = 1;
			//}
			break;
		}
		case (MT_SYNC_SOURCE_INT): {
			config_ptr->transport_play.stopRequest = 1;
			break;
		}
		}
	} else {
		config_ptr->transport_play.status = MT_STATUS_STOP;
		config_ptr->transport_play.stopRequest = 0;
		mudi_transport_reset();

		msg.sender = MUDI_TRANSPORT_MODULE_ID;
		msg.messageCode = MUDI_MSG_CODE_TRANSPORT_STOP_EVENT;
		msg.msg_len = 0;
		mudi_engine_send_message(&msg, 1);

		if ((config_ptr->transport_config.sync_source == MT_SYNC_SOURCE_INT) &&
				(config_ptr->transport_config.use_midi_start)) {
			//Sends MIDI Stop message
			msg.sender = MUDI_TRANSPORT_MODULE_ID;
			msg.messageCode = MUDI_MSG_CODE_MIDI_OUT_MSG_EVENT;
			msg.msg_data[0] = MUDI_MIDI_STOP;
			msg.msg_len = 1;
			mudi_engine_send_message(&msg, 1);
		}
	}
}

void mudi_transport_pause() {
	config_ptr->transport_play.status = MT_STATUS_PAUSE;
}

void mudi_transport_change_bpm(float bpm) {
	if(bpm > MUDI_MAX_BPM) {
		bpm = MUDI_MAX_BPM;
	}

	config_ptr->transport_play.bpm = bpm;
	mudi_transport_configure_timer();
}

void mudi_transport_parse_tap() {
	//TODO
}

void mudi_transport_parse_timing_message(uint8_t sender) {
	uint8_t process_message = 0;

	switch (sender) {
	case (MUDI_MIDI_SERIAL_MODULE_ID): {
		process_message = (config_ptr->transport_config.sync_source == MT_SYNC_SOURCE_MIDI);
		break;
	}
	case (MUDI_MIDI_USB_MODULE_ID): {
		process_message = (config_ptr->transport_config.sync_source == MT_SYNC_SOURCE_USB);
		break;
	}
	case (MUDI_TRIG_MODULE_ID): {
		process_message = (config_ptr->transport_config.sync_source == MT_SYNC_SOURCE_TRIG);
		break;
	}
	}

	if (process_message && config_ptr->transport_play.playArmed) {
		config_ptr->transport_play.synchronized = 1;

		if (config_ptr->transport_play.sync_in_msg_counter > 0) {
			config_ptr->transport_play.ref_ticks += (MT_ENGINE_TPQN / config_ptr->transport_config.sync_in_ppq);

			if (config_ptr->transport_play.sync_in_msg_counter >= (config_ptr->transport_config.sync_in_ppq - 1)) {
				if (!(config_ptr->transport_play.sync_in_msg_counter % config_ptr->transport_config.sync_in_ppq)) {
					mudi_transport_evaluate_bpm();
				}
			} else {
				//Start timer with the actual BPM until the first config_ptr->transport_config.sync_in_ppq message arrive
			}
		} else {
			config_ptr->transport_play.sync_in_message_time = chVTGetSystemTimeX();
		}

		config_ptr->transport_play.sync_in_msg_counter++;
	}
}

void mudi_transport_evaluate_bpm() {
	systime_t timestamp = chVTGetSystemTimeX();
	systime_t sync_in_period;

	if (config_ptr->transport_play.sync_in_message_time <= timestamp) {
		sync_in_period = (timestamp - config_ptr->transport_play.sync_in_message_time);
	} else {
		sync_in_period = ((0xFFFFFFFF - config_ptr->transport_play.sync_in_message_time) + config_ptr->transport_play.sync_in_message_time);
	}

	if(sync_in_period > 0) {
		config_ptr->transport_play.sync_in_message_time = timestamp;

		float new_bpm = ((((float) chTimeS2I(60)) / sync_in_period));

		if ((new_bpm >= MUDI_MIN_BPM) && (new_bpm <= MUDI_MAX_BPM)) {
			float bpm_delta = new_bpm - config_ptr->transport_play.bpm;

			if (fabs(bpm_delta) < 500) {
				mudi_transport_change_bpm(new_bpm);
			}
		} else {
			if(new_bpm < MUDI_MIN_BPM) {
				if(config_ptr->transport_play.bpm != new_bpm)
					mudi_transport_change_bpm(MUDI_MIN_BPM);
			} else {
				if((config_ptr->transport_play.bpm != new_bpm) && (config_ptr->transport_play.bpm != MUDI_MAX_BPM)) {
					mudi_transport_change_bpm(MUDI_MAX_BPM);
				}
			}
		}
	}
}

void mudi_transport_configure_timer() {

	if (config_ptr->transport_play.bpm < MUDI_MIN_BPM)
		config_ptr->transport_play.bpm = MUDI_MIN_BPM;
	if (config_ptr->transport_play.bpm > MUDI_MAX_BPM)
		config_ptr->transport_play.bpm = MUDI_MAX_BPM;

	config_ptr->transport_play.main_bpm_interval = (transport_engine_timer_cfg.frequency * 60) / (config_ptr->transport_play.bpm * MT_ENGINE_TPQN);

	mudi_transport_ensure_min_timer_interval();

	gptChangeInterval(config_ptr->transport_config.gptDriver, config_ptr->transport_play.scaled_bpm_interval);

#if 0
	msg.sender = MUDI_TRANSPORT_MODULE_ID;
	msg.messageCode = MUDI_MSG_CODE_BPM_CHANGED_EVENT;
	msg.msg_len = 0;
	mudi_engine_send_message(&msg, 1);
#endif
}

void mudi_transport_ensure_min_timer_interval() {
	//config_ptr->transport_play.scaled_bpm_interval = (float) config_ptr->transport_play.main_bpm_interval / config_ptr->transport_config.scale;
	config_ptr->transport_play.scaled_bpm_interval = config_ptr->transport_play.main_bpm_interval;

	if (config_ptr->transport_play.scaled_bpm_interval < MT_ENGINE_MIN_INTERVAL) {
		config_ptr->transport_play.scaled_bpm_interval = MT_ENGINE_MIN_INTERVAL;
	}
}

void mudi_transport_set_out_gate_line() {
	if(config_ptr->transport_config.use_gate_start) {
		if(config_ptr->transport_config.sync_out_gate_line_polarity == 0) {
			palWriteLine(config_ptr->transport_config.sync_out_gate_line, 0);
		}
		else {
			palWriteLine(config_ptr->transport_config.sync_out_gate_line, 1);
		}
	}
}

void mudi_transport_clear_out_gate_line() {
	if(config_ptr->transport_config.use_gate_start) {
		if(config_ptr->transport_config.sync_out_gate_line_polarity == 0) {
			palWriteLine(config_ptr->transport_config.sync_out_gate_line, 1);
		}
		else {
			palWriteLine(config_ptr->transport_config.sync_out_gate_line, 0);
		}
	}
}
#endif
