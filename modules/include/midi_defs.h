/*
 * midi_defs.h
 *
 *  Created on: 23/lug/2019
 *      Author: Administrator
 */

#ifndef MIDI_DEFS_H_
#define MIDI_DEFS_H_

// MidiDefs.h
// according to MIDI standard

// MIDI Status bytes
#define MUDI_MIDI_NOTE_OFF           0x80
#define MUDI_MIDI_NOTE_ON            0x90
#define MUDI_MIDI_POLY_PRESSURE      0xa0
#define MUDI_MIDI_CONTROL_CHANGE     0xb0
#define MUDI_MIDI_PROGRAM_CHANGE     0xc0
#define MUDI_MIDI_CHANNEL_PRESSURE   0xd0
#define MUDI_MIDI_PITCH_BEND         0xe0
#define MUDI_MIDI_SYSEX_START        0xf0
#define MUDI_MIDI_MTC                0xf1
#define MUDI_MIDI_SONG_POSITION      0xf2
#define MUDI_MIDI_SONG_SELECT        0xf3
#define MUDI_MIDI_TUNE_REQUEST       0xf6
#define MUDI_MIDI_SYSEX_END          0xf7
#define MUDI_MIDI_RESET              0xff // 0xff never used as reset in a MIDIMessage
#define MUDI_MIDI_META_EVENT         0xff // 0xff is for non MIDI messages

// MIDI Real Time Messages
#define MUDI_MIDI_TIMING_CLOCK       0xf8
#define MUDI_MIDI_MEASURE_END        0xf9 // proposed measure end byte
#define MUDI_MIDI_START              0xfa
#define MUDI_MIDI_CONTINUE           0xfb
#define MUDI_MIDI_STOP               0xfc
#define MUDI_MIDI_ACTIVE_SENSE       0xfe

// Controller Numbers
#define MUDI_MIDI_C_LSB              0x20 // add this to a non-switch controller to access the LSB.
#define MUDI_MIDI_C_GM_BANK          0x00 // general midi bank select
#define MUDI_MIDI_C_MODULATION       0x01 // modulation
#define MUDI_MIDI_C_BREATH           0x02 // breath controller
#define MUDI_MIDI_C_FOOT             0x04 // foot controller
#define MUDI_MIDI_C_PORTA_TIME       0x05 // portamento time
#define MUDI_MIDI_C_DATA_ENTRY       0x06 // data entry value
#define MUDI_MIDI_C_MAIN_VOLUME      0x07 // main volume control
#define MUDI_MIDI_C_BALANCE          0x08 // balance control
#define MUDI_MIDI_C_PAN              0x0a // panpot stereo control
#define MUDI_MIDI_C_EXPRESSION       0x0b // expression control
#define MUDI_MIDI_C_GENERAL_1        0x10 // general purpose controller 1
#define MUDI_MIDI_C_GENERAL_2        0x11 // general purpose controller 2
#define MUDI_MIDI_C_GENERAL_3        0x12 // general purpose controller 3
#define MUDI_MIDI_C_GENERAL_4        0x13 // general purpose controller 4
#define MUDI_MIDI_C_DAMPER           0x40 // hold pedal (sustain)
#define MUDI_MIDI_C_PORTA            0x41 // portamento switch
#define MUDI_MIDI_C_SOSTENUTO        0x42 // sostenuto switch
#define MUDI_MIDI_C_SOFT_PEDAL       0x43 // soft pedal
#define MUDI_MIDI_C_HOLD_2           0x45 // hold pedal 2
#define MUDI_MIDI_C_TIMBRE           0x4a // timbre
#define MUDI_MIDI_C_GENERAL_5        0x50 // general purpose controller 5
#define MUDI_MIDI_C_GENERAL_6        0x51 // general purpose controller 6
#define MUDI_MIDI_C_GENERAL_7        0x52 // general purpose controller 7
#define MUDI_MIDI_C_GENERAL_8        0x53 // general purpose controller 8
#define MUDI_MIDI_C_EFFECT_DEPTH     0x5b // external effects depth
#define MUDI_MIDI_C_TREMELO_DEPTH    0x5c // tremelo depth
#define MUDI_MIDI_C_CHORUS_DEPTH     0x5d // chorus depth
#define MUDI_MIDI_C_CELESTE_DEPTH    0x5e // celeste (detune) depth
#define MUDI_MIDI_C_PHASER_DEPTH     0x5f // phaser effect depth
#define MUDI_MIDI_C_DATA_INC         0x60 // increment data value
#define MUDI_MIDI_C_DATA_DEC         0x61 // decrement data value
#define MUDI_MIDI_C_NONRPN_LSB       0x62 // non registered parameter LSB
#define MUDI_MIDI_C_NONRPN_MSB       0x63 // non registered parameter MSB
#define MUDI_MIDI_C_RPN_LSB          0x64 // registered parameter LSB
#define MUDI_MIDI_C_RPN_MSB          0x65 // registered parameter MSB
#define MUDI_MIDI_C_RESET            0x79 // reset all controllers
#define MUDI_MIDI_C_LOCAL            0x7a // local control on/off
#define MUDI_MIDI_C_ALL_NOTES_OFF    0x7b // all notes off
#define MUDI_MIDI_C_OMNI_OFF         0x7c // omni off all notes off
#define MUDI_MIDI_C_OMNI_ON          0x7d // omni on all notes off
#define MUDI_MIDI_C_MONO             0x7e // mono on all notes off
#define MUDI_MIDI_C_POLY             0x7f // poly on all notes off

// MIDI Machine Control
#define MUDI_MIDI_MMC_STOP           0x01
#define MUDI_MIDI_MMC_PLAY           0x02
#define MUDI_MIDI_MMC_DEFERRED_PLAY  0x03
#define MUDI_MIDI_MMC_RECORD_STROBE  0x06
#define MUDI_MIDI_MMC_RECORD_EXIT    0x07
#define MUDI_MIDI_MMC_RECORD_PAUSE   0x08
#define MUDI_MIDI_MMC_PAUSE          0x09



#endif /* MIDI_DEFS_H_ */
