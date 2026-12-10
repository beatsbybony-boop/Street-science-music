TARGET = StreetSciencePSP
# Use the frozen 5 km Lewistown County-centerline/orthophoto baseline for gameplay.
# This is practical game-scale acceptance, not survey certification. Keep the
# original map available as an immediate offline rollback with LEGACY_MAP=1.
FRESH_MAP_CANDIDATE ?= $(if $(filter 1,$(LEGACY_MAP)),0,$(if $(wildcard build/map_data_candidate.h),1,0))
ifeq ($(FRESH_MAP_CANDIDATE),1)
OBJS = src/main_psp.o src/game.o src/world.o src/model.o src/gfx_psp.o build/map_data_candidate.o
else
OBJS = src/main_psp.o src/game.o src/world.o src/model.o src/gfx_psp.o src/map_data.o
endif
INCDIR =
CFLAGS = -O2 -G0 -Wall -fno-strict-aliasing -Wno-unused-function -Wno-unused-variable -Wno-misleading-indentation
ifeq ($(FRESH_MAP_CANDIDATE),1)
CFLAGS += -DFRESH_MAP_CANDIDATE -Ibuild -Isrc
endif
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
