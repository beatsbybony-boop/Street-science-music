TARGET = StreetSciencePSP
OBJS = src/main_psp.o src/game.o src/world.o src/model.o src/gfx_psp.o src/map_data.o
INCDIR =
CFLAGS = -O2 -G0 -Wall -fno-strict-aliasing -Wno-unused-function -Wno-unused-variable -Wno-misleading-indentation $(XCF)
CXXFLAGS = $(CFLAGS) -fno-exceptions -fno-rtti
ASFLAGS = $(CFLAGS)
LIBDIR =
LIBS = -lpspgu -lpspge -lpspdisplay -lpspctrl -lpsppower -lm
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = Street Science PSP
PSP_EBOOT_ICON = ICON0.PNG
PSP_EBOOT_PIC1 = PIC1.PNG
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
