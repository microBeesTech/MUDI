/*
 * ili9341.c
 *
 *  Created on: 29 mag 2024
 *      Author: carme
 */

#ifndef MODULES_LCD_ILI9341_ILI9341_C_
#define MODULES_LCD_ILI9341_ILI9341_C_

#include "mudi.h"

extern mudi_config_t *config_ptr;

uint16_t _width, _height;
uint8_t rotation;


void ili9341_init() {
	//Reset device
	palClearLine(config_ptr->lcd_config.line_reset);
	chThdSleepMilliseconds(10);
	palSetLine(config_ptr->lcd_config.line_reset);

	chThdSleepMilliseconds(150);

	// Send initialization commands to the display
	ili9341_lld_write_cmd(0x01); // Software Reset
	chThdSleepMilliseconds(150);

	ili9341_lld_write_cmd(0x28); // Display Off
	ili9341_lld_write_cmd(0xCF);
	ili9341_lld_write_data(0x00);
	ili9341_lld_write_data(0xC1);
	ili9341_lld_write_data(0x30);

	ili9341_lld_write_cmd(0xED);
	ili9341_lld_write_data(0x64);
	ili9341_lld_write_data(0x03);
	ili9341_lld_write_data(0x12);
	ili9341_lld_write_data(0x81);

	ili9341_lld_write_cmd(0xE8);
	ili9341_lld_write_data(0x85);
	ili9341_lld_write_data(0x00);
	ili9341_lld_write_data(0x78);

	ili9341_lld_write_cmd(0xCB);
	ili9341_lld_write_data(0x39);
	ili9341_lld_write_data(0x2C);
	ili9341_lld_write_data(0x00);
	ili9341_lld_write_data(0x34);
	ili9341_lld_write_data(0x02);

	ili9341_lld_write_cmd(0xF7);
	ili9341_lld_write_data(0x20);

	ili9341_lld_write_cmd(0xEA);
	ili9341_lld_write_data(0x00);
	ili9341_lld_write_data(0x00);

	ili9341_lld_write_cmd(0xC0);    // Power control
	ili9341_lld_write_data(0x23);   // VRH[5:0]

	ili9341_lld_write_cmd(0xC1);    // Power control
	ili9341_lld_write_data(0x10);   // SAP[2:0];BT[3:0]

	ili9341_lld_write_cmd(0xC5);    // VCM control
	ili9341_lld_write_data(0x3E);   // Contrast
	ili9341_lld_write_data(0x28);

	ili9341_lld_write_cmd(0xC7);    // VCM control2
	ili9341_lld_write_data(0x86);   // --

	ili9341_lld_write_cmd(0x36);    // Memory Access Control
	ili9341_lld_write_data(0x48);

	ili9341_lld_write_cmd(0x3A);
	ili9341_lld_write_data(0x55);

	ili9341_lld_write_cmd(0xB1);
	ili9341_lld_write_data(0x00);
	ili9341_lld_write_data(0x18);

	ili9341_lld_write_cmd(0xB6);    // Display Function Control
	ili9341_lld_write_data(0x08);
	ili9341_lld_write_data(0x82);
	ili9341_lld_write_data(0x27);

	ili9341_lld_write_cmd(0xF2);    // 3Gamma Function Disable
	ili9341_lld_write_data(0x00);

	ili9341_lld_write_cmd(0x26);    // Gamma curve selected
	ili9341_lld_write_data(0x01);

	ili9341_lld_write_cmd(0xE0);    // Set Gamma
	ili9341_lld_write_data(0x0F);
	ili9341_lld_write_data(0x31);
	ili9341_lld_write_data(0x2B);
	ili9341_lld_write_data(0x0C);
	ili9341_lld_write_data(0x0E);
	ili9341_lld_write_data(0x08);
	ili9341_lld_write_data(0x4E);
	ili9341_lld_write_data(0xF1);
	ili9341_lld_write_data(0x37);
	ili9341_lld_write_data(0x07);
	ili9341_lld_write_data(0x10);
	ili9341_lld_write_data(0x03);
	ili9341_lld_write_data(0x0E);
	ili9341_lld_write_data(0x09);
	ili9341_lld_write_data(0x00);

	ili9341_lld_write_cmd(0xE1);    // Set Gamma
	ili9341_lld_write_data(0x00);
	ili9341_lld_write_data(0x0E);
	ili9341_lld_write_data(0x14);
	ili9341_lld_write_data(0x03);
	ili9341_lld_write_data(0x11);
	ili9341_lld_write_data(0x07);
	ili9341_lld_write_data(0x31);
	ili9341_lld_write_data(0xC1);
	ili9341_lld_write_data(0x48);
	ili9341_lld_write_data(0x08);
	ili9341_lld_write_data(0x0F);
	ili9341_lld_write_data(0x0C);
	ili9341_lld_write_data(0x31);
	ili9341_lld_write_data(0x36);
	ili9341_lld_write_data(0x0F);

	ili9341_lld_write_cmd(0x11);    // Exit Sleep
	chThdSleepMilliseconds(120);

	ili9341_lld_write_cmd(0x29);    // Display on
	chThdSleepMilliseconds(120);

	ili9341_set_rotation(ILI9341_ROTATION_0); // Imposta la rotazione iniziale
}

void ili9341_start() {
}

void ili9341_lld_write_cmd(uint8_t cmd) {
	palClearLine(LINE_LCD_CS); // Select the display
	palClearLine(config_ptr->lcd_config.line_dcx);      // DC = 0 for command
	spiSend(config_ptr->lcd_config.spi, 1, &cmd);
	palSetLine(LINE_LCD_CS);   // Deselect the display
}

void ili9341_lld_write_data(uint8_t data) {
	palClearLine(LINE_LCD_CS); // Select the display
	palSetLine(config_ptr->lcd_config.line_dcx);        // DC = 1 for data
	spiSend(config_ptr->lcd_config.spi, 1, &data);
	palSetLine(LINE_LCD_CS);   // Deselect the display
}

void ili9341_lld_write_data16(uint16_t data) {
	uint8_t buffer[2] = {data >> 8, data & 0xFF};
	palClearLine(LINE_LCD_CS); // Select the display
	palSetLine(config_ptr->lcd_config.line_dcx);        // DC = 1 for data

	spiSend(config_ptr->lcd_config.spi, 2, buffer);

	palSetLine(LINE_LCD_CS);   // Deselect the display
}

void ili9341_set_address_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1) {
	ili9341_lld_write_cmd(0x2A); // Column addr set
	ili9341_lld_write_data16(x0);
	ili9341_lld_write_data16(x1);

	ili9341_lld_write_cmd(0x2B); // Row addr set
	ili9341_lld_write_data16(y0);
	ili9341_lld_write_data16(y1);

	ili9341_lld_write_cmd(0x2C); // Write to RAM
}

void ili9341_draw_pixel(uint16_t x, uint16_t y, uint16_t color) {
	ili9341_set_address_window(x, y, x, y);
	ili9341_lld_write_data16(color);
}

void ili9341_draw_char(uint16_t x, uint16_t y, char c, uint16_t color, uint16_t bg) {
	if ((x >= _width) || (y >= _height) || ((x + 5 - 1) >= _width) || ((y + 7 - 1) >= _height))
		return;

	for (int8_t i = 0; i < 5; i++) {
		uint8_t line = font5x7[(c - 32) * 5 + i];
		for (int8_t j = 0; j < 8; j++) {
			if (line & 0x01) {
				ili9341_draw_pixel(x + i, y + j, color);
			}
			else {
				ili9341_draw_pixel(x + i, y + j, bg);
			}
			line >>= 1;
		}
	}
}

void ili9341_write_string(uint16_t x, uint16_t y, const char *str, uint16_t color, uint16_t bg) {
	while (*str) {
		ili9341_draw_char(x, y, *str++, color, bg);
		x += 6; // Move to next char position
		if (x + 5 >= _width) {
			x = 0; // Reset x to start
			y += 8; // Move to next line
		}
	}
}

void ili9341_set_rotation(uint8_t rotation) {
    ili9341_lld_write_cmd(0x36);
    switch (rotation) {
        case ILI9341_ROTATION_0:
            ili9341_lld_write_data(0x48); // MX, BGR
          	_width = ILI9341_TFTWIDTH;
          	_height = ILI9341_TFTHEIGHT;
            break;
        case ILI9341_ROTATION_90:
            ili9341_lld_write_data(0x28); // MV, BGR
          	_width = ILI9341_TFTHEIGHT;
          	_height = ILI9341_TFTWIDTH;
            break;
        case ILI9341_ROTATION_180:
            ili9341_lld_write_data(0x88); // MY, BGR
          	_width = ILI9341_TFTWIDTH;
          	_height = ILI9341_TFTHEIGHT;
            break;
        case ILI9341_ROTATION_270:
            ili9341_lld_write_data(0xE8); // MX, MY, MV, BGR
          	_width = ILI9341_TFTHEIGHT;
          	_height = ILI9341_TFTWIDTH;
            break;
        default:
            ili9341_lld_write_data(0x48); // Default rotation
          	_width = ILI9341_TFTWIDTH;
          	_height = ILI9341_TFTHEIGHT;
            break;
    }
}

void ili9341_invert_display(bool invert) {
    if (invert) {
        ili9341_lld_write_cmd(0x21); // Invert display
    } else {
        ili9341_lld_write_cmd(0x20); // Normal display
    }
}

void ili9341_set_brightness(uint8_t brightness) {
	// Limita il valore di luminosità tra 0 e 100 (percentuale)
	if (brightness > 100) {
			brightness = 100;
	}

	// Converti il valore di luminosità in duty cycle (0-1000)
	uint16_t pwm_value = (brightness * 10);  // 100% corrisponde a 1000 nel duty cycle

	pwmEnableChannel(config_ptr->lcd_config.bl_pwmDriver, config_ptr->lcd_config.bl_pwmChannel, pwm_value);  // Abilita il canale PWM1 con il duty cycle

/*
	// Abilita il controllo della luminosità (imposta il bit 2 di 0x53)
	ili9341_lld_write_cmd(0x53);
	ili9341_lld_write_data(0x24);  // Abilita il controllo della retroilluminazione

	ili9341_lld_write_cmd(0x51);
	ili9341_lld_write_data(brightness);
	*/
}

#endif /* MODULES_LCD_ILI9341_ILI9341_C_ */
