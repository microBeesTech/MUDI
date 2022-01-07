/*
 * keyboard.h
 *
 *  Created on: 17/lug/2019
 *      Author: Administrator
 */

#ifndef MODULES_KEYBOARD_KEYBOARD_H_
#define MODULES_KEYBOARD_KEYBOARD_H_

#define KEY_IDLE_STATE              0U
#define KEY_BRK_STATE               1U
#define KEY_MK_STATE                2U  //Key is in MK state - NOTE ON NOT sent
#define KEY_HOLD_STATE              3U

#define KEY_STROKE_MAX_TIME_US              400000U
#define KEY_STROKE_MIN_TIME_US              2500U
#define MIN_VELOCITY_VALUE                  01U
#define MAX_VELOCITY_VALUE                  127U

//VELOCITY CURVE
#define VELOCITY_CURVE_LINEAR		0U
#define VELOCITY_CURVE_LOG			1U
#define VELOCITY_CURVE_ANTILOG		2U

typedef struct {
	/** indicates the BRK, MK or BRK after MK state of each keyboard key **/
	uint8_t key_state[MUDI_KEYBOARD_KEYS_NUM];
	/** indicates the time in uS between BRK and MK (when in BRK state indicates the start time **/
	systime_t key_time[MUDI_KEYBOARD_POLIPHONY];
} mudi_keybed_t;

void mudi_keybed_init(void);
void mudi_keybed_start(void);

#endif /* MODULES_KEYBOARD_KEYBOARD_H_ */
