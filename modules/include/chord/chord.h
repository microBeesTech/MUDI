/*
 * chord.h
 *
 *  Created on: 28/ott/2019
 *      Author: Administrator
 */

#ifndef MODULES_CHORD_CHORD_H_
#define MODULES_CHORD_CHORD_H_

void mudi_chord_add_note(uint8_t note, uint8_t reset);
void mudi_chord_play(uint8_t, uint8_t);
void mudi_chord_stop(uint8_t);

void mudi_chord_set_midi_channel(uint8_t midi_ch);
void mudi_chord_enable(uint8_t shouldBeEnabled);
uint8_t mudi_chord_is_enabled(void);

#endif /* MODULES_CHORD_CHORD_H_ */
