/*
 * mudi_types.h
 *
 *  Created on: 24/apr/2021
 *      Author: MarcoLetteri
 */

#ifndef MUDI_MODULES_INCLUDE_MUDI_TYPES_H_
#define MUDI_MODULES_INCLUDE_MUDI_TYPES_H_

#if defined(MUDI_USE_CV) && MUDI_USE_CV == TRUE
typedef struct {
	PWMDriver * pwmDriver;
	uint8_t pitch_ch1;
	uint8_t pitch_ch2;
	uint8_t mod_ch;

	uint8_t mod_cv_max_voltage;

	uint8_t pitch_note_priority;
	uint8_t pitch_cv_output;
	uint8_t zerov_midi_note;
	uint8_t onev_midi_note;

	uint8_t gate_cv_output;

	uint8_t pitch_bend_range;

	ioline_t gate_0V_line;
	ioline_t gate_5V_line;
	ioline_t gate_12V_line;

	float pb_variation;
	uint8_t modValue;

	uint16_t highest_note;
	uint16_t lowest_note;
	uint16_t last_note;
	uint16_t active_notes_count;

} mudi_cv_config_t;
#endif

typedef struct {
#if defined(HAL_USE_GPT) && HAL_USE_GPT == TRUE
	GPTDriver * gptDriver;
#endif
	uint8_t sync_source;
	uint8_t sync_in_ppq;
	uint8_t sync_out_enabled;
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
	uint8_t leds_brightness;
	uint8_t leds_num;
	sysinterval_t led_time;
	uint8_t leds_ws2812b_num;
	PWMDriver * leds_pwmDriver;
	uint8_t leds_pwmDriver_channel;
	uint8_t leds_pwmDriver_dma_req_source;
	I2CDriver * leds_i2cDriver;
	uint8_t leds_i2c_addr;
} mudi_leds_config_t;

#if defined(MUDI_USE_MIDI_SERIAL) && MUDI_USE_MIDI_SERIAL == TRUE
typedef struct {
	SerialDriver* serialDriver;
} mudi_midi_serial_config_t;
#endif

#if defined(MUDI_USE_KEYBED) && MUDI_USE_KEYBED == TRUE
typedef struct {
#if defined(HAL_USE_GPT) && HAL_USE_GPT == TRUE
	GPTDriver * gptDriver;
#endif
	ioline_t in_lines[8];
	ioline_t out_lines[11];
	ioline_t keyscan_data_line;
	ioline_t keyscan_clk_line;
	uint8_t num_in_lines;
	uint8_t num_out_lines;
	uint8_t velocity_curve;
	uint8_t note_transposition;
	uint8_t velocity_noteoff_value;
	uint8_t keynum_offset;
} mudi_keybed_config_t;
#endif

#if defined(MUDI_USE_STORAGE) && MUDI_USE_STORAGE == TRUE
typedef struct {
#if defined(MUDI_STORAGE_USE_24C256) && MUDI_STORAGE_USE_24C256 == TRUE
	uint8_t i2cAddress;
	I2CDriver * storage_i2cDriver;
#endif
} mudi_storage_config_t;
#endif

#if defined(MUDI_USE_LCD) && MUDI_USE_LCD == TRUE
#include "lcd/mudi_lcd_hd44780.h"

typedef struct {
	LCDConfig * lcdConfig;
} mudi_lcd_config_t;
#endif

typedef struct {
	uint16_t mailboxes_reset_cnt;
	uint16_t mailboxes_full_cnt;
	size_t mailboxes_free_cnt;
	uint8_t active;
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
#if defined(MUDI_USE_KEYBED) && MUDI_USE_KEYBED == TRUE
	mudi_keybed_config_t keybed_config;
#endif
#if defined(MUDI_USE_LCD) && MUDI_USE_LCD == TRUE
	mudi_lcd_config_t lcd_config;
#endif
#if defined(MUDI_USE_STORAGE) && MUDI_USE_STORAGE == TRUE
	mudi_storage_config_t storage_config;
#endif
#if defined(MUDI_USE_CV) && MUDI_USE_CV == TRUE
	mudi_cv_config_t cv_config;
#endif
} mudi_config_t;

#endif /* MUDI_MODULES_INCLUDE_MUDI_TYPES_H_ */
