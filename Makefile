TARGET = StreetSciencePSP
# World is built from real Lewistown footprints and streets (tools/gen_vector_map.py).
OBJS = src/main_psp.o src/game.o src/world_vec.o src/model.o src/gfx_psp.o src/audio.o src/map_vec_data.o src/bld_class.o src/npc_tex.o src/photo_tex.o src/bld_height.o src/bld_sign.o src/clay_tex.o src/found_tex.o src/water_tex.o src/sprint_tex.o src/sprint.o src/cine.o src/cine_mouse.o src/cine_bony.o src/cine_bonylo.o src/cine_dutch.o
INCDIR =
CFLAGS = $(XCF) -O2 -G0 -Wall -fno-strict-aliasing -Wno-unused-function -Wno-unused-variable -Wno-misleading-indentation
CXXFLAGS = $(CFLAGS) -fno-exceptions -fno-rtti
ASFLAGS = $(CFLAGS)
LIBDIR =
LIBS = -lpspgu -lpspge -lpspdisplay -lpspmp3 -lpspaudio -lpsputility -lpspctrl -lpsppower -lm
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = Street Science PSP
PSP_EBOOT_ICON = ICON0.PNG
PSP_EBOOT_PIC1 = PIC1.PNG
ifdef MUSIC
PSP_EBOOT_PSAR = assets/music.bin
endif
PSP_LARGE_MEMORY = 1
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
