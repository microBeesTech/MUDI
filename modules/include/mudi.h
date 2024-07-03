/*
 * mudi.h
 *
 *  Created on: 15/apr/2021
 *      Author: MarcoLetteri
 */

#ifndef MUDI_MODULES_INCLUDE_MUDI_H_
#define MUDI_MODULES_INCLUDE_MUDI_H_

#include <string.h>
#include <stdlib.h>
#include <math.h>

#include "ch.h"
#include "hal.h"
#include "mudiconf.h"

#include "midi_defs.h"
#include "mudi_constants.h"
#include "mudi_types.h"
#include "mudi_utils.h"
#include "mudi_test.h"
#include "speck/mudi_speck.h"

#include "mudi_engine.h"

#if defined(MUDI_USE_TRANSPORT) && MUDI_USE_TRANSPORT == TRUE
#include "mudi_transport.h"
#endif

#if defined(MUDI_USE_STORAGE) && MUDI_USE_STORAGE == TRUE
#if defined(MUDI_STORAGE_USE_24C256) && MUDI_STORAGE_USE_24C256 == TRUE
#include "storage/mudi_eeprom_i2c_24C256.h"
#endif
#endif

#if defined(MUDI_USE_LEDS) && MUDI_USE_LEDS == TRUE
#if defined(MUDI_LEDS_USE_SHIFT) && MUDI_LEDS_USE_SHIFT == TRUE
#include "leds/mudi_leds_shift.h"
#endif
#if defined(MUDI_LEDS_USE_I2C) && MUDI_LEDS_USE_I2C == TRUE
#include "leds/mudi_leds_i2c.h"
#endif
#if defined(MUDI_LEDS_USE_WS2812B) && MUDI_LEDS_USE_WS2812B == TRUE
#include "leds/mudi_leds_ws2812b.h"
#endif
#endif

#if defined(MUDI_USE_KEYBED) && MUDI_USE_KEYBED == TRUE
#include "keybed/mudi_keybed.h"
#endif

#if defined(MUDI_USE_DAC) && MUDI_USE_DAC == TRUE
#include "dac/mudi_dac.h"
#endif

#if defined(MUDI_USE_MIDI_SERIAL) && MUDI_USE_MIDI_SERIAL == TRUE
#include "midi/mudi_midi_serial.h"
#endif

#if defined(MUDI_USE_MIDI_USB) && MUDI_USE_MIDI_USB == TRUE
#include "usb/mudi_usb.h"
#include "midi/hal_midi_usb.h"
#endif

#if defined(MUDI_USE_CV) && MUDI_USE_CV == TRUE
#include "cv/mudi_cv.h"
#endif

#if defined(MUDI_USE_SEQUENCER) && MUDI_USE_SEQUENCER == TRUE
#include "sequencer/mudi_sequencer.h"
#endif

#if defined(MUDI_USE_FOOTSWITCH) && MUDI_USE_FOOTSWITCH == TRUE
#include "io/mudi_footswitch.h"
#endif

#if defined(MUDI_USE_INTERRUPT_BUTTONS) && MUDI_USE_INTERRUPT_BUTTONS == TRUE
#include "io/mudi_interrupt_buttons.h"
#endif

#if defined(MUDI_USE_ROTARY_ENCODERS) && MUDI_USE_ROTARY_ENCODERS == TRUE
#include "io/mudi_rotary_encoders.h"
#endif

#if defined(MUDI_USE_ARPEGGIATOR) && MUDI_USE_ARPEGGIATOR == TRUE
#include "arpeggiator/arpeggiator.h"
#endif

#if defined(MUDI_USE_CHORD) && MUDI_USE_CHORD == TRUE
#include "chord/chord.h"
#endif

#if defined(MUDI_USE_LCD) && MUDI_USE_LCD == TRUE
	#if defined(MUDI_USE_LCD_ILI9341) && MUDI_USE_LCD_ILI9341 == TRUE
		#include "lcd/ili9341/ili9341.h"
	#endif
#endif

#if defined(MUDI_USE_DMX) && MUDI_USE_DMX == TRUE
#include "dmx/mudi_dmx.h"
#endif

#endif /* MUDI_MODULES_INCLUDE_MUDI_H_ */
