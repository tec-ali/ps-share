# PS-Share – PS4-Homebrew-App
#
#   make            -> baut IV0000-PSSH00001_00-PSSHAREMIRROR000.pkg (braucht OpenOrbis)
#   make elf        -> nur kompilieren + linken (eboot-ELF), ohne Paketierung
#   make test       -> baut die Linux-Testversion (build/psshare-linux) und testet
#
# Benoetigt: OO_PS4_TOOLCHAIN (OpenOrbis PS4 Toolchain), clang, ld.lld

TITLE       := PS-Share
VERSION     := 1.02
TITLE_ID    := PSSH00001
CONTENT_ID  := IV0000-PSSH00001_00-PSSHAREMIRROR000

LIBS        := -lc -lkernel -lc++ -lSceVideoOut -lSceNet -lSceNetCtl -lSceSysmodule -lScePad -lSceUserService

TOOLCHAIN   := $(OO_PS4_TOOLCHAIN)
INTDIR      := build/ps4
COMMON_SRCS := src/mirror_server.cpp src/gfx.cpp src/ui.cpp src/settings.cpp
SRCS        := src/main_ps4.cpp $(COMMON_SRCS)
ASSETS      := assets/fonts/Gontserrat-Regular.ttf
# Ohne diese Module meldet die PS4 beim Start "Daten beschaedigt".
MODULES     := sce_module/libc.prx sce_module/libSceFios2.prx
OBJS        := $(patsubst src/%.cpp,$(INTDIR)/%.o,$(SRCS))
ELF         := $(INTDIR)/psshare.elf

UNAME_S     := $(shell uname -s)
ifeq ($(UNAME_S),Darwin)
	LLVM ?= /usr/local/opt/llvm/bin/
	CDIR := macos
else
	CDIR := linux
endif
CXX_PS4     := $(LLVM)clang++
LD_PS4      := $(LLVM)ld.lld

CXXFLAGS_PS4 := --target=x86_64-pc-freebsd12-elf -fPIC -funwind-tables -O2 -std=c++17 -D_GNU_SOURCE \
                -isysroot $(TOOLCHAIN) -isystem $(TOOLCHAIN)/include -isystem $(TOOLCHAIN)/include/c++/v1 -c
LDFLAGS_PS4  := -m elf_x86_64 -pie --script $(TOOLCHAIN)/link.x --eh-frame-hdr \
                -L$(TOOLCHAIN)/lib $(LIBS) $(TOOLCHAIN)/lib/crt1.o

.PHONY: all elf clean test linux shots check-toolchain

all: $(CONTENT_ID).pkg

check-toolchain:
	@test -n "$(TOOLCHAIN)" || (echo "Bitte OO_PS4_TOOLCHAIN auf den OpenOrbis-Ordner setzen" && exit 1)

elf: check-toolchain $(ELF)

$(INTDIR)/%.o: src/%.cpp src/*.h | $(INTDIR)
	$(CXX_PS4) $(CXXFLAGS_PS4) -o $@ $<

$(INTDIR):
	mkdir -p $@

$(ELF): $(OBJS)
	$(LD_PS4) $(OBJS) -o $@ $(LDFLAGS_PS4)

eboot.bin: check-toolchain $(ELF)
	$(TOOLCHAIN)/bin/$(CDIR)/create-fself -in=$(ELF) -out=$(INTDIR)/psshare.oelf --eboot "eboot.bin" --paid 0x3800000000000011

sce_sys/about/right.sprx:
	mkdir -p sce_sys/about
	cp $(TOOLCHAIN)/samples/hello_world/sce_sys/about/right.sprx $@

sce_module/%.prx:
	mkdir -p sce_module
	cp $(TOOLCHAIN)/samples/hello_world/sce_module/$*.prx $@

sce_sys/param.sfo: Makefile
	$(TOOLCHAIN)/bin/$(CDIR)/PkgTool.Core sfo_new $@
	$(TOOLCHAIN)/bin/$(CDIR)/PkgTool.Core sfo_setentry $@ APP_TYPE --type Integer --maxsize 4 --value 1
	$(TOOLCHAIN)/bin/$(CDIR)/PkgTool.Core sfo_setentry $@ APP_VER --type Utf8 --maxsize 8 --value '$(VERSION)'
	$(TOOLCHAIN)/bin/$(CDIR)/PkgTool.Core sfo_setentry $@ ATTRIBUTE --type Integer --maxsize 4 --value 0
	$(TOOLCHAIN)/bin/$(CDIR)/PkgTool.Core sfo_setentry $@ CATEGORY --type Utf8 --maxsize 4 --value 'gd'
	$(TOOLCHAIN)/bin/$(CDIR)/PkgTool.Core sfo_setentry $@ CONTENT_ID --type Utf8 --maxsize 48 --value '$(CONTENT_ID)'
	$(TOOLCHAIN)/bin/$(CDIR)/PkgTool.Core sfo_setentry $@ DOWNLOAD_DATA_SIZE --type Integer --maxsize 4 --value 0
	$(TOOLCHAIN)/bin/$(CDIR)/PkgTool.Core sfo_setentry $@ SYSTEM_VER --type Integer --maxsize 4 --value 0
	$(TOOLCHAIN)/bin/$(CDIR)/PkgTool.Core sfo_setentry $@ TITLE --type Utf8 --maxsize 128 --value '$(TITLE)'
	$(TOOLCHAIN)/bin/$(CDIR)/PkgTool.Core sfo_setentry $@ TITLE_ID --type Utf8 --maxsize 12 --value '$(TITLE_ID)'
	$(TOOLCHAIN)/bin/$(CDIR)/PkgTool.Core sfo_setentry $@ VERSION --type Utf8 --maxsize 8 --value '$(VERSION)'

PKG_FILES   := eboot.bin sce_sys/about/right.sprx sce_sys/param.sfo sce_sys/icon0.png $(MODULES) $(ASSETS)

pkg.gp4: $(PKG_FILES)
	$(TOOLCHAIN)/bin/$(CDIR)/create-gp4 -out $@ --content-id=$(CONTENT_ID) --files "$(PKG_FILES)"
	@grep -q libc.prx $@ && grep -q libSceFios2.prx $@ || (echo "sce_module fehlt im pkg.gp4" && exit 1)

$(CONTENT_ID).pkg: pkg.gp4
	$(TOOLCHAIN)/bin/$(CDIR)/PkgTool.Core pkg_build $< .

# ---- Linux-Testversion (gleicher Server/Renderer, Ausgabe als PPM-Datei) ----
LINUX_BIN := build/psshare-linux

linux: $(LINUX_BIN)

$(LINUX_BIN): $(COMMON_SRCS) test/main_linux.cpp src/*.h
	mkdir -p build
	$(CXX) -std=c++17 -O2 -Wall -Wextra -pthread -o $@ $(COMMON_SRCS) test/main_linux.cpp

test: $(LINUX_BIN)
	python3 ../tools/test_end_to_end.py $(LINUX_BIN)

# Screenshots aller Bildschirme nach build/shots/*.png
shots: $(LINUX_BIN)
	mkdir -p build/shots
	$(LINUX_BIN) shots build/shots assets/fonts/Gontserrat-Regular.ttf
	python3 -c "import glob;from PIL import Image;[Image.open(p).save(p[:-4]+'.png') for p in glob.glob('build/shots/*.ppm')]"

clean:
	rm -rf build eboot.bin pkg.gp4 sce_module sce_sys/param.sfo $(CONTENT_ID).pkg
