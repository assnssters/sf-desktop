.DEFAULT_GOAL := all
.DELETE_ON_ERROR:
XFCE_BUILD ?= build/xfce
XFCE_DIST ?= $(XFCE_BUILD)/dist
.PHONY: all clean xfce

all: xfce

clean:
	rm -rf build

xfce:
	@rm -rf "$(XFCE_DIST)/overlay"
	@mkdir -p "$(XFCE_DIST)"
	python3 xfce/stage.py "$(XFCE_DIST)" "$(XFCE_DIST)/overlay"
