/*
 * mudi_engine.h
 *
 *  Created on: 15/apr/2021
 *      Author: MarcoLetteri
 */

#ifndef MUDI_MODULES_INCLUDE_MUDI_ENGINE_H_
#define MUDI_MODULES_INCLUDE_MUDI_ENGINE_H_

#define NOT_PRESENT							0U
#define PRESENT								1U
#define ON_HOLD								2U

typedef struct {
	uint8_t status;
	uint8_t data1;
	uint8_t data2;
} midi_message_t;

typedef struct {
	uint8_t sender;
	uint8_t messageCode;
	uint8_t msg_data[MUDI_MAX_SYSEX_DATA_LENGTH];
	uint16_t msg_len;
} mudi_message_t;

typedef struct {
	/** Indicates the notes that are currently playing (also hold and transposed notes) **/
	uint8_t playing_notes[MUDI_KEYBOARD_POLIPHONY];
	/** Indicates the note offset to use in case of transpose change between note ON/OFF **/
	int8_t playing_notes_offset[MUDI_KEYBOARD_POLIPHONY];
	/** Stores the status of the playing note (pressed, hold) **/
	uint8_t playing_notes_status[MUDI_KEYBOARD_POLIPHONY];
	/** Stores the source of the playing note (slim keyboard, MIDI or USB, SEQ/ARP ecc...) **/
	uint8_t playing_notes_source[MUDI_KEYBOARD_POLIPHONY];
	/** Stores the MIDI status of the note **/
	uint8_t playing_notes_midi_status[MUDI_KEYBOARD_POLIPHONY];
	/** Indicates the velocity number of playing note **/
	uint8_t playing_vel[MUDI_KEYBOARD_POLIPHONY];
	/** Stores the order in which the playing notes were pressed **/
	uint8_t playing_order[MUDI_KEYBOARD_POLIPHONY];

	//count how many notes are currently simoultaneously in NOTE ON status (for CV mainly)
	uint8_t active_notes_count;
	//count how many notes are currently simoultaneously playing (max 32)... also the Held ones
	uint8_t playing_notes_count;
	//count how many keys are pressed
	uint8_t pressed_keys_count;

	//indicates the lowest note currently playing
	uint8_t lowest_note;
	//indicates the highest note currently playing
	uint8_t highest_note;
	//indicates the highest note currently pressed on slim keyboard
	uint8_t highest_pressed_note;
	//indicates the last note played
	uint8_t last_note;
} mudi_play_status_t;

void mudi_engine_init(void (*ptr)(mudi_message_t*), mudi_config_t* config);
void mudi_engine_start(void);

void mudi_engine_send_message(mudi_message_t *mm, uint8_t interruptContext);

void mudi_engine_play_clean_on_hold_notes(void);
uint8_t mudi_engine_play_contains(uint8_t note, uint8_t velocity, uint8_t source);

#endif /* MUDI_MODULES_INCLUDE_MUDI_ENGINE_H_ */
