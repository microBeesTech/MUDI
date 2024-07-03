#ifndef MODULES_DMX_H_
#define MODULES_DMX_H_

#if 0
#define	DMX_BREAK_LENGTH												24		// minimum 88us	(divide by 4us)
#define	DMX_MARK_AFTER_BREAK_LENGTH							6			// minimum 8us to 1 sec
#define	DMX_MARK_TIME_BETWEEN_SLOTS_LENGTH			1			// from 0 to 1 sec

#define DMX_STATE_SPACE_FOR_BREAK								0U
#define DMX_STATE_MARK_AFTER_BREAK							1U
#define DMX_STATE_DATA_CHANNEL									2U
#define DMX_STATE_STOP_BIT											3U
#define DMX_STATE_MARK_BETWEEN_SLOTS						4U
#define DMX_STATE_MARK_BEFORE_BREAK							5U


void mudi_dmx_init(void);
void mudi_dmx_start(void);

void mudi_dmx_set_channel(uint16_t channel_num, uint8_t channel_value);
void mudi_dmx_blackout(void);
#endif

#endif /* MODULES_DMX_H_ */
