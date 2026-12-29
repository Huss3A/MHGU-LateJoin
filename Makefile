# make              build/latejoinmod.nro, the plugin for emulators
# make TEST=1       for tests: also starts on the PC port (one WITHOUT late join built in). Never ship this one.
# make package      release/LateJoin-<version>.zip
# make from-recomp RECOMP=<MHGURecomp source>   take the late join logic from the recomp again
NAME      := latejoinmod
RECOMP    ?= ../MHGURecomp
PYTHON    ?= python
ifeq ($(strip $(DEVKITPRO)),)
$(error Set DEVKITPRO (e.g. C:/devkitPro))
endif
DEVKITARM ?= $(DEVKITPRO)/devkitARM
PREFIX    := $(DEVKITARM)/bin/arm-none-eabi-
CXX       := $(PREFIX)g++
CC        := $(PREFIX)gcc
EMUCHECK  ?=   # a script that checks the .nro (optional): a failure removes it

ARCH     := -march=armv8-a+crc+crypto -mtune=cortex-a57 -marm -mtp=soft -mfloat-abi=softfp -mfpu=fp-armv8 -fPIC
COMMON   := -O2 -g -Wall $(ARCH) -ffreestanding -fno-tree-loop-distribute-patterns -fvisibility=hidden -fno-tree-vectorize \
            -fno-math-errno -ffunction-sections -fdata-sections -Isrc -Iinclude
CXXFLAGS := $(COMMON) -std=c++17 -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-use-cxa-atexit
CFLAGS   := $(COMMON) -std=gnu11 -fwrapv
LDFLAGS  := $(ARCH) -nostdlib -nostartfiles -shared -Wl,-T,plugin.ld -Wl,--hash-style=sysv -Wl,--gc-sections \
            -Wl,-z,max-page-size=0x1000 -Wl,--build-id=none -Wl,-Bsymbolic

ifneq ($(TEST),)
CXXFLAGS += -DLJ_ANY_HOST
endif

all: build/$(NAME).nro
from-recomp:
	$(PYTHON) tools/from_recomp.py $(RECOMP)/runtime/hle/latejoin.c

build/crt0.o: src/crt0.s
	@mkdir -p build
	$(CC) $(ARCH) -c $< -o $@
build/$(NAME).o: src/$(NAME).cpp $(wildcard src/*.h include/*.h)
	@mkdir -p build
	$(CXX) $(CXXFLAGS) -c $< -o $@
build/latejoin.o: src/latejoin.c src/latejoin.inc $(wildcard src/*.h include/*.h)
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@
build/$(NAME).elf: build/crt0.o build/$(NAME).o build/latejoin.o plugin.ld
	$(CXX) $(LDFLAGS) build/crt0.o build/$(NAME).o build/latejoin.o -lgcc -o $@
build/$(NAME).nro: build/$(NAME).elf tools/elf2nro32.py
	$(PYTHON) tools/elf2nro32.py $< $@
	$(if $(strip $(EMUCHECK)),$(PYTHON) "$(strip $(EMUCHECK))" $@ || (rm -f $@; exit 1))

package: build/$(NAME).nro
	$(PYTHON) tools/package.py $<

clean:
	rm -rf build
.PHONY: all clean from-recomp package
