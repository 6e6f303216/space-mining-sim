
CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra

PKG_CONFIG ?= pkg-config

RAYLIB_CFLAGS  := $(shell $(PKG_CONFIG) --cflags raylib 2>/dev/null)
RAYLIB_LIBS    := $(shell $(PKG_CONFIG) --libs raylib 2>/dev/null)

ifeq ($(strip $(RAYLIB_LIBS)),)
RAYLIB_PREFIX := /nix/store/x8mnzk5y07xz3yd36g9f8qagdmyvyw1a-raylib-5.5-unstable-2026-01-20
RAYLIB_CFLAGS := -I$(RAYLIB_PREFIX)/include
RAYLIB_LIBS   := -L$(RAYLIB_PREFIX)/lib -lraylib -lm
endif

PLATFORM_LIBS := -lGL -lm -lpthread -ldl -lrt -lX11

TARGET     := sim_raylib
SOURCE     := main.cpp

.PHONY: all run clean

all: $(TARGET)

$(TARGET): $(SOURCE)
	$(CXX) $(CXXFLAGS) $(RAYLIB_CFLAGS) $< -o $@ $(RAYLIB_LIBS) $(PLATFORM_LIBS)

run: $(TARGET)
	./$(TARGET)

clean:
	rm -f $(TARGET)
