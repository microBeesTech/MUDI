/*
 * mudi_engine.h
 *
 *  Created on: 15/apr/2021
 *      Author: MarcoLetteri
 */

#ifndef MUDI_MODULES_INCLUDE_MUDI_ENGINE_H_
#define MUDI_MODULES_INCLUDE_MUDI_ENGINE_H_

#define ME_MODE_KEYBOARD								0U
#define ME_MODE_SEQUENCER								1U
#define ME_MODE_ARPEGGIATOR							2U

#define ME_KEYBED_FUNCTION_PLAY_NOTES		0U
#define ME_KEYBED_FUNCTION_TRANSPOSE		1U
#define ME_KEYBED_FUNCTION_RECORD				2U

//#define ME_NOTE_NOT_DRIVES_CV						0U
//#define ME_NOTE_DRIVES_CV								1U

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
	systime_t time;
} mudi_message_t;


void mudi_engine_init(void (*ptr)(mudi_message_t*), mudi_config_t* config, void (*sysex_ptr)(uint8_t*, size_t));
void mudi_engine_start(uint8_t startUSB);
void mudi_engine_send_message(mudi_message_t *mm, uint8_t interruptContext);
void mudi_engine_parse_sysex(uint8_t* msg, size_t size);


void mudi_engine_play_clean_on_hold_notes(void);
uint8_t mudi_engine_play_contains(uint8_t note, uint8_t velocity, uint8_t source);
uint8_t mudi_engine_get_midi_ch_for_source(uint8_t sourceID);
void mudi_engine_hold_notes(void);
void mudi_engine_change_transposition(int8_t delta);
void mudi_engine_play_process_keybed_event(mudi_message_t *mm);
void mudi_engine_drive_cv(mudi_message_t *mm);

void mudi_engine_change_status(uint8_t newStatus);
void mudi_engine_ignore_keybed(uint8_t shouldIgnore);

#endif /* MUDI_MODULES_INCLUDE_MUDI_ENGINE_H_ */
