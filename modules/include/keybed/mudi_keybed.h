/*
 * keyboard.h
 *
 *  Created on: 17/lug/2019
 *      Author: Administrator
 */

#ifndef MODULES_KEYBOARD_KEYBOARD_H_
#define MODULES_KEYBOARD_KEYBOARD_H_

#define	MUDI_KEYBOARD_KEYS_NUM	61
#define	MUDI_KEYBOARD_POLIPHONY	8

#define KEY_IDLE_STATE              0U
#define KEY_BRK_STATE               1U
#define KEY_MK_STATE                2U  //Key is in MK state - NOTE ON NOT sent
#define KEY_HOLD_STATE              3U

#define KEY_STROKE_MAX_TIME_US              400000U
#define KEY_STROKE_MIN_TIME_US              2500U
#define MIN_VELOCITY_VALUE                  01U
#define MAX_VELOCITY_VALUE                  127U

//VELOCITY CURVE
#define VELOCITY_ON_NOTE_OFF_VALUE  0x00

#define VELOCITY_CURVE_LINEAR		0U
#define VELOCITY_CURVE_LOG			1U
#define VELOCITY_CURVE_ANTILOG		2U

typedef struct {
  /** indicates the BRK, MK or BRK after MK state of each keyboard key **/
  uint8_t key_state[MUDI_KEYBOARD_KEYS_NUM];
  /** indicates the time in uS between BRK and MK (when in BRK state indicates the start time **/
  systime_t key_velocity[MUDI_KEYBOARD_KEYS_NUM];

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
  /** Indicates the velocity number of teh note playing **/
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
} mudi_keys_t;

void mudi_keybed_init(void);
void mudi_keybed_start(void);

#endif /* MODULES_KEYBOARD_KEYBOARD_H_ */
