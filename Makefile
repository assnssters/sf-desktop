.DEFAULT_GOAL := all
.DELETE_ON_ERROR:
DESKTOP_SRC := native
GUI := build
SCREEN_INCLUDE := .
KERNEL ?= ../sf-kernel
include native/desktop.mk

.PHONY: all clean run sources
all: $(SCREEN)
clean:
	rm -rf build
sources:
	git submodule update --init --depth 1 --jobs 4
run:
	cmp screen.h $(KERNEL)/include/screen.h
	$(MAKE) -C $(KERNEL) DESKTOP_SRC=$(abspath native) shell-gui

PLASMA_BUILD ?= build/plasma
PLASMA_DIST ?= $(PLASMA_BUILD)/dist
XFCE_BUILD ?= build/xfce
XFCE_DIST ?= $(XFCE_BUILD)/dist
UPSTREAM ?= $(abspath upstream)
JOBS ?= 4
.PHONY: xfce xfce-sources plasma plasma-sources

xfce:
	@rm -rf "$(XFCE_DIST)/overlay"
	@mkdir -p "$(XFCE_DIST)"
	python3 xfce/stage.py "$(XFCE_DIST)" "$(XFCE_DIST)/overlay"

plasma-sources:
	git submodule update --init --depth 1 --jobs 2 -- upstream/plasma-desktop upstream/plasma-workspace
plasma:
	@test -f "$(UPSTREAM)/plasma-workspace/shell/main.cpp" && test -f "$(UPSTREAM)/plasma-desktop/applets/kickoff/main.xml" || $(MAKE) plasma-sources
	cmake -S plasma -B "$(PLASMA_BUILD)" -G Ninja -DUPSTREAM="$(UPSTREAM)" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
	cmake --build "$(PLASMA_BUILD)" --parallel $(JOBS)
	DESTDIR="$(abspath $(PLASMA_DIST))" cmake --install "$(PLASMA_BUILD)" --strip
