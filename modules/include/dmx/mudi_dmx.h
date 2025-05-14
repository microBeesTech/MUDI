#ifndef MODULES_DMX_H_
#define MODULES_DMX_H_

#define DMX_CHANNELS 512

#define DMX_BAUDRATE        250000
#define DMX_BREAK_TIME_US   100
#define DMX_MAB_TIME_US     12

void mudi_dmx_init(void);
void mudi_dmx_start(void);

void mudi_dmx_set_channel(uint8_t is16Bit, uint16_t channel_num, uint16_t fine_channel_num, uint16_t channel_value);
void mudi_dmx_blackout(void);
uint16_t mudi_dmx_get_channelValue(uint8_t is16Bit, uint16_t channel_num, uint16_t fine_channel_num);

#endif /* MODULES_DMX_H_ */
