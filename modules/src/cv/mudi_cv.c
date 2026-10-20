/*
 * mudi_cv.c
 *
 *  Created on: 30/nov/2021
 *      Author: MarcoLetteri
 */

#include "mudi.h"

//float podu;
pwmcnt_t cv1_duty, cv2_duty;
int16_t relative_note;
uint8_t refNote_memory;
float pitchbend_var_in_millivolt;

int16_t ltable_1[127] = {
		0, 4450, 8050, 3000, 6500, 1600, 5100, 8600, 3700, 7200, 2070, 5820,
		670, 4170, 7910, 2760, 6300, 1350, 4840, 8360, 3440, 6930, 1790, 5550,
		400, 3900, 7630, 2500, 6000, 1070, 4610, 8100, 3210, 6700, 1530, 5260,
		130, 3630, 7380, 2200, 5630, 770, 4290, 7780, 2870, 6340, 1230, 4980,
		0, 3340, 7040, 1930, 5420, 530, 4030, 7470, 2600, 6100, 940, 4720,
		0, 3070, 6790, 1610, 5150, 200, 3900, 7300, 2360, 5900, 740, 4520,
		0, 2880, 6600, 1450, 4910, 100, 3540, 7090, 2100, 5790, 500, 4290,
		0, 2590, 6330, 1200, 4700, 10, 3300, 6800, 1900, 5500, 300, 4100,
		0, 2340, 6090, 900, 4400, 100, 3000, 6500, 1500, 5000, 0, 3600,
		0, 1960, 5700, 600, 4100, 0, 2700, 0, 3800, 7400, 2200, 5900,
		0, 2900, 6700, 1600, 6600, 1700, 5300};

void mudi_cv_init() {
	//podu = PITCH_OCTAVE_DUTY_UNIT;
}

void mudi_cv_start() {
	//PITCH
	pwmDisableChannel(config_ptr->cv_config.pwmDriver, config_ptr->cv_config.pitch_ch1);
	pwmDisableChannel(config_ptr->cv_config.pwmDriver, config_ptr->cv_config.pitch_ch2);
	//MOD
	pwmDisableChannel(config_ptr->cv_config.pwmDriver, config_ptr->cv_config.mod_ch);
}

void mudi_cv_set_mod_value(uint8_t modValue) {
	//STEP 2 - MODULATION
	//Max voltage calculation (costants are from 5 to 12)
	float max_mod_ref = 100 * (((float) (config_ptr->cv_config.mod_cv_max_voltage + 0)) / ((float) 12));
	uint16_t mod_duty = ((modValue * max_mod_ref) / 127);

	pwmcnt_t pw = PWM_PERCENTAGE_TO_WIDTH(config_ptr->cv_config.pwmDriver, (uint32_t)(mod_duty * 100));

	if (pw <= 10000) {
		pwmEnableChannel(config_ptr->cv_config.pwmDriver, config_ptr->cv_config.mod_ch, pw);
	}
}

void mudi_cv_drive_gate() {
	if (config_ptr->mudi_play_status.stats.playing_notes_count > 0) {
		// Deassert every level line first (inactive = HIGH), then assert only the
		// selected one. Without this, switching level while the gate is held ON
		// would leave the previously-selected line still asserted (e.g. 5V then
		// 12V would drive both), so the output never switches cleanly.
		palSetLine(config_ptr->cv_config.gate_5V_line);
		palSetLine(config_ptr->cv_config.gate_12V_line);

		switch (config_ptr->cv_config.gate_cv_output) {
		case (GATE_CV_OUTPUT_S_TRIGGER):
			//Active LOW
			palClearLine(config_ptr->cv_config.gate_0V_line);
			break;
		case (GATE_CV_OUTPUT_V_TRIGGER_12V):
			//Active HIGH
			palSetLine(config_ptr->cv_config.gate_0V_line);
			palClearLine(config_ptr->cv_config.gate_12V_line);
			break;
		case (GATE_CV_OUTPUT_V_TRIGGER_5V):
			//Active HIGH
			palSetLine(config_ptr->cv_config.gate_0V_line);
			palClearLine(config_ptr->cv_config.gate_5V_line);
			break;
		}
	} else {
		palSetLine(config_ptr->cv_config.gate_5V_line);
		palSetLine(config_ptr->cv_config.gate_12V_line);
		if (config_ptr->cv_config.gate_cv_output == GATE_CV_OUTPUT_S_TRIGGER) {
			palSetLine(config_ptr->cv_config.gate_0V_line);
		} else {
			palClearLine(config_ptr->cv_config.gate_0V_line);
		}
	}
}

void mudi_cv_apply_pb_variation(uint16_t pbVariation){
	// 14-bit pitch bend is centred on 8192: -1.0 (full down) .. +1.0 (full up), 0 at rest
	float variation_perc = ((float)pbVariation - 8192.0f) / 8192.0f;
	pitchbend_var_in_millivolt = (1000.0f / 12.0f) * config_ptr->cv_config.pitch_bend_range * variation_perc;
	mudi_cv_set_pitch_value(refNote_memory);
}

void mudi_cv_set_pitch_value(uint8_t ref_note) {
	refNote_memory = ref_note;
	relative_note = (ref_note - config_ptr->cv_config.zerov_midi_note); //-4
	uint8_t u = (relative_note) % 12;

	float output_voltage_mv;

	switch (config_ptr->cv_config.pitch_cv_output) {
	case (PITCH_CV_OUTPUT_HERTS_PER_VOLT): {
		u = (relative_note) % 12;
		relative_note = (ref_note - config_ptr->cv_config.onev_midi_note);

		output_voltage_mv = PITCH_OCTAVE_DUTY_UNIT * (((float) relative_note)) + pitchbend_var_in_millivolt; //volts per octave value

		//Vhz = 2^(Voct - 1)
		output_voltage_mv = powf(2, ((output_voltage_mv / 1000) - 1)) * 1000;
		cv1_duty = (pwmcnt_t) (output_voltage_mv);
		cv2_duty = (pwmcnt_t) (0);

		break;
	}
	case (PITCH_CV_OUTPUT_VOLTS_PER_OCTAVE): {
		if (relative_note >= 0) {
			// A downward bend on the lowest note can go below 0: clamp (negative -> unsigned is UB)
			float cv1_value = (PITCH_OCTAVE_DUTY_UNIT * ((float) relative_note)) + pitchbend_var_in_millivolt;
			cv1_duty = (cv1_value > 0.0f) ? (pwmcnt_t) cv1_value : 0;
			cv2_duty = (pwmcnt_t) (PITCH_NOTE_DUTY_UNIT * ((float) u));
		} else {
			cv1_duty = 0;
			cv2_duty = 0;
		}
		break;
	}
	}

	int32_t tuned_duty = cv2_duty;

	if(relative_note >= 0) {
		tuned_duty = cv2_duty + (ltable_1[relative_note]);
	}

	if (tuned_duty >= 0) {
		cv2_duty = tuned_duty;
	} else {
		cv2_duty = 0;
	}

	if (cv2_duty <= 10000) {
		pwmEnableChannel(config_ptr->cv_config.pwmDriver, config_ptr->cv_config.pitch_ch1, PWM_PERCENTAGE_TO_WIDTH(config_ptr->cv_config.pwmDriver, cv2_duty));
	}

	if (cv1_duty <= 10000) {
		pwmEnableChannel(config_ptr->cv_config.pwmDriver, config_ptr->cv_config.pitch_ch2, PWM_PERCENTAGE_TO_WIDTH(config_ptr->cv_config.pwmDriver, cv1_duty));
	}

}
