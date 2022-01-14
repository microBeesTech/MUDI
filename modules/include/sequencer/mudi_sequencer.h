/*
 * sequencer.h
 *
 *  Created on: 14/gen/2022
 *      Author: MarcoLetteri
 */

#ifndef MODULES_INCLUDE_SEQUENCER_MUDI_SEQUENCER_H_
#define MODULES_INCLUDE_SEQUENCER_MUDI_SEQUENCER_H_

#define NEXT_SEQ_INSTANT_CONTINUE		0U
#define NEXT_SEQ_END					1U
#define NEXT_SEQ_INSTANT_RESET			2U

#define SEQ_NOTE_UNDEFINED                  0U
#define SEQ_NOTE_TIE                        1U
#define SEQ_NOTE_LEGATO                     2U
#define SEQ_NOTE_NORMAL                     3U
#define SEQ_NOTE_TIE_START                  4U
#define SEQ_NOTE_TIE_CONTINUE               5U
#define SEQ_NOTE_TIE_END                    6U

#define SEQ_TIE_MODE_NEXT                   0U
#define SEQ_TIE_MODE_PREVIOUS               1U

void mudi_sequencer_tick(uint16_t tick_number);

void mudi_sequencer_play_next_step_notes(void);
void mudi_sequencer_send_step_note_off(void);

#endif /* MODULES_INCLUDE_SEQUENCER_MUDI_SEQUENCER_H_ */
