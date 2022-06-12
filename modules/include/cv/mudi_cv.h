/*
 * mudi_cv.h
 *
 *  Created on: 30/nov/2021
 *      Author: MarcoLetteri
 */

#ifndef MUDI_MODULES_INCLUDE_CV_MUDI_CV_H_
#define MUDI_MODULES_INCLUDE_CV_MUDI_CV_H_

#define	CV_PWM_FREQUENCY_HZ					284000
#define PITCH_NOTE_DUTY_UNIT              	816.7f
#define PITCH_OCTAVE_DUTY_UNIT              82.80f

#define NOTE_PRIORITY_LOW                   0U
#define NOTE_PRIORITY_HIGH                  1U
#define NOTE_PRIORITY_LAST                  2U

#define PITCH_CV_OUTPUT_VOLTS_PER_OCTAVE    0U
#define PITCH_CV_OUTPUT_HERTS_PER_VOLT      1U

#define MOD_CV_SOURCE_MOD_WHEEL             0U
#define MOD_CV_SOURCE_VELOCITY              1U
#define MOD_CV_SOURCE_AFTERTOUCH            2U

#define MOD_CV_MAX_VOLTAGE_5V				5U
#define MOD_CV_MAX_VOLTAGE_6V				6U
#define MOD_CV_MAX_VOLTAGE_7V				7U
#define MOD_CV_MAX_VOLTAGE_8V				8U
#define MOD_CV_MAX_VOLTAGE_9V				9U
#define MOD_CV_MAX_VOLTAGE_10V				10U
#define MOD_CV_MAX_VOLTAGE_11V				11U
#define MOD_CV_MAX_VOLTAGE_12V				12U

#define GATE_CV_OUTPUT_S_TRIGGER            0U
#define GATE_CV_OUTPUT_V_TRIGGER_5V         1U
#define GATE_CV_OUTPUT_V_TRIGGER_12V        2U

extern mudi_config_t *config_ptr;

void mudi_cv_init(void);
void mudi_cv_start(void);
//void mudi_cv_send(void);
void mudi_cv_set_mod_value(uint8_t value);
void mudi_cv_set_pitch_value(uint8_t value);
void mudi_cv_drive_gate(void);
void mudi_cv_apply_pb_variation(uint16_t pbVariation);

#endif /* MUDI_MODULES_INCLUDE_CV_MUDI_CV_H_ */
