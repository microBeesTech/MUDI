/*
 * mudi.h
 *
 *  Created on: 15/apr/2021
 *      Author: MarcoLetteri
 */

#ifndef MUDI_MODULES_INCLUDE_MUDI_H_
#define MUDI_MODULES_INCLUDE_MUDI_H_

#include <string.h>
#include <math.h>
#include <stdlib.h>

#include "ch.h"
#include "hal.h"
#include "mudiconf.h"

#include "midi_defs.h"
#include "mudi_constants.h"
#include "mudi_types.h"
#include "mudi_utils.h"
#include "mudi_test.h"
#include "mudi_api.h"

#include "mudi_engine.h"

#if defined(MUDI_USE_TRANSPORT) && MUDI_USE_TRANSPORT == TRUE
#include "mudi_transport.h"
#endif

#if defined(MUDI_USE_LEDS) && MUDI_USE_LEDS == TRUE
#include "mudi_leds.h"
#endif

#if defined(MUDI_USE_KEYBOARD) && MUDI_USE_KEYBOARD == TRUE
#include "mudi_keyboard.h"
#endif

#if defined(MUDI_USE_DAC) && MUDI_USE_DAC == TRUE
#include "mudi_dac.h"
#endif

#if defined(MUDI_USE_MIDI_SERIAL) && MUDI_USE_MIDI_SERIAL == TRUE
#include "mudi_midi_serial.h"
#endif

#if defined(MUDI_USE_MIDI_USB) && MUDI_USE_MIDI_USB == TRUE
#include "mudi_usb.h"
#include "hal_midi_usb.h"
#endif

#endif /* MUDI_MODULES_INCLUDE_MUDI_H_ */
