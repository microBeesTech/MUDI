/*
 * mudi_types.h
 *
 *  Created on: 24/apr/2021
 *      Author: MarcoLetteri
 */

#ifndef MUDI_MODULES_INCLUDE_MUDI_TYPES_H_
#define MUDI_MODULES_INCLUDE_MUDI_TYPES_H_

#if defined(MUDI_USE_CHORD) && MUDI_USE_CHORD == TRUE
typedef struct {
	//Indicates the interval (in semitones) of a note from the fundamental (lowest note)
	uint8_t intervals[MUDI_ARP_CHORD_MAX_NOTES];
	uint8_t chord_len;
	uint8_t lowest_note;
} mudi_chord_t;
#endif

#if defined(MUDI_USE_INTERRUPT_BUTTONS) && MUDI_USE_INTERRUPT_BUTTONS == TRUE
typedef struct {
	ioline_t button_lines[NUM_INT_BUTTONS_USED];
	uint8_t button_active_value[NUM_INT_BUTTONS_USED];
	uint8_t button_status[NUM_INT_BUTTONS_USED];
	uint8_t button_ids[NUM_INT_BUTTONS_USED];
	systime_t button_debounce_time[NUM_INT_BUTTONS_USED];

} mudi_int_buttons_config_t;
#endif

#if defined(MUDI_USE_ROTARY_ENCODERS) && MUDI_USE_ROTARY_ENCODERS == TRUE
typedef struct {
	ioline_t interrupt_line;
	uint8_t num_encoders;
	ioline_t enc_a_line;
	ioline_t enc_b_line;
	uint8_t encoder_status[8];
	uint8_t encoder_line_a_status[8];
	uint8_t encoder_line_b_status[8];
	time_msecs_t encoder_line_a_time[8];
	time_msecs_t encoder_line_b_time[8];
	/* System time of the last emitted event per encoder, used to measure the
	 * inter-detent interval that is reported as the rotation-speed (gain) signal.
	 * Kept in ticks (not ms) so the difference is wrap-safe via chTimeDiffX(). */
	systime_t encoder_last_event_time[8];
	/* Quadrature transition decoder state (per encoder). encoder_prev_ab holds the
	 * previous 2-bit sample (A<<1)|B; encoder_accum accumulates signed sub-steps over
	 * the current 00 -> ... -> 00 detent excursion. This replaces the old edge-order
	 * FSM (encoder_status + encoder_line_*_time, now legacy/unused) which mis-decoded
	 * direction whenever a fast/aliased rotation jumped 00 -> 11 in a single sample. */
	uint8_t encoder_prev_ab[8];
	int8_t  encoder_accum[8];
} mudi_rotary_encoders_group_t;

typedef struct {
	mudi_rotary_encoders_group_t groups[8]; //max 8 groups of 8 encoders = 64 encoders total
	uint8_t num_groups;
	ioline_t mux_a_line;
	ioline_t mux_b_line;
	ioline_t mux_c_line;
} mudi_rotary_encoders_config_t;
#endif


#if defined(MUDI_USE_FOOTSWITCH) && MUDI_USE_FOOTSWITCH == TRUE
typedef struct {
	ioline_t footswitch_line;
	uint8_t footswitch_polarity;
	uint8_t footswitch_open_value;
} mudi_footswitch_config_t;
#endif

#if defined(MUDI_USE_CV) && MUDI_USE_CV == TRUE
typedef struct {
	PWMDriver * pwmDriver;
	uint8_t pitch_ch1;
	uint8_t pitch_ch2;
	uint8_t mod_ch;

	uint8_t mod_cv_max_voltage;
	uint8_t mod_cv_source;

	uint8_t pitch_note_priority;
	uint8_t pitch_cv_output;
	uint8_t zerov_midi_note;
	uint8_t onev_midi_note;

	uint8_t gate_cv_output;

	uint8_t pitch_bend_range; //semitones

	ioline_t gate_0V_line;
	ioline_t gate_5V_line;
	ioline_t gate_12V_line;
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
	uint8_t sync_in_gate_line_polarity;
	uint8_t sync_out_gate_line_polarity;
	ioline_t sync_out_clock_line;
	ioline_t sync_out_gate_line;
	uint8_t use_gate_start;
	uint8_t use_midi_start;
} mudi_transport_config_t;

typedef void (*mudi_dmx_tx_callback_t)(uint8_t universe, const uint8_t *data, uint16_t len);

typedef struct {
	/* TX */
#if defined(MUDI_USE_DMX) && MUDI_USE_DMX == TRUE
	UARTDriver * uartDriver;
#endif
	ioline_t dmx_tx_line;
	ioline_t dmx_tx_enable_line;
	uint8_t af_num;

	/* RX (set rxUartDriver = NULL to disable) */
#if defined(MUDI_USE_DMX) && MUDI_USE_DMX == TRUE
	UARTDriver * rxUartDriver;
#endif
	ioline_t dmx_rx_line;
	ioline_t dmx_rx_enable_line;
	uint8_t rx_af_num;

	/* Optional TX callback (replaces hardcoded artnetSendDmx) */
	mudi_dmx_tx_callback_t tx_callback;
} mudi_dmx_config_t;

typedef struct {
	ioline_t leds_line_CS;
	ioline_t leds_line_SDO;
	ioline_t leds_line_SCLK;
	ioline_t leds_line_OE;
	uint8_t leds_polarity;
	uint8_t leds_brightness;
	uint8_t leds_num;
	/* Shift-register driver only: number of daisy-chained bytes physically present on the
	 * board (e.g. 3 for a 3x 74HC595 chain). Shifting only those bytes instead of the whole
	 * MAX_LEDS_NUM/8 buffer cuts the bit-banged transfer time, which matters when the frame
	 * is re-shifted at the dimmer rate. 0 keeps the legacy full-buffer behaviour. */
	uint8_t leds_chain_bytes;
	uint8_t leds_order[WS2812_LED_N];
#if defined(MUDI_LEDS_USE_WS2812B) && MUDI_LEDS_USE_WS2812B == TRUE
	PWMDriver * leds_pwmDriver;
	uint8_t leds_pwmDriver_channel;
	uint8_t leds_pwmDriver_dma_req_source;
#endif
#if defined(MUDI_LEDS_USE_I2C) && MUDI_LEDS_USE_I2C == TRUE
	I2CDriver * leds_i2cDriver;
	uint8_t leds_i2c_addr[8];
	uint8_t leds_i2c_devices_num;
#endif
} mudi_leds_config_t;

#if defined(MUDI_USE_MIDI_SERIAL) && MUDI_USE_MIDI_SERIAL == TRUE
typedef struct {
	SerialDriver* serialDriver;
} mudi_midi_serial_config_t;
#endif

#if defined(MUDI_USE_KEYBED) && MUDI_USE_KEYBED == TRUE
typedef struct {
  uint8_t buttons_status_var[24];
  uint8_t buttons_history_var[24];
  time_msecs_t last_interaction_time;
} mudi_keybed_buttons_t;

typedef struct {
#if defined(HAL_USE_GPT) && HAL_USE_GPT == TRUE
	GPTDriver * gptDriver;
#endif
	ioline_t in_lines[8];
	ioline_t out_lines[11];

	ioline_t button_out_lines[8];

	ioline_t keyscan_data_line;
	ioline_t keyscan_clk_line;
	uint8_t num_in_lines;
	uint8_t num_out_lines;
	uint8_t num_button_out_lines;
	uint8_t velocity_curve;
	uint8_t velocity_noteoff_value;
	uint8_t keynum_offset;

	uint8_t keybed_function;
	uint8_t hold;
	mudi_keybed_buttons_t buttons;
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

typedef struct {
	uint16_t mailboxes_reset_cnt;
	uint16_t mailboxes_full_cnt;
	size_t mailboxes_free_cnt;
	uint8_t active;
} mudi_debug_t;

typedef struct {
	float bpm;
	uint16_t ref_ticks;
	uint16_t ticks;
	uint16_t metronome_ticks;
	int16_t tick_gap;
	uint16_t beats;
	uint16_t sync_in_msg_counter;
	systime_t sync_in_message_time;
	uint8_t status;
	uint8_t stopRequest;
	uint8_t playArmed;
	uint8_t synchronized;
#if defined(HAL_USE_GPT) && HAL_USE_GPT == TRUE
	gptcnt_t main_bpm_interval;
	gptcnt_t scaled_bpm_interval;
#endif
} mudi_transport_play_t;

#if defined(MUDI_USE_SEQUENCER) && MUDI_USE_SEQUENCER == TRUE
typedef struct
  __attribute__((packed, aligned(4))) {
    uint8_t seq_pattern_num;
    uint8_t seq_length;
    uint16_t seq_gate_ticks;
    uint16_t seq_swing_ticks;
    uint8_t seq_notes[MS_MAX_NUM_SEQUENCE_STEPS * MS_MAX_NUM_SEQUENCE_STEP_NOTES];
    uint8_t seq_vel[MS_MAX_NUM_SEQUENCE_STEPS * MS_MAX_NUM_SEQUENCE_STEP_NOTES];
    uint8_t seq_prop[MS_MAX_NUM_SEQUENCE_STEPS * MS_MAX_NUM_SEQUENCE_STEP_NOTES];
    uint8_t seq_ratchet[MS_MAX_NUM_SEQUENCE_STEPS];
} mudi_sequence_t;

typedef struct {
	uint8_t steps;
	uint8_t next_seq_mode;
	uint16_t sequence_swing_ticks; //swing percentage * sequencer resolution
	uint16_t sequence_gate_ticks; //gate percentage * sequencer resolution
	mudi_sequence_t sequences[MS_MAX_NUM_SEQUENCES];
	int8_t seq_transposition[MS_MAX_NUM_SEQUENCE_STEPS * MS_MAX_NUM_SEQUENCE_STEP_NOTES];

} mudi_sequencer_config_t;
#endif

typedef struct {
	//count how many notes are currently simoultaneously in NOTE ON status (for CV mainly)
	//uint8_t active_notes_count;
	//count how many notes are currently simoultaneously playing (max 32)... also the Held ones
	uint8_t playing_notes_count;
	//count how many keys are pressed
	//uint8_t pressed_keys_count;

	//indicates the lowest note currently playing
	uint8_t lowest_note;
	//indicates the highest note currently playing
	uint8_t highest_note;
	//indicates the highest note currently pressed on slim keyboard
	//uint8_t highest_pressed_note;
	//indicates the last note played
	uint8_t last_note;
} mudi_play_stats_t;

typedef struct {
	/** Indicates the notes that are currently playing (also hold and transposed notes) **/
	uint8_t playing_notes[MUDI_KEYBOARD_POLIPHONY];
	/** Indicates the note offset to use in case of transpose change between note ON/OFF **/
	int8_t playing_notes_offset[MUDI_KEYBOARD_POLIPHONY];
	/** Stores the status of the playing note (pressed, hold) **/
	uint8_t playing_notes_status[MUDI_KEYBOARD_POLIPHONY];
	/** Stores the source of the playing note (slim keyboard, MIDI or USB, SEQ/ARP ecc...) **/
	//uint8_t playing_notes_source[MUDI_KEYBOARD_POLIPHONY];
	/** Stores info about CV driving of the note... if 1 note drives CV**/
	//uint8_t playing_notes_cv_status[MUDI_KEYBOARD_POLIPHONY];
	/** Indicates the velocity number of playing note **/
	uint8_t playing_vel[MUDI_KEYBOARD_POLIPHONY];
	/** Stores the order in which the playing notes were pressed **/
	uint8_t playing_order[MUDI_KEYBOARD_POLIPHONY];

	uint16_t swing_ticks; //swing percentage * sequencer resolution
	uint16_t gate_ticks; //gate percentage * sequencer resolution
	uint16_t ticks_per_step;
	uint8_t gate_percentage;
	uint8_t swing_percentage;

	uint8_t sustain_active;
	mudi_play_stats_t stats;

	uint8_t tap_status;

#if defined(MUDI_USE_CHORD) && MUDI_USE_CHORD == TRUE
	mudi_chord_t chord;
#endif
} mudi_play_status_t;

#if defined(MUDI_USE_LCD) && MUDI_USE_LCD == TRUE
	#if defined(MUDI_USE_LCD_ILI9341) && MUDI_USE_LCD_ILI9341 == TRUE
	typedef struct {
	  SPIDriver     *spi;               /**< SPI driver used by ILI9341.*/
		ioline_t line_dcx;
		ioline_t line_reset;
		PWMDriver * bl_pwmDriver;
		uint8_t bl_pwmChannel;
	} mudi_lcd_config_f;
	#endif
#endif

typedef struct {
	mudi_debug_t debug;
	mudi_play_status_t mudi_play_status;
#if defined(MUDI_USE_DMX) && MUDI_USE_DMX == TRUE
	mudi_dmx_config_t dmx_config;
#endif
#if defined(MUDI_USE_LEDS) && MUDI_USE_LEDS == TRUE
	mudi_leds_config_t leds_config;
#endif
#if defined(MUDI_USE_FOOTSWITCH) && MUDI_USE_FOOTSWITCH == TRUE
	mudi_footswitch_config_t footswitch_config;
#endif
#if defined(MUDI_USE_MIDI_SERIAL) && MUDI_USE_MIDI_SERIAL == TRUE
	mudi_midi_serial_config_t midi_serial_config;
#endif
#if defined(MUDI_USE_KEYBED) && MUDI_USE_KEYBED == TRUE
	mudi_keybed_config_t keybed_config;
#endif
#if defined(MUDI_USE_STORAGE) && MUDI_USE_STORAGE == TRUE
	mudi_storage_config_t storage_config;
#endif
#if defined(MUDI_USE_CV) && MUDI_USE_CV == TRUE
	mudi_cv_config_t cv_config;
#endif
#if defined(MUDI_USE_TRANSPORT) && MUDI_USE_TRANSPORT == TRUE
	mudi_transport_config_t transport_config;
	mudi_transport_play_t transport_play;
#endif
#if defined(MUDI_USE_SEQUENCER) && MUDI_USE_SEQUENCER == TRUE
	mudi_sequencer_config_t sequencer_config;
#endif
#if defined(MUDI_USE_INTERRUPT_BUTTONS) && MUDI_USE_INTERRUPT_BUTTONS == TRUE
	mudi_int_buttons_config_t int_buttons_config;
#endif
#if defined(MUDI_USE_ROTARY_ENCODERS) && MUDI_USE_ROTARY_ENCODERS == TRUE
	mudi_rotary_encoders_config_t rotary_encoders_config;
#endif
	uint8_t out_midi_channel; //0-15
	uint8_t in_midi_channel; //0-15
	uint8_t midi_thru_enabled;
	int8_t transposition_in_midi_channel; //0-16 if(16) ---> use in_midi_channel

	int8_t note_octave_transpose;
	int8_t note_transpose;

	uint8_t machine_status;
	uint8_t recording;

#if defined(MUDI_USE_LCD) && MUDI_USE_LCD == TRUE
	#if defined(MUDI_USE_LCD_ILI9341) && MUDI_USE_LCD_ILI9341 == TRUE
	mudi_lcd_config_f lcd_config;
	#endif
#endif
} mudi_config_t;

#endif /* MUDI_MODULES_INCLUDE_MUDI_TYPES_H_ */
