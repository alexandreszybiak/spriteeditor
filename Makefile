# SDL2 project — MinGW (w64devkit) + SDL2 VC dev package
SDL2_DIR ?= C:/SDL2
ARCH     ?= x64

CXX      := g++
TARGET   := build/SpriteEditor.exe
SRCS     := $(wildcard src/*.cpp)
OBJS     := $(patsubst src/%.cpp,build/obj/%.o,$(SRCS))

CXXFLAGS := -std=c++17 -Wall -Wextra -g -I$(SDL2_DIR)/include -MMD -MP
LDFLAGS  := -L$(SDL2_DIR)/lib/$(ARCH)
LDLIBS   := -lSDL2 -lcomdlg32 -lole32 -luuid
# Add -mwindows to LDFLAGS for a release build without a console window.

.PHONY: all run clean
all: $(TARGET) build/SDL2.dll

$(TARGET): $(OBJS)
	$(CXX) $(OBJS) -o $@ $(LDFLAGS) $(LDLIBS)

build/obj/%.o: src/%.cpp | build/obj
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/SDL2.dll: | build
	cp "$(SDL2_DIR)/lib/$(ARCH)/SDL2.dll" $@

build build/obj:
	mkdir -p $@

run: all
	./$(TARGET)

clean:
	rm -rf build

-include $(OBJS:.o=.d)
