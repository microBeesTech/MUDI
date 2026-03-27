#ifndef MODULES_DMX_H_
#define MODULES_DMX_H_

#include <stdbool.h>

#ifndef DMX_CHANNELS
#define DMX_CHANNELS 512
#endif

#define DMX_BAUDRATE        250000
#define DMX_BREAK_TIME_US   100
#define DMX_MAB_TIME_US     12

#ifndef MUDI_DMX_NUM_UNIVERSES
#define MUDI_DMX_NUM_UNIVERSES 1
#endif

/* DMX TX */
void mudi_dmx_init(void);
void mudi_dmx_start(void);
void mudi_dmx_set_channel(uint8_t universe, uint8_t is16Bit, uint16_t channel_num, uint16_t fine_channel_num, uint16_t channel_value);
void mudi_dmx_blackout(void);
uint16_t mudi_dmx_get_channelValue(uint8_t universe, uint8_t is16Bit, uint16_t channel_num, uint16_t fine_channel_num);

/* DMX RX */
void mudi_dmx_rx_start(void);
uint8_t mudi_dmx_rx_get_channel(uint16_t channel);
const uint8_t* mudi_dmx_rx_get_buffer(void);
bool mudi_dmx_rx_is_active(void);

#endif /* MODULES_DMX_H_ */
