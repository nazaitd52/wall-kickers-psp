TARGET = EBOOT
OBJS = src/main.o

INCDIR =
CFLAGS = -O2 -G0 -Wall -Wextra
CXXFLAGS = $(CFLAGS) -fno-exceptions -fno-rtti
ASFLAGS = $(CFLAGS)

LIBS = -lpspgu -lpspgum -lpspdisplay -lpspge -lpspctrl -lm
BUILD_PRX = 1
PSP_FW_VERSION = 150
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = Wall Kickers PSP

PSPSDK := $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
