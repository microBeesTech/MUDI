# List of all the ChibiOS/HAL files, there is no need to remove the files
# from this list, you can disable parts of the HAL by editing halconf.h.
ifeq ($(USE_SMART_BUILD),yes)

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
				$(MUDILIB)/modules/src/mudi_api.c \
				$(MUDILIB)/modules/src/mudi_test.c
	
	ifneq ($(findstring MUDI_USE_TRANSPORT TRUE,$(MUDICONF)),)
		MUDISRC += $(MUDILIB)/modules/src/mudi_transport.c
	endif
	ifneq ($(findstring MUDI_USE_LEDS TRUE,$(MUDICONF)),)
		MUDISRC += $(MUDILIB)/modules/src/mudi_leds.c
	endif
	ifneq ($(findstring MUDI_USE_DAC TRUE,$(MUDICONF)),)
		MUDISRC += $(MUDILIB)/modules/src/mudi_dac.c
	endif
	ifneq ($(findstring MUDI_USE_MIDI_SERIAL TRUE,$(MUDICONF)),)
		MUDISRC += $(MUDILIB)/modules/src/mudi_midi_serial.c
	endif
	ifneq ($(findstring MUDI_USE_MIDI_USB TRUE,$(MUDICONF)),)
		MUDISRC += $(MUDILIB)/modules/src/hal_midi_usb.c
		MUDISRC += $(MUDILIB)/modules/src/mudi_usb.c
	endif
	ifneq ($(findstring MUDI_USE_KEYBOARD TRUE,$(MUDICONF)),)
		MUDISRC += $(MUDILIB)/modules/src/mudi_keyboard.c
	endif
	
	
	
else
	MUDISRC = 	$(MUDILIB)/modules/src/mudi_engine.c \
	          	$(MUDILIB)/modules/src/mudi_utils.c \
				$(MUDILIB)/modules/src/mudi_api.c \
	          	$(MUDILIB)/modules/src/mudi_test.c \
	          	$(MUDILIB)/modules/src/mudi_transport.c \
			  	$(MUDILIB)/modules/src/mudi_leds.c \
			  	$(MUDILIB)/modules/src/mudi_usb.c \
			  	$(MUDILIB)/modules/src/hal_midi_usb.c \
			  	$(MUDILIB)/modules/src/mudi_midi_serial.c \
			  	$(MUDILIB)/modules/src/mudi_keyboard.c \
			  	$(MUDILIB)/modules/src/mudi_dac.c
endif

# Required include directories
MUDIINC = $(MUDILIB)/modules/include

# Shared variables
ALLCSRC += $(MUDISRC)
ALLINC  += $(MUDIINC)
