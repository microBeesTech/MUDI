/*
 * mudi_usb.h
 *
 *  Created on: 16/apr/2021
 *      Author: MarcoLetteri
 */

#ifndef MUDI_MODULES_INCLUDE_MUDI_USB_H_
#define MUDI_MODULES_INCLUDE_MUDI_USB_H_

#include "../midi/hal_midi_usb.h"

typedef struct {
	MidiUSBDriver* midiusbdriver;
	USBConfig* usbconfig;
	MidiUSBConfig* midiusbcfg;
} mudi_usb_config_t;

typedef union midi_pkt_s
{
    struct
    {
        uint8_t cin_cable;
        uint8_t b[3];
    };
    struct {
        union
        {
            struct {
                uint8_t type:4;
                uint8_t cable:4;
            };
            uint8_t type_cable;
        };
        union
        {
            struct
            {
                uint8_t chn:4;
                uint8_t event:4;
            };
            uint8_t chn_event;
        };
        uint8_t val1;
        uint8_t val2;
    };
} midi_pkt_t;

typedef struct midi_sysex_state_s {
  uint8_t buf[HAL_MIDI_USB_SYSEX_MAX_LEN];
  size_t len;
} midi_sysex_state_t;

void mudi_midi_usb_init(MidiUSBDriver *mdu, USBConfig* uc, MidiUSBConfig* muconf);
void mudi_midi_usb_start(void);
void mudi_midi_usb_stop(void);
void mudi_midi_usb_send(mudi_message_t*);

void mudi_midi_usb_MidiSend1(uint8_t port, uint8_t b0);
void mudi_midi_usb_MidiSend2(uint8_t port, uint8_t b0, uint8_t b1);
void mudi_midi_usb_MidiSend3(uint8_t port, uint8_t b0, uint8_t b1, uint8_t b2);

void mudi_midi_usb_receivePacket(const midi_pkt_t * pkt);

void mudi_midi_usb_send_sysexclusive(uint8_t port, uint8_t * sysdata, size_t len);
void mudi_midi_usb_send_id_sysexclusive(uint8_t port, uint8_t * sysdata, size_t len);

#endif /* MUDI_MODULES_INCLUDE_MUDI_USB_H_ */
