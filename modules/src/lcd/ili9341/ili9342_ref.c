/*
 * ili9341.c
 *
 *  Created on: 29 mag 2024
 *      Author: carme
 */

#ifndef MODULES_LCD_ILI9341_ILI9341_C_
#define MODULES_LCD_ILI9341_ILI9341_C_

#include "mudi.h"
#include "lld/ili9341_lld.h"

extern mudi_config_t *config_ptr;

#define MADCTL_MY 		0x80  ///< Bottom to top
#define MADCTL_MX 		0x40  ///< Right to left
#define MADCTL_MV 		0x20  ///< Reverse Mode
#define MADCTL_ML 		0x10  ///< LCD refresh Bottom to top
#define MADCTL_RGB 		0x00 ///< Red-Green-Blue pixel order
#define MADCTL_BGR 		0x08 ///< Blue-Green-Red pixel order
#define MADCTL_MH 		0x04  ///< LCD refresh right to left

#ifndef _swap_int16_t
#define _swap_int16_t(a, b)                                                    \
  {                                                                            \
    int16_t t = a;                                                             \
    a = b;                                                                     \
    b = t;                                                                     \
  }
#endif

static ILI9341Config ili9341Config;

static ILI9341Driver iliDriverConfig = {
   .state = ILI9341_UNINIT,
	 .config = NULL
};

uint16_t _width, _height;
uint8_t rotation;

//***************************************
static const uint8_t initcmd[] = {
  0xEF, 3, 0x03, 0x80, 0x02,
  0xCF, 3, 0x00, 0xC1, 0x30,
  0xED, 4, 0x64, 0x03, 0x12, 0x81,
  0xE8, 3, 0x85, 0x00, 0x78,
  0xCB, 5, 0x39, 0x2C, 0x00, 0x34, 0x02,
  0xF7, 1, 0x20,
  0xEA, 2, 0x00, 0x00,
	ILI9341_SET_POWER_CTL_1, 1, 0x23,             									// Power control VRH[5:0]
	ILI9341_SET_POWER_CTL_2, 1, 0x10,             									// Power control SAP[2:0];BT[3:0]
	ILI9341_SET_VCOM_CTL_1, 2, 0x3e, 0x28,       										// VCM control
	ILI9341_SET_VCOM_CTL_2, 1, 0x86,             										// VCM control2
	ILI9341_SET_MEM_ACS_CTL, 1, 0x48,             									// Memory Access Control
	ILI9341_SET_VSCROLL_ADDR, 1, 0x00,            									// Vertical scroll zero
	ILI9341_SET_PIX_FMT, 1, 0x55,
	ILI9341_SET_FRAME_CTL_NORMAL, 2, 0x00, 0x18,
	ILI9341_SET_FUNCTION_CTL, 3, 0x08, 0x82, 0x27, 									// Display Function Control
  0xF2, 1, 0x00,                         													// 3Gamma Function Disable
	ILI9341_SET_GAMMA, 1, 0x01,             												// Gamma curve selected
	ILI9341_SET_PGAMMA, 15, 0x0F, 0x31, 0x2B, 0x0C, 0x0E, 0x08, 		// Set Gamma
    0x4E, 0xF1, 0x37, 0x07, 0x10, 0x03, 0x0E, 0x09, 0x00,
		ILI9341_SET_NGAMMA, 15, 0x00, 0x0E, 0x14, 0x03, 0x11, 0x07, 	// Set Gamma
    0x31, 0xC1, 0x48, 0x08, 0x0F, 0x0C, 0x31, 0x36, 0x0F,
	ILI9341_CMD_SLEEP_OFF  , 0x80,                									// Exit Sleep
	ILI9341_CMD_DISPLAY_ON , 0x80,                									// Display on
  0x00                                   													// End of list
};
//***************************************

//************** FUNCTION PROTOTYPES ****************
uint8_t _readcommand8(uint8_t commandByte);
void SPI_WRITE16(uint16_t data);
void drawPixel(int16_t x, int16_t y, uint16_t color);
void lcd_setAddrWindow(uint16_t x1, uint16_t y1, uint16_t w, uint16_t h);
void _writeCommand(uint8_t commandByte);
//***************************************************

void lcd_Init() {

	ili9341Config.dcx_line = config_ptr->lcd_config.line_dcx;
	ili9341Config.spi = config_ptr->lcd_config.spi;

	ili9341Config.rst_line = config_ptr->lcd_config.line_reset;

	palSetLineMode(ili9341Config.rst_line, PAL_MODE_OUTPUT_PUSHPULL);

	ili9341ObjectInit(&iliDriverConfig);
}

void lcd_Start() {
	ili9341Start(&iliDriverConfig, &ili9341Config);

	//Reset device
#if (ILI9341_USE_HARDWARE_RESET == TRUE)
	palClearLine(ili9341Config.rst_line);
	chThdSleepMilliseconds(10);
	palSetLine(ili9341Config.rst_line);
#else
	ili9341Select(&iliDriverConfig);
	ili9341WriteCommand(&iliDriverConfig, ILI9341_SWRESET);
	ili9341Unselect(&iliDriverConfig);
	_sendCommand(ILI9341_SWRESET, NULL, 0); // Engage software reset
#endif

	chThdSleepMilliseconds(150);

	uint8_t cmd, x, numArgs;
	const uint8_t *addr = initcmd;
	while ((cmd = *(addr++)) > 0) {
		x = *(addr++);
		numArgs = x & 0x7F;

		ili9341Select(&iliDriverConfig);
		ili9341WriteChunk(&iliDriverConfig, addr, numArgs);
		_sendCommand(cmd, addr, numArgs);
		ili9341Unselect(&iliDriverConfig);
		addr += numArgs;
		if (x & 0x80)
			chThdSleepMilliseconds(150);
	}

	_width = ILI9341_TFTWIDTH;
  _height = ILI9341_TFTHEIGHT;

	chThdSleepMilliseconds(200);

/*	uint8_t rx = lcd_readcommand8(ILI9341_GET_PWR_MODE, 0);
	//Serial.print("Display Power Mode: 0x"); Serial.println(x, HEX);
	rx = lcd_readcommand8(ILI9341_GET_MADCTL, 0);
	//Serial.print("MADCTL Mode: 0x"); Serial.println(x, HEX);
	rx = lcd_readcommand8(ILI9341_GET_PIX_FMT, 0);
	//Serial.print("Pixel Format: 0x"); Serial.println(x, HEX);
	rx = lcd_readcommand8(ILI9341_GET_IMG_FMT, 0);
	//Serial.print("Image Format: 0x"); Serial.println(x, HEX);
	rx = lcd_readcommand8(ILI9341_GET_SELF_DIAG, 0);
	//Serial.print("Self Diagnostic: 0x"); Serial.println(x, HEX);
*/

	uint8_t id[4];
	uint32_t result;

	_writeCommand(ILI9341_GET_ID_INFO); // Read Display ID command
  // Read 4 bytes of data
	ili9341ReadChunk(&iliDriverConfig, id, 4);

	// Combine the ID bytes into a single 32-bit result
	result = (id[0] << 24) | (id[1] << 16) | (id[2] << 8) | id[3];

	uint8_t y = 0;
}

/**************************************************************************/
/*!
    @brief   Set origin of (0,0) and orientation of TFT display
    @param   m  The index for rotation, from 0-3 inclusive
*/
/**************************************************************************/
void lcd_setRotation(uint8_t m) {
  rotation = m % 4; // can't be higher than 3
  switch (rotation) {
  case 0:
    m = (MADCTL_MX | MADCTL_BGR);
    _width = ILI9341_TFTWIDTH;
    _height = ILI9341_TFTHEIGHT;
    break;
  case 1:
    m = (MADCTL_MV | MADCTL_BGR);
    _width = ILI9341_TFTHEIGHT;
    _height = ILI9341_TFTWIDTH;
    break;
  case 2:
    m = (MADCTL_MY | MADCTL_BGR);
    _width = ILI9341_TFTWIDTH;
    _height = ILI9341_TFTHEIGHT;
    break;
  case 3:
    m = (MADCTL_MX | MADCTL_MY | MADCTL_MV | MADCTL_BGR);
    _width = ILI9341_TFTHEIGHT;
    _height = ILI9341_TFTWIDTH;
    break;
  }

  //ili9341WriteCommand(&iliDriverConfig, ILI9341_SET_MEM_ACS_CTL, &m, 1);
}

/**************************************************************************/
/*!
    @brief   Enable/Disable display color inversion
    @param   invert True to invert, False to have normal color
*/
/**************************************************************************/
void lcd_invertDisplay(bool invert) {
  _sendCommand(invert ? ILI9341_CMD_INVERT_ON : ILI9341_CMD_INVERT_OFF, NULL, 0);
}

/**************************************************************************/
/*!
    @brief   Scroll display memory
    @param   y How many pixels to scroll display by
*/
/**************************************************************************/
void lcd_scrollTo(uint16_t y) {
  uint8_t data[2];
  data[0] = y >> 8;
  data[1] = y & 0xff;
  _sendCommand(ILI9341_SET_VSCROLL_ADDR, (uint8_t *)data, 2);
}

/**************************************************************************/
/*!
    @brief   Set the height of the Top and Bottom Scroll Margins
    @param   top The height of the Top scroll margin
    @param   bottom The height of the Bottom scroll margin
 */
/**************************************************************************/
void lcd_setScrollMargins(uint16_t top, uint16_t bottom) {
  // TFA+VSA+BFA must equal 320
  if (top + bottom <= ILI9341_TFTHEIGHT) {
    uint16_t middle = ILI9341_TFTHEIGHT - (top + bottom);
    uint8_t data[6];
    data[0] = top >> 8;
    data[1] = top & 0xff;
    data[2] = middle >> 8;
    data[3] = middle & 0xff;
    data[4] = bottom >> 8;
    data[5] = bottom & 0xff;
    _sendCommand(ILI9341_SET_VSCROLL, (uint8_t *)data, 6);
  }
}

/**************************************************************************/
/*!
    @brief   Set the "address window" - the rectangle we will write to RAM with
   the next chunk of      SPI data writes. The ILI9341 will automatically wrap
   the data as each row is filled
    @param   x1  TFT memory 'x' origin
    @param   y1  TFT memory 'y' origin
    @param   w   Width of rectangle
    @param   h   Height of rectangle
*/
/**************************************************************************/
void lcd_setAddrWindow(uint16_t x1, uint16_t y1, uint16_t w,
                                     uint16_t h) {
  static uint16_t old_x1 = 0xffff, old_x2 = 0xffff;
  static uint16_t old_y1 = 0xffff, old_y2 = 0xffff;

  uint16_t x2 = (x1 + w - 1), y2 = (y1 + h - 1);
  if (x1 != old_x1 || x2 != old_x2) {
  	ili9341WriteCommand(&iliDriverConfig, ILI9341_SET_COL_ADDR); // Column address set
    SPI_WRITE16(x1);
    SPI_WRITE16(x2);
    old_x1 = x1;
    old_x2 = x2;
  }
  if (y1 != old_y1 || y2 != old_y2) {
  	ili9341WriteCommand(&iliDriverConfig, ILI9341_SET_PAGE_ADDR); // Row address set
    SPI_WRITE16(y1);
    SPI_WRITE16(y2);
    old_y1 = y1;
    old_y2 = y2;
  }
  ili9341WriteCommand(&iliDriverConfig, ILI9341_SET_MEM); // Write to RAM
}

void drawChar(uint16_t x, uint16_t y, char c, uint16_t color, uint16_t bg) {
	uint8_t line;
	if ((x >= _width) || (y >= _height) || ((x + 5 - 1) >= _width) || ((y + 7 - 1) >= _height)) return;
	for (int8_t i = 0; i < 6; i++) {
			if (i == 5)
					line = 0x0;
			else
					line = font5x7[(c - ' ') * 5 + i];
			for (int8_t j = 0; j < 8; j++) {
					if (line & 0x1)
							drawPixel(x + i, y + j, color);
					else
							drawPixel(x + i, y + j, bg);
					line >>= 1;
			}
	}
}

void writeString(uint16_t x, uint16_t y, const char* str, uint16_t color, uint16_t bg) {
	 while (*str) {
			if (x + 6 >= 240) {
					x = 0;    // Reset x to start
					y += 8;   // Move to next line
					if (y + 8 >= 320) {
							y = 0; // Reset y to top
					}
			}
			drawChar(x, y, *str++, color, bg);
			x += 6; // Move to next char position
	}
}

void drawPixel(int16_t x, int16_t y, uint16_t color) {
  // Clip first...
  if ((x >= 0) && (x < _width) && (y >= 0) && (y < _height)) {
    // THEN set up transaction (if needed) and draw...

  	lcd_setAddrWindow(x, y, 1, 1);
  	SPI_WRITE16(color);
  }
}

/**************************************************************************/
/*!
    @brief  Read 8 bits of data from ILI9341 configuration memory. NOT from RAM!
            This is highly undocumented/supported, it's really a hack but kinda
   works?
    @param    commandByte  The command register to read data from
    @param    index  The byte index into the command to read from
    @return   Unsigned 8-bit data read from ILI9341 register
 */
/**************************************************************************/
uint8_t lcd_readcommand8(uint8_t commandByte, uint8_t index) {
  uint8_t data = 0x10 + index;
  _sendCommand(0xD9, &data, 1); // Set Index Register

  return _readcommand8(commandByte);
}

void _sendCommand(uint8_t commandByte, uint8_t *dataBytes, uint8_t numDataBytes) {

	_writeCommand(commandByte);

	if(numDataBytes > 0) {
		// Write data
		palClearLine(LINE_LCD_CS);
		spiSend(ili9341Config.spi, numDataBytes, dataBytes);
		palSetLine(LINE_LCD_CS);
	}
}

void _writeCommand(uint8_t commandByte) {
	// Set Command mode
	palClearLine(ili9341Config.dcx_line);
	palClearLine(LINE_LCD_CS);

	// Send the command byte
	uint8_t commandArray[1];
	commandArray[0] = commandByte;
	spiSend(ili9341Config.spi, 1, &commandArray[0]);

	// Exit Command mode
	palSetLine(ili9341Config.dcx_line);
	palSetLine(LINE_LCD_CS);
}

uint8_t _readcommand8(uint8_t commandByte) {
  uint8_t result = 0;

	_writeCommand(commandByte);

	// Read data
	uint8_t rxbuf[1];
	palClearLine(LINE_LCD_CS);
	spiReceive(ili9341Config.spi, 1, rxbuf);
	palSetLine(LINE_LCD_CS);
  return result;
}

void SPI_WRITE16(uint16_t data) {
	uint8_t txBuf[2];
	txBuf[0] = data >> 8;
	txBuf[1] = data & 0x0F;

	palClearLine(LINE_LCD_CS);
	spiSend(ili9341Config.spi, 2, txBuf);
	palSetLine(LINE_LCD_CS);
}

#endif /* MODULES_LCD_ILI9341_ILI9341_C_ */
