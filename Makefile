# Lines 98 v5.0 - reconstructed source
#
# Cross-build with MinGW-w64 (32-bit):
#   make
#
# The resulting lines98.exe expects the original data files in the same
# directory: lines98.skn, lang.txt, sound\*.wav, unrar.dll and the help
# file.  These assets are not part of this repository.

CXX      = i686-w64-mingw32-g++
RC       = i686-w64-mingw32-windres
CXXFLAGS ?= -O2 -Wall -Wextra -Wno-unused-parameter -fno-exceptions -fno-rtti
LDFLAGS  ?= -mwindows -static -static-libgcc -static-libstdc++
LIBS     ?= -lwinmm -lcomdlg32 -lcomctl32 -lshell32 -ladvapi32 -lgdi32 -luser32

SRC := $(wildcard src/*.cpp)
OBJ := $(patsubst src/%.cpp,build/%.o,$(SRC))
RES := build/lines98.res

all: lines98.exe

build:
	mkdir -p build

build/%.o: src/%.cpp | build
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(RES): res/lines98.rc res/lines98.manifest src/resource.h | build
	$(RC) -I src -I res -O coff -i $< -o $@

lines98.exe: $(OBJ) $(RES)
	$(CXX) $(CXXFLAGS) -mwindows -o $@ $(OBJ) $(RES) $(LDFLAGS) $(LIBS)

clean:
	rm -rf build lines98.exe

.PHONY: all clean
