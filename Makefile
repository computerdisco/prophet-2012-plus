# macOS (Apple Silicon) build of Prophet 2012 Plus
# Usage: make DEPS=/path/to/prefix     (prefix containing wx-config, libportaudio.a)
# Build RtMidi is compiled directly from RTMIDI_DIR.
DEPS      ?= $(HOME)/prophet-deps
RTMIDI    ?= $(DEPS)/rtmidi
WXCONFIG  ?= $(DEPS)/bin/wx-config
ARCH      ?= arm64
MINVER    ?= 11.0
# the old code is noisy, so warnings are off except the ones that are real faults (and calls that would fail on an older macOS)
WARN      := -Wno-everything -Werror=mismatched-new-delete -Werror=return-type -Werror=unguarded-availability-new

SRCS := $(wildcard src/*.cpp) $(wildcard src/wavegen/*.cpp)
CSRCS := $(wildcard src/wavegen/*.c)
BUILD := build
MSRCS := $(wildcard src/*.mm)
OBJS  := $(patsubst %.mm,$(BUILD)/%.o,$(MSRCS)) $(patsubst %.cpp,$(BUILD)/%.o,$(SRCS)) $(patsubst %.c,$(BUILD)/%.o,$(CSRCS)) $(BUILD)/rtmidi.o

DEFS     := -MMD -DUSE_RTMIDI -D__MACOSX_CORE__ -DNDEBUG
# PERSONAL=1 adds the measured drum sounds (src/drumdata.h, never published): see "make personal"
ifeq ($(PERSONAL),1)
DEFS     += -DP2K_PERSONAL_DRUMS
endif
CXXFLAGS := -std=c++14 -O2 -arch $(ARCH) -mmacosx-version-min=$(MINVER) $(WARN) $(DEFS) \
            -Isrc -Isrc/wavegen -I$(RTMIDI) -I$(DEPS)/include $(shell $(WXCONFIG) --cxxflags)
CFLAGS   := -D__WXMAC__ -O2 -arch $(ARCH) -mmacosx-version-min=$(MINVER) $(WARN) $(DEFS) -Isrc -Isrc/wavegen
LIBS     := $(shell $(WXCONFIG) --libs std,html,xrc,xml,adv,core) $(DEPS)/lib/libportaudio.a $(DEPS)/lib/libsamplerate.a \
            -framework CoreMIDI -framework CoreAudio -framework AudioToolbox -framework AudioUnit \
            -framework CoreFoundation -framework CoreServices

APP := Prophet2012.app

all: $(APP)

$(BUILD)/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@
$(BUILD)/%.o: %.mm
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@
$(BUILD)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@
$(BUILD)/rtmidi.o: $(RTMIDI)/RtMidi.cpp
	@mkdir -p $(BUILD)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD)/Prophet2012: $(OBJS)
	$(CXX) -arch $(ARCH) -mmacosx-version-min=$(MINVER) -o $@ $(OBJS) $(LIBS)

$(APP): $(BUILD)/Prophet2012 packaging/Info.plist
	rm -rf $(APP)
	mkdir -p $(APP)/Contents/MacOS $(APP)/Contents/Resources
	cp $(BUILD)/Prophet2012 $(APP)/Contents/MacOS/
	cp packaging/Info.plist $(APP)/Contents/
	$(if $(filter 1,$(PERSONAL)),sed -i "" "s|<string>2.0</string>|<string>2.1</string>|" $(APP)/Contents/Info.plist)
	-cp packaging/Prophet2012.icns $(APP)/Contents/Resources/ 2>/dev/null
	cp packaging/plus_logo.png $(APP)/Contents/Resources/
	codesign --force --deep -s - $(APP)

VERSION := 2.0
dmg: $(APP)
	rm -rf dist && mkdir -p dist/stage
	cp -R $(APP) "dist/stage/Prophet 2012 Plus.app"
	cp "packaging/READ ME FIRST - Opening the app.txt" dist/stage/
	ln -s /Applications dist/stage/Applications
	hdiutil create -volname "Prophet 2012 Plus" -srcfolder dist/stage -ov -format UDZO dist/Prophet2012Plus-$(VERSION).dmg
	rm -rf dist/stage

# the build for the maker only, with the measured drum sounds: needs src/drumdata.h
personal:
	@test -f src/drumdata.h || { echo "src/drumdata.h is missing (personal build only)"; exit 1; }
	$(MAKE) PERSONAL=1 BUILD=build-personal APP="Prophet2012-Personal.app"

clean:
	rm -rf $(BUILD) $(APP) dist
.PHONY: all clean dmg check personal
-include $(OBJS:.o=.d)

check:
	./tools/check.sh
