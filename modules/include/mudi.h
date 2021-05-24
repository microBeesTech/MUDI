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
#include "mudi_transport.h"
#include "mudi_leds.h"

#if MUDI_USE_DAC
#include "mudi_dac.h"
#endif

#include "mudi_midi_serial.h"
#include "mudi_usb.h"
#include "hal_midi_usb.h"

#endif /* MUDI_MODULES_INCLUDE_MUDI_H_ */
