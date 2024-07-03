/*
 * ili9341.h
 *
 *  Created on: 29 mag 2024
 *      Author: carme
 */
#ifndef MODULES_LCD_ILI9341_ILI9341_H_
#define MODULES_LCD_ILI9341_ILI9341_H_

#define ILI9341_TFTWIDTH 		240  ///< ILI9341 max TFT width
#define ILI9341_TFTHEIGHT 	320 ///< ILI9341 max TFT height


// Color definitions
#define ILI9341_BLACK 			0x0000       ///<   0,   0,   0
#define ILI9341_NAVY 				0x000F        ///<   0,   0, 123
#define ILI9341_DARKGREEN 	0x03E0   ///<   0, 125,   0
#define ILI9341_DARKCYAN 		0x03EF    ///<   0, 125, 123
#define ILI9341_MAROON 			0x7800      ///< 123,   0,   0
#define ILI9341_PURPLE 			0x780F      ///< 123,   0, 123
#define ILI9341_OLIVE 			0x7BE0       ///< 123, 125,   0
#define ILI9341_LIGHTGREY 	0xC618   ///< 198, 195, 198
#define ILI9341_DARKGREY 		0x7BEF    ///< 123, 125, 123
#define ILI9341_BLUE 				0x001F        ///<   0,   0, 255
#define ILI9341_GREEN 			0x07E0       ///<   0, 255,   0
#define ILI9341_CYAN 				0x07FF        ///<   0, 255, 255
#define ILI9341_RED 				0xF800         ///< 255,   0,   0
#define ILI9341_MAGENTA 		0xF81F     ///< 255,   0, 255
#define ILI9341_YELLOW 			0xFFE0      ///< 255, 255,   0
#define ILI9341_WHITE 			0xFFFF       ///< 255, 255, 255
#define ILI9341_ORANGE 			0xFD20      ///< 255, 165,   0
#define ILI9341_GREENYELLOW 0xAFE5 ///< 173, 255,  41
#define ILI9341_PINK 				0xFC18        ///< 255, 130, 198


void lcd_Init(SPIDriver *spi, ioportid_t dcx_port, uint16_t dcx_pad, ioportid_t rst_port, uint16_t rst_pad);
void lcd_Start(void);

void lcd_setRotation(uint8_t r);
void lcd_invertDisplay(bool i);
void lcd_scrollTo(uint16_t y);
void lcd_setScrollMargins(uint16_t top, uint16_t bottom);
void lcd_setAddrWindow(uint16_t x, uint16_t y, uint16_t w, uint16_t h);
uint8_t lcd_readcommand8(uint8_t reg, uint8_t index);

//*********** GFX functions ********************
void drawPixel(int16_t x, int16_t y, uint16_t color);

#endif /* MODULES_LCD_ILI9341_ILI9341_H_ */
