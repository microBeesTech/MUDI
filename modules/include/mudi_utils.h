/*
 * mudi_utils.h
 *
 *  Created on: 15/apr/2021
 *      Author: MarcoLetteri
 */

#ifndef MUDI_MODULES_INCLUDE_MUDI_UTILS_H_
#define MUDI_MODULES_INCLUDE_MUDI_UTILS_H_

uint8_t mudi_utils_get_midi_message_length(uint8_t status);

uint8_t mudi_utils_is_note_on_or_off(uint8_t status, uint8_t velocity);
uint8_t mudi_utils_is_note_on(uint8_t status, uint8_t velocity);
uint8_t mudi_utils_is_note_off(uint8_t status, uint8_t velocity);

uint8_t mudi_utils_is_channel_voice_or_mode_message(uint8_t status);
uint8_t mudi_utils_is_sysex_message(uint8_t status);

uint8_t mudi_utils_data_to_sysex(uint8_t *data, uint8_t *sysex, uint8_t len);
uint8_t mudi_utils_sysex_to_data(uint8_t *sysex, uint8_t *data, uint8_t len);

uint8_t mudi_utils_is_control_change_message(uint8_t status);
uint8_t mudi_utils_is_for_me(uint8_t status, uint8_t midi_channel);

systime_t mudi_utils_get_time_delta(systime_t start, systime_t end);

uint8_t mudi_utils_US2VelocityByte(time_usecs_t us_tm);

char * mudi_utils_number_to_char_array(int number);
uint8_t mudi_utils_is_sequencer_playing_in_transposition_mode(void);
uint8_t mudi_utils_is_arpeggiator_playing(void);

int mudi_utils_strtoba(const char* str, void* buf);
uint32_t mudi_utils_crc32(uint32_t crc, const void* buf, size_t len);

uint8_t mudi_utils_timediv_to_byte(float timediv);
float mudi_utils_byte_to_timediv(uint8_t byte);

void mudi_utils_analogToMidiPitchBend16Bit(uint16_t analogValue, uint8_t *lsb, uint8_t *msb);
void mudi_utils_analogToMidiPitchBend8Bit(uint8_t analogValue, uint8_t *lsb, uint8_t *msb);
void mudi_utils_analogToMidiPitchBend15Bit(uint16_t analogValue, uint8_t *lsb, uint8_t *msb);
void mudi_utils_analogToMidiPitchBend14Bit(uint16_t value14, uint8_t *lsb, uint8_t *msb);

#endif /* MUDI_MODULES_INCLUDE_MUDI_UTILS_H_ */
