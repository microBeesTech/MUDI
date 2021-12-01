/*
 * mudi_cv.c
 *
 *  Created on: 30/nov/2021
 *      Author: MarcoLetteri
 */

#include "mudi.h"

//float podu;
extern mudi_config_t mudi_config;
/**
 * GATE signal specifications
 *
 * Gate signal must be HIGH for all the time that there's a keypressed.
 *
 * The Voltage level follows the settings variable GATE_CV_OUTPUT
 * and can assume the following values:
 * - S-trig         - Output "Open Collector" (see note below)
 * - V-trig 5V      - Output push pull 5V
 * - V-trig 12V     - Output push pull 12V
 *
 * Instead of providing a high and low voltage output to indicate the pressing
 * and releasing of keys, it uses what is known as an "open collector" output,
 * which basically opens and closes a switch.
 * It requires that the entity that is receiving the signal apply a voltage
 * to the cable, in order to detect the switch opening and closing
 * at the sender's end.
 *
 *
 * PITCH signal specifications
 *
 * PITCH is a PWM signal at 284kHz.
 * Pitch has two options, each with its own keyboard reference settings:
 * - 1 Volt/octave (0-10V)
 *      - 0 volt MIDI note range: C-2 to G8
 * - Hertz per volt (max ~12V)
 *      - 1 volt MIDI note range: C-2 to G8 (1V reference default: C0)
 *
 * MOD signal specifications
 * The MOD output has eight options ranging from 0-12 volts
 */

void mudi_cv_init() {
	//podu = PITCH_OCTAVE_DUTY_UNIT;
}

void mudi_cv_start() {
	//PITCH
	pwmDisableChannel(mudi_config.cv_config.pwmDriver, mudi_config.cv_config.pitch_ch1);
	pwmDisableChannel(mudi_config.cv_config.pwmDriver, mudi_config.cv_config.pitch_ch2);
	//MOD
	pwmDisableChannel(mudi_config.cv_config.pwmDriver, mudi_config.cv_config.mod_ch);
}

void mudi_cv_set_mod(uint8_t value) {
	mudi_config.cv_config.modValue = value;
}

void mudi_cv_send() {
	pwmcnt_t cv1_duty, cv2_duty;
	int16_t ref_note, relative_note;

	if (mudi_config.cv_config.active_notes_count > 0) {
		switch (mudi_config.cv_config.pitch_note_priority) {
		case (NOTE_PRIORITY_HIGH): {
			ref_note = mudi_config.cv_config.highest_note;
			break;
		}
		case (NOTE_PRIORITY_LOW): {
			ref_note = mudi_config.cv_config.lowest_note;
			break;
		}
		case (NOTE_PRIORITY_LAST): {
			ref_note = mudi_config.cv_config.last_note;
			break;
		}
		}

		relative_note = (ref_note - mudi_config.cv_config.zerov_midi_note) - 0; //-4
		uint8_t u = (relative_note) % 12;

		float output_voltage_mv;

		switch (mudi_config.cv_config.pitch_cv_output) {
		case (PITCH_CV_OUTPUT_HERTS_PER_VOLT): {
			u = (relative_note) % 12;
			relative_note = (ref_note - mudi_config.cv_config.onev_midi_note);

			output_voltage_mv = PITCH_OCTAVE_DUTY_UNIT * (((float) relative_note)); //volts per octave value

			//Vhz = 2^(Voct - 1)
			output_voltage_mv = powf(2, ((output_voltage_mv / 1000) - 1));
			cv1_duty = (pwmcnt_t) (output_voltage_mv * 1000);
			cv2_duty = (pwmcnt_t) (0);

			break;
		}
		case (PITCH_CV_OUTPUT_VOLTS_PER_OCTAVE): {
			if (relative_note >= 0) {
				cv1_duty = (pwmcnt_t) (PITCH_OCTAVE_DUTY_UNIT * (((float) relative_note) + mudi_config.cv_config.pb_variation));
				cv2_duty = (pwmcnt_t) (PITCH_NOTE_DUTY_UNIT * (((float) u) + mudi_config.cv_config.pb_variation));
			} else {
				cv1_duty = 0;
				cv2_duty = 0;
			}
			break;
		}
		}

		if (cv2_duty <= 10000) {
			pwmEnableChannel(mudi_config.cv_config.pwmDriver, mudi_config.cv_config.pitch_ch1, PWM_PERCENTAGE_TO_WIDTH(mudi_config.cv_config.pwmDriver, cv2_duty));
		}

		if (cv1_duty <= 10000) {
			pwmEnableChannel(mudi_config.cv_config.pwmDriver, mudi_config.cv_config.pitch_ch2, PWM_PERCENTAGE_TO_WIDTH(mudi_config.cv_config.pwmDriver, cv1_duty));
		}
	}

	//STEP 2 - MODULATION
	//Max voltage calculation (costants are from 5 to 12)
	float max_mod_ref = 100 * (((float) (mudi_config.cv_config.mod_cv_max_voltage + 5)) / ((float) 12));

	uint16_t mod_duty = ((mudi_config.cv_config.modValue * max_mod_ref) / 127);
	pwmcnt_t pw = PWM_PERCENTAGE_TO_WIDTH(mudi_config.cv_config.pwmDriver, (uint32_t)(mod_duty * 90));

	if (pw <= 10000) {
		pwmEnableChannel(mudi_config.cv_config.pwmDriver, mudi_config.cv_config.mod_ch, pw);
	}

	//STEP 3 - GATE
	if (mudi_config.cv_config.active_notes_count > 0) {
		switch (mudi_config.cv_config.gate_cv_output) {
		case (GATE_CV_OUTPUT_S_TRIGGER):
			//Active LOW
			palClearLine(mudi_config.cv_config.gate_0V_line);
			break;
		case (GATE_CV_OUTPUT_V_TRIGGER_12V):
			//Active HIGH
			palClearLine(mudi_config.cv_config.gate_12V_line);
			break;
		case (GATE_CV_OUTPUT_V_TRIGGER_5V):
			//Active HIGH
			palClearLine(mudi_config.cv_config.gate_5V_line);
			break;
		}
	} else {
		palSetLine(mudi_config.cv_config.gate_0V_line);
		palSetLine(mudi_config.cv_config.gate_5V_line);
		palSetLine(mudi_config.cv_config.gate_12V_line);
	}
}
