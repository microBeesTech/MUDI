/*
 * mudi_types.h
 *
 *  Created on: 24/apr/2021
 *      Author: MarcoLetteri
 */

#ifndef MUDI_MODULES_INCLUDE_MUDI_TYPES_H_
#define MUDI_MODULES_INCLUDE_MUDI_TYPES_H_

typedef struct {
	GPTDriver * gptDriver;
	uint8_t sync_source;
	uint8_t sync_in_ppq;
	uint8_t sync_out_ppq;
	uint8_t sync_out_pulse_duration_ms;
	float scale;
	uint8_t tap_messages;
	ioline_t sync_in_clock_line;
	ioline_t sync_in_gate_line;
	ioline_t sync_out_clock_line;
	ioline_t sync_out_gate_line;
	uint8_t use_gate_start;
	uint8_t use_midi_start;
} mudi_transport_config_t;

typedef struct {
	ioline_t leds_line_CS;
	ioline_t leds_line_SDO;
	ioline_t leds_line_SCLK;
	ioline_t leds_line_OE;
	uint8_t leds_polarity;
	uint8_t leds_luminosity;
	uint8_t leds_num;
	sysinterval_t led_time;
} mudi_leds_config_t;

#if defined(MUDI_USE_MIDI_SERIAL) && MUDI_USE_MIDI_SERIAL == TRUE
typedef struct {
	SerialDriver* serialDriver;
} mudi_midi_serial_config_t;
#endif

#if defined(MUDI_USE_KEYBOARD) && MUDI_USE_KEYBOARD == TRUE
typedef struct {
	GPTDriver * gptDriver;
	ioline_t in_lines[8];
	ioline_t out_lines[11];
	uint8_t num_in_lines;
	uint8_t num_out_lines;
} mudi_keyboard_config_t;
#endif

typedef struct {
	uint16_t mailboxes_reset_cnt;
	uint16_t mailboxes_full_cnt;
	size_t mailboxes_free_cnt;
} mudi_debug_t;

typedef struct {
	mudi_debug_t debug;
	mudi_transport_config_t transport_config;
#if defined(MUDI_USE_LEDS) && MUDI_USE_LEDS == TRUE
	mudi_leds_config_t leds_config;
#endif
#if defined(MUDI_USE_MIDI_SERIAL) && MUDI_USE_MIDI_SERIAL == TRUE
	mudi_midi_serial_config_t midi_serial_config;
#endif
#if defined(MUDI_USE_KEYBOARD) && MUDI_USE_KEYBOARD == TRUE
	mudi_keyboard_config_t keyboard_config;
#endif
} mudi_config_t;

#endif /* MUDI_MODULES_INCLUDE_MUDI_TYPES_H_ */
