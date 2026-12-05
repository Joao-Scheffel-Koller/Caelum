SOURCE_FILES := $(wildcard src/*.cpp src/*/*.cpp src/*/*.c src/*/*.hpp src/render/shaders/*.glsl)

ifeq ($(OS),Windows_NT)
# Windows (cmd/PowerShell): usa o gcc do MSYS2 UCRT64 + cmake + ninja do PATH.
# Se o MSYS2 estiver em outro lugar: make run MINGW_BIN=D:/msys64/ucrt64/bin
MINGW_BIN ?= C:/msys64/ucrt64/bin
# Coloca o gcc novo antes de qualquer outro (ex.: C:\MinGW antigo).
export PATH := $(subst /,\,$(MINGW_BIN));$(PATH)
SHELL := cmd.exe

BUILD_DIR := build-windows
EXE       := bin/Release/main.exe

$(EXE): $(SOURCE_FILES) $(wildcard include/*) CMakeLists.txt Makefile
	cmake -S . -B $(BUILD_DIR) -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DCMAKE_C_COMPILER=$(MINGW_BIN)/gcc.exe -DCMAKE_CXX_COMPILER=$(MINGW_BIN)/g++.exe
	cmake --build $(BUILD_DIR) --target main

run: $(EXE)
	cd bin\Release && .\main.exe

clean:
	if exist bin\Release\main.exe del /q bin\Release\main.exe
else
./bin/Linux/main: $(SOURCE_FILES) include/* CMakeLists.txt CMakePresets.json Makefile
	cmake --preset default-config
	cmake --build --preset default-build

run: ./bin/Linux/main
	cd bin/Linux && ./main

clean:
	rm -f bin/Linux/main
endif

.PHONY: clean run
