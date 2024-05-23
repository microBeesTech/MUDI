/*
 * sync_engine.h
 *
 *  Created on: 09/apr/2021
 *      Author: MarcoLetteri
 */

#ifndef MODULES_TRANSPORT_SYNC_ENGINE_H_
#define MODULES_TRANSPORT_SYNC_ENGINE_H_

#define MT_SYNC_SOURCE_INT		0U
#define MT_SYNC_SOURCE_MIDI		1U
#define MT_SYNC_SOURCE_USB		2U
#define MT_SYNC_SOURCE_TRIG		3U

#define MT_SYNC_PPQ_1		1U
#define MT_SYNC_PPQ_2		2U
#define MT_SYNC_PPQ_4		4U
#define MT_SYNC_PPQ_8		8U
#define MT_SYNC_PPQ_24		24U
#define MT_SYNC_PPQ_48		48U

//Ticks Per Quarter Note - Represents transport resolution
#define MT_ENGINE_FREQUENCY			1000000U
#define MT_ENGINE_DEFAULT_TAPS    	4U
#define MT_ENGINE_MIN_INTERVAL    	620U

#define MT_SCALE_1_4				1.0f
#define MT_SCALE_1_4T				1.5f
#define MT_SCALE_1_8				2.0f
#define MT_SCALE_1_8T				3.0f
#define MT_SCALE_1_16				4.0f
#define MT_SCALE_1_16T			6.0f
#define MT_SCALE_1_32				8.0f
#define MT_SCALE_1_32T			12.0f

#define MT_TAPS_2			2U
#define MT_TAPS_3			3U
#define MT_TAPS_4			4U

#define MT_STATUS_PLAY			0U
#define MT_STATUS_RUNNING		1U
#define MT_STATUS_STOP			2U
#define MT_STATUS_PAUSE			3U

#define MT_GATE_MODE_RANDOM								254U
// other values for gate (from 1 to 100 define effective percentage)

#define MT_SWING_MODE_RANDOM								254U
// other values for swing (from 1 to 100 define effective percentage)

#define MT_MIN_GATE_SWING_TICKS						4U

void mudi_transport_init(void);

void mudi_transport_configure(uint8_t sync_source, uint8_t sync_ppq, uint8_t tap_count);
void mudi_transport_change_bpm(float bpm);
void mudi_transport_configure_timer(void);

void mudi_transport_set_sync_source(uint8_t sync_source, uint8_t sync_in_ppq);
void mudi_transport_set_sync_ppq(uint8_t sync_out_ppq);
void mudi_transport_set_taps(uint8_t tap_count);
void mudi_transport_set_scale(float scale);
void mudi_transport_evaluate_bpm(void);

uint8_t mudi_transport_get_sync_source(void);
float mudi_transport_get_bpm(void);
int16_t mudi_transport_get_ticks_gap(void);

void mudi_transport_start(void);
void mudi_transport_play(uint8_t immediate, uint8_t armed);
void mudi_transport_stop(uint8_t safe);
void mudi_transport_pause(void);
void mudi_transport_parse_timing_message(uint8_t sender);
void mudi_transport_parse_tap(void);
void mudi_transport_reset(void);

uint8_t mudi_transport_isPlaying(void);

void mudi_transport_ensure_min_timer_interval(void);

void mudi_transport_set_out_gate_line(void);
void mudi_transport_clear_out_gate_line(void);

void mudi_transport_set_gate_percentage(uint8_t value);
void mudi_transport_set_swing_percentage(uint8_t value);

void mudi_transport_manage_tap_pressed(void);
void mudi_transport_check_tap_reset(void);

#endif /* MODULES_TRANSPORT_SYNC_ENGINE_H_ */
