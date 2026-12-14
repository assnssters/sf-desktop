.DEFAULT_GOAL := all
.DELETE_ON_ERROR:
DESKTOP_SRC := native
GUI := build
SCREEN_INCLUDE := .
KERNEL ?= ../sf-kernel
include native/desktop.mk

.PHONY: all clean test run sources
all: $(SCREEN)
clean:
	rm -rf build
sources:
	git submodule update --init --depth 1 --jobs 4
test run:
	cmp screen.h $(KERNEL)/include/screen.h
	$(MAKE) -C $(KERNEL) DESKTOP_SRC=$(abspath native) $(if $(filter test,$@),test-screen,shell-gui)
