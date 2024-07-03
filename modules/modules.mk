# List of all the ChibiOS/HAL files, there is no need to remove the files
# from this list, you can disable parts of the HAL by editing halconf.h.

# Configuration files directory
ifeq ($(MUDICONFDIR),)
  ifeq ($(CONFDIR),)
    MUDICONFDIR = .
  else
    MUDICONFDIR := $(CONFDIR)
  endif
endif

MUDICONF := $(strip $(shell cat $(MUDICONFDIR)/mudiconf.h | egrep -e "\#define"))

MUDISRC := 	$(MUDILIB)/modules/src/mudi_engine.c \
			$(MUDILIB)/modules/src/mudi_utils.c \
			$(MUDILIB)/modules/src/mudi_test.c \
			$(MUDILIB)/modules/src/speck/mudi_speck.c

ifneq ($(findstring MUDI_USE_TRANSPORT TRUE,$(MUDICONF)),)
	MUDISRC += $(MUDILIB)/modules/src/mudi_transport.c
endif
ifneq ($(findstring MUDI_USE_LEDS TRUE,$(MUDICONF)),)
	ifneq ($(findstring MUDI_LEDS_USE_SHIFT TRUE,$(MUDICONF)),)
		MUDISRC += $(MUDILIB)/modules/src/leds/mudi_leds_shift.c
	endif
	ifneq ($(findstring MUDI_LEDS_USE_WS2812B TRUE,$(MUDICONF)),)
		MUDISRC += $(MUDILIB)/modules/src/leds/mudi_leds_ws2812b.c
	endif
	ifneq ($(findstring MUDI_LEDS_USE_I2C TRUE,$(MUDICONF)),)
		MUDISRC += $(MUDILIB)/modules/src/leds/mudi_leds_i2c.c
	endif
endif
ifneq ($(findstring MUDI_USE_DAC TRUE,$(MUDICONF)),)
	MUDISRC += $(MUDILIB)/modules/src/dac/mudi_dac.c
endif
ifneq ($(findstring MUDI_USE_MIDI_SERIAL TRUE,$(MUDICONF)),)
	MUDISRC += $(MUDILIB)/modules/src/midi/mudi_midi_serial.c
endif
ifneq ($(findstring MUDI_USE_MIDI_USB TRUE,$(MUDICONF)),)
	MUDISRC += $(MUDILIB)/modules/src/usb/hal_midi_usb.c
	MUDISRC += $(MUDILIB)/modules/src/midi/mudi_usb.c
endif
ifneq ($(findstring MUDI_USE_KEYBED TRUE,$(MUDICONF)),)
	ifneq ($(findstring MUDI_KEYBED_USE_V1 TRUE,$(MUDICONF)),)
		MUDISRC += $(MUDILIB)/modules/src/keybed/mudi_keybed_v1.c
	endif
	ifneq ($(findstring MUDI_KEYBED_USE_V2 TRUE,$(MUDICONF)),)
		MUDISRC += $(MUDILIB)/modules/src/keybed/mudi_keybed_v2.c
	endif
endif
ifneq ($(findstring MUDI_USE_STORAGE TRUE,$(MUDICONF)),)
	ifneq ($(findstring MUDI_STORAGE_USE_24C256 TRUE,$(MUDICONF)),)
		MUDISRC += $(MUDILIB)/modules/src/storage/mudi_eeprom_i2c_24C256.c
	endif
endif
ifneq ($(findstring MUDI_USE_CV TRUE,$(MUDICONF)),)
	MUDISRC += $(MUDILIB)/modules/src/cv/mudi_cv.c
endif
ifneq ($(findstring MUDI_USE_SEQUENCER TRUE,$(MUDICONF)),)
	MUDISRC += $(MUDILIB)/modules/src/sequencer/mudi_sequencer.c
endif
ifneq ($(findstring MUDI_USE_FOOTSWITCH TRUE,$(MUDICONF)),)
	MUDISRC += $(MUDILIB)/modules/src/io/mudi_footswitch.c
endif
ifneq ($(findstring MUDI_USE_INTERRUPT_BUTTONS TRUE,$(MUDICONF)),)
	MUDISRC += $(MUDILIB)/modules/src/io/mudi_interrupt_buttons.c
endif
ifneq ($(findstring MUDI_USE_ROTARY_ENCODERS TRUE,$(MUDICONF)),)
	MUDISRC += $(MUDILIB)/modules/src/io/mudi_rotary_encoders.c
endif
ifneq ($(findstring MUDI_USE_ARPEGGIATOR TRUE,$(MUDICONF)),)
	MUDISRC += $(MUDILIB)/modules/src/arpeggiator/arpeggiator.c
endif
ifneq ($(findstring MUDI_USE_CHORD TRUE,$(MUDICONF)),)
	MUDISRC += $(MUDILIB)/modules/src/chord/chord.c
endif
ifneq ($(findstring MUDI_USE_LCD TRUE,$(MUDICONF)),)
	ifneq ($(findstring MUDI_USE_LCD_ILI9341 TRUE,$(MUDICONF)),)
		MUDISRC += $(MUDILIB)/modules/src/lcd/ili9341/ili9341.c
		MUDISRC += $(MUDILIB)/modules/src/lcd/ili9341/lld/ili9341_lld.c
	endif
endif
#ifneq ($(findstring MUDI_USE_DMX TRUE,$(MUDICONF)),)
#	MUDISRC += $(MUDILIB)/modules/src/dmx/mudi_dmx.c
#endif

# Required include directories
MUDIINC = $(MUDILIB)/modules/include

# Shared variables
ALLCSRC += $(MUDISRC)
ALLINC  += $(MUDIINC)
