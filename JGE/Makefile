ifeq ($(MAKECMDGOALS),debug)
DEBUG = true
endif

ifeq ($(MAKECMDGOALS),log)
DOLOG = true
endif

GENERIC_OBJS = src/JApp.o src/JGBKFont.o \
	src/JGE.o src/JGui.o src/JLBFont.o \
    src/JLogger.o \
	src/JGameObject.o src/JSpline.o src/JAnimator.o \
	src/JResourceManager.o src/JFileSystem.o \
	src/JNetwork.o \
	src/JParticle.o src/JParticleEmitter.o src/JParticleEffect.o \
	src/JParticleSystem.o \
	src/zipFS/zfsystem.o src/zipFS/ziphdr.o src/zipFS/zstream.o \
	src/JSprite.o src/Vector2D.o \
	src/tinyxml/tinystr.o src/tinyxml/tinyxml.o \
	src/tinyxml/tinyxmlparser.o src/tinyxml/tinyxmlerror.o \
	src/Encoding.o src/JTTFont.o \
	src/JMD2Model.o src/JOBJModel.o

PSP_OBJS = src/JSocket.o src/JGfx.o src/JSfx.o src/JAudio.o src/JMP3.o src/decoder_prx.o src/main.o src/vram.o
LINUX_OBJS = src/pc/JGfx.o src/pc/JSfx.o src/Xmain.o
VITA_OBJS = src/vita/JGfx.o src/vita/JSfx.o src/vita/JAudio.o src/vita/JMP3.o src/vita/main.o src/JSocket.o

HGE_OBJS = src/hge/hgecolor.o src/hge/hgeparticle.o \
       src/hge/hgerect.o src/hge/hgevector.o \
       src/hge/hgedistort.o src/hge/hgefont.o

CXXFLAGS = -W -Wall -Werror -Wno-unused
CXXFLAGS += -DTIXML_USE_STL
CXXFLAGS += -Wno-deprecated-declarations -Wno-sign-compare

ifdef DEBUG
CXXFLAGS += -ggdb3
endif

ifdef DOLOG
CXXFLAGS += -DDOJLOG
endif

# Determination of target.
# TARGET_ARCHITECTURE variable will then be set to either linux, psp, or vita.

RESULT = $(shell psp-config --psp-prefix 2> Makefile.cache)
VITA_RESULT = $(shell test -d "$(VITASDK)" && echo "$(VITASDK)" || echo "")

ifeq ($(RESULT),)
    ifeq ($(VITA_RESULT),)
        DEFAULT_RULE = linux
        TARGET_ARCHITECTURE = linux
    else
        DEFAULT_RULE = vita
        TARGET_ARCHITECTURE = vita
    endif
else
    DEFAULT_RULE = 3xx
    TARGET_ARCHITECTURE = psp
    TARGET_LIB = libjge300.a
endif

ifeq ($(MAKECMDGOALS),linux)
DEFAULT_RULE = linux
TARGET_ARCHITECTURE = linux
endif
ifeq ($(MAKECMDGOALS),3xx)
DEFAULT_RULE = 3xx
TARGET_ARCHITECTURE = psp
endif
ifeq ($(MAKECMDGOALS),vita)
DEFAULT_RULE = vita
TARGET_ARCHITECTURE = vita
endif

ifeq ($(DEFAULT_RULE),3xx)
TARGET_ARCHITECTURE = psp
TARGET_LIB = libjge300.a
CXXFLAGS += -DDEVHOOK -DPSPFW3XX
PSP_FW_VERSION=371
endif

ifeq ($(TARGET_ARCHITECTURE),psp)
PSPSDK = $(shell psp-config --pspsdk-path)
PSPDIR = $(shell psp-config --psp-prefix)
OBJS = $(GENERIC_OBJS) $(PSP_OBJS)
TARGET_HGE = libhgetools.a
INCDIR = include/psp include/psp/freetype2 ../Boost src/zipFS
CXXFLAGS += -O2 -G0 -DPSP
LIBDIR = lib/psp
endif

ifeq ($(TARGET_ARCHITECTURE),linux)
OBJS = $(GENERIC_OBJS) $(LINUX_OBJS)
TARGET_LIB = libjge.a
TARGET_HGE = libhgetools.a
INCDIR = $(shell freetype-config --cflags 2> /dev/null) -I/usr/X11/include -I/usr/include/boost -Isrc/zipFS -Iinclude/
CXXFLAGS += -DLINUX -DNETWORK_SUPPORT $(FMOD)
CXXFLAGS += $(INCDIR)
LIBDIR = lib/linux
endif

ifeq ($(TARGET_ARCHITECTURE),vita)
# Configuration VitaSDK
VITASDK := $(shell vita-config --vita-prefix 2>/dev/null)
TITLE_ID := WAGC00001
TARGET := wagic

# Objets spécifiques PS Vita
OBJS = $(GENERIC_OBJS) $(VITA_OBJS)
TARGET_LIB = libjgevita.a

# Répertoires d'inclusion PS Vita
INCDIR = -I$(VITASDK)/arm-vita-eabi/include/vita2d \
         -I$(VITASDK)/arm-vita-eabi/include/freetype2 \
         -I$(VITASDK)/arm-vita-eabi/include \
         -Iinclude/vita \
         -Iinclude/ \
         -Isrc/zipFS

# Flags de compilation PS Vita
CXXFLAGS += -O2 -DVITA -Wno-psabi
CFLAGS = -O2 -DVITA -Wno-psabi

# Librairies PS Vita
LIBS = -lvita2d -lSceDisplay_stub -lSceGxm_stub \
       -lSceSysmodule_stub -lSceCtrl_stub -lScePgf_stub \
       -lSceCommonDialog_stub -lfreetype -lpng -ljpeg -lz -lm -lc

LIBDIR = lib/vita

# Utiliser les outils VitaSDK
CC = arm-vita-eabi-gcc
CXX = arm-vita-eabi-g++
AR = arm-vita-eabi-ar
endif

# Set definitive values for variables.
TARGET_LIB := $(LIBDIR)/$(TARGET_LIB)
TARGET_HGE := $(LIBDIR)/$(TARGET_HGE)

ifeq ($(TARGET_ARCHITECTURE),psp)
include $(PSPSDK)/lib/build.mak
endif

all: $(DEFAULT_RULE) Makefile.$(TARGET_ARCHITECTURE) hge

debug: $(DEFAULT_RULE) hge

linux: $(TARGET_LIB) hge

3xx: $(TARGET_LIB)

vita: $(TARGET).vpk

install: $(TARGET_LIB) hge

hge: $(TARGET_HGE)

ifeq ($(TARGET_ARCHITECTURE),linux)
$(TARGET_LIB): $(OBJS)
	ar r $(TARGET_LIB) $(OBJS)

$(TARGET_HGE): $(HGE_OBJS)
	ar r $(TARGET_HGE) $(HGE_OBJS)

clean:
	$(RM) -f $(OBJS) $(HGE_OBJS) Makefile.$(TARGET_ARCHITECTURE)
endif

# Règles spécifiques PS Vita
ifeq ($(TARGET_ARCHITECTURE),vita)

$(TARGET).vpk: $(TARGET).velf app.yml
	vita-make-fself -c -a 0x2800000000000001 $< eboot.bin
	vita-pack-vpk -s eboot.bin -b app.yml $@

$(TARGET).velf: $(TARGET).elf
	arm-vita-eabi-strip -g $<
	vita-elf-create $< $@

$(TARGET).elf: $(OBJS)
	$(CXX) $(CXXFLAGS) $^ $(LIBS) -o $@

$(TARGET_LIB): $(OBJS)
	$(AR) r $(TARGET_LIB) $(OBJS)

%.o: %.cpp
	$(CXX) $(CXXFLAGS) $(INCDIR) -c $< -o $@

%.o: %.c  
	$(CC) $(CFLAGS) $(INCDIR) -c $< -o $@

clean-vita:
	rm -f $(OBJS) $(TARGET).elf $(TARGET).velf eboot.bin $(TARGET).vpk

install-vita: $(TARGET).vpk
	curl -T $(TARGET).vpk ftp://$(VITAIP):1337/ux0:/
	@echo "VPK installé sur PS Vita à l'adresse $(VITAIP)"

.PHONY: vita clean-vita install-vita

endif

Makefile.psp:
	echo #Makefile.psp > $@

Makefile.linux:
	$(CXX) -o /dev/null src/testfeatures.c -L$(LIBDIR) -lfmod-3.75 > /dev/null 2>&1 ; if [ "0" = "$$?" ]; then echo 'FMOD=-DWITH_FMOD'; else echo 'FMOD=-DWITHOUT_FMOD'; fi > $@

Makefile.vita:
	echo #Makefile.vita > $@

-include Makefile.$(TARGET_ARCHITECTURE)