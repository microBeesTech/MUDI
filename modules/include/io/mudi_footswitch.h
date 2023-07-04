/*
 * mudi_footswitch.h
 *
 *  Created on: 4 lug 2023
 *      Author: carme
 */

#ifndef MODULES_INCLUDE_IO_MUDI_FOOTSWITCH_H_
#define MODULES_INCLUDE_IO_MUDI_FOOTSWITCH_H_

#define MUDI_FOOTSWITCH_OFF_VALUE_LOW					0U
#define MUDI_FOOTSWITCH_OFF_VALUE_HIGH				1U
#define MUDI_FOOTSWITCH_OFF_VALUE_AUTOSENSE		2U

void mudi_footswitch_init(void);
void mudi_footswitch_start(void);

#endif /* MODULES_INCLUDE_IO_MUDI_FOOTSWITCH_H_ */
