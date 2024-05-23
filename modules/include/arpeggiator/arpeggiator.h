/*
 * seq_arp.h
 *
 *  Created on: 26/ott/2019
 *      Author: Administrator
 */

#ifndef MODULES_ARPEGGIATOR_H_
#define MODULES_ARPEGGIATOR_H_

//SEQUENCER/ARPEGGIATOR/RATE
#define ARP_PATTERN_UP     									0U
#define ARP_PATTERN_DOWN             				1U
#define ARP_PATTERN_EXCL             				2U
#define ARP_PATTERN_UP_2             				3U
#define ARP_PATTERN_DOWN_2          				4U
#define ARP_PATTERN_EXCL_2          				5U
#define ARP_PATTERN_ORDER             			6U
#define ARP_PATTERN_RAND             				7U
#define ARP_PATTERN_INCL             				8U

void mudi_arp_init(float time_division);
void mudi_arp_manage_tick_message(uint8_t);
void mudi_arp_reset(void);
void mudi_arp_sustain_notes(void);
void mudi_arp_set_transposition(int8_t);
void mudi_arp_set_midi_channel(uint8_t midi_ch);
void mudi_arp_set_pattern(uint8_t pattern_num);
void mudi_arp_set_octave(uint8_t oct_num);

#endif /* MODULES_ARPEGGIATOR_H_ */
