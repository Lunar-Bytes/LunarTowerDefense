#---------------------------------------------------------------------------------
# Lunar Tower Defense - SDL2 Makefile
#---------------------------------------------------------------------------------

export DEVKITPRO  := /d/devkitPro
export DEVKITA64  := $(DEVKITPRO)/devkitA64
export LIBNX      := $(DEVKITPRO)/libnx
export PORTLIBS   := $(DEVKITPRO)/portlibs/switch
export PATH       := $(DEVKITA64)/bin:$(DEVKITPRO)/tools/bin:$(PATH)

# Toolchain
PREFIX  := aarch64-none-elf-
CXX     := $(PREFIX)g++
OBJCOPY := $(PREFIX)objcopy

# Project Paths
TARGET      := LunarTowerDefense
SRC_DIR     := src
INCLUDE_DIR := include

# Flags
ARCH        := -march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE
CXXFLAGS    := -g -Wall -O2 -ffunction-sections $(ARCH) -D__SWITCH__ -fno-rtti -fno-exceptions
LDFLAGS     := -specs=$(LIBNX)/switch.specs -g $(ARCH) -Wl,-Map,$(TARGET).map

# Libraries & Includes
LIBPATHS    := -L$(PORTLIBS)/lib -L$(LIBNX)/lib
LIBS := -lSDL2 -lEGL -lglapi -ldrm_nouveau -lnx -lstdc++
INCLUDES    := -I$(INCLUDE_DIR) -I$(PORTLIBS)/include -I$(LIBNX)/include

# Files
OFILES      := main.o

#---------------------------------------------------------------------------------
# Rules
#---------------------------------------------------------------------------------

all: $(TARGET).nro

$(TARGET).nro: $(TARGET).elf
	@echo "Generating NACP metadata..."
	@nacptool --create "$(TARGET)" "Joars" "1.0.0" $(TARGET).nacp
	@echo "Creating $(TARGET).nro with icon..."
	@elf2nro $< $@ --nacp=$(TARGET).nacp --icon=icon.jpg

$(TARGET).elf: $(OFILES)
	@echo "Linking $(TARGET).elf..."
	$(CXX) $(LDFLAGS) $(OFILES) $(LIBPATHS) $(LIBS) -o $@

main.o: $(SRC_DIR)/main.cpp
	@echo "Compiling main.cpp..."
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

clean:
	@echo "Cleaning..."
	@rm -f *.o *.elf *.nro *.map *.nacp