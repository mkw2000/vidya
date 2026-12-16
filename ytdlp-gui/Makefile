CC := cc
CFLAGS := -std=c11 -O2 -Wall -Wextra -Wno-unused-parameter -Isrc
LDFLAGS := -lpthread

UNAME_S := $(shell uname -s)

ifeq ($(UNAME_S),Darwin)
    CFLAGS += -mmacosx-version-min=12.0
    LDFLAGS += -mmacosx-version-min=12.0 -framework Cocoa
    PLATFORM_OBJ := src/shortcuts.o
    PKG_CONFIG ?= $(firstword $(wildcard /opt/homebrew/bin/pkg-config /usr/local/bin/pkg-config) pkg-config)
    YTDLP_URL := https://github.com/yt-dlp/yt-dlp/releases/latest/download/yt-dlp_macos
    YTDLP_NAME := yt-dlp
else ifeq ($(UNAME_S),Linux)
    YTDLP_URL := https://github.com/yt-dlp/yt-dlp/releases/latest/download/yt-dlp_linux
    YTDLP_NAME := yt-dlp
else
    YTDLP_URL := https://github.com/yt-dlp/yt-dlp/releases/latest/download/yt-dlp.exe
    YTDLP_NAME := yt-dlp.exe
endif

PKG_CONFIG ?= pkg-config
CFLAGS += $(shell $(PKG_CONFIG) --cflags raylib)
LDFLAGS += $(shell $(PKG_CONFIG) --libs raylib) -lm

OBJ := src/main.o src/downloader.o $(PLATFORM_OBJ)
TARGET := ytdlp-gui

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(OBJ) -o $@ $(LDFLAGS)

bundle-ytdlp: $(TARGET)
	curl -fsSL -o $(YTDLP_NAME) $(YTDLP_URL)
	chmod +x $(YTDLP_NAME) || true

macos-app:
	./scripts/build-macos-app.sh

src/main.o: src/ui.h

src/shortcuts.o: src/shortcuts.m
	$(CC) $(CFLAGS) -fobjc-arc -c $< -o $@

%.o: %.c src/downloader.h
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f src/*.o $(TARGET) $(YTDLP_NAME)
	rm -rf dist

.PHONY: all clean bundle-ytdlp macos-app

test:
	sh tests/run.sh

test-ui: src/downloader.o $(PLATFORM_OBJ)
	CC="$(CC)" CFLAGS="$(CFLAGS)" LDFLAGS="$(LDFLAGS)" sh tests/ui.sh $^

test-media:
	uv run --no-project python tests/media.py

.PHONY: test test-ui test-media
