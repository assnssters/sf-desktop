KCC ?= gcc
GUI ?= build/screen
SCREEN_INCLUDE ?= include
SCREEN := $(addprefix $(GUI)/,sfscreen clock memory files terminal sky.rgb keymap notices)
GUI_CFLAGS := -std=gnu11 -O2 -Wall -Wextra -Werror -Wno-unused-parameter -I$(SCREEN_INCLUDE) -I$(GUI) -s \
              -Wl,--dynamic-linker=/.sfgui/ld-linux-x86-64.so.2,--disable-new-dtags,-rpath,/.sfgui
XDG_XML ?= /usr/share/wayland-protocols/stable/xdg-shell/xdg-shell.xml
$(GUI)/xdg-%.h: $(XDG_XML)
	@mkdir -p $(@D)
	wayland-scanner $*-header $< $@
$(GUI)/xdg.c: $(XDG_XML)
	@mkdir -p $(@D)
	wayland-scanner private-code $< $@
$(GUI)/glyphs.h $(GUI)/icons.h $(GUI)/keymap $(GUI)/sky.rgb $(GUI)/notices &: $(DESKTOP_SRC)/art.py $(wildcard $(DESKTOP_SRC)/assets/*) $(DESKTOP_SRC)/COPYING
	@mkdir -p $(GUI)
	python3 $< $(GUI)
$(GUI)/sfscreen: $(addprefix $(DESKTOP_SRC)/,desktop.c display.c panel.c frame.c x11.c wayland.c desktop.h shell.h) $(GUI)/xdg.c $(GUI)/xdg-server.h $(SCREEN_INCLUDE)/screen.h
	$(KCC) $(GUI_CFLAGS) $(filter %.c,$^) -lwayland-server -o $@
$(GUI)/terminal: CLIENT_LIBS += -lvterm
$(GUI)/clock $(GUI)/files $(GUI)/terminal: $(GUI)/%: $(DESKTOP_SRC)/%.c $(DESKTOP_SRC)/client.c $(DESKTOP_SRC)/client.h
	$(KCC) $(GUI_CFLAGS) $(filter %.c,$^) -lxcb -lm $(CLIENT_LIBS) -o $@
$(GUI)/memory: $(DESKTOP_SRC)/memory.c $(GUI)/xdg.c $(GUI)/xdg-client.h
	$(KCC) $(GUI_CFLAGS) $(filter %.c,$^) -lwayland-client -lm -o $@
$(GUI)/sfscreen $(GUI)/clock $(GUI)/memory $(GUI)/files $(GUI)/terminal: $(DESKTOP_SRC)/draw.h $(GUI)/glyphs.h $(GUI)/icons.h $(SCREEN_INCLUDE)/screen.h
$(SCREEN): $(DESKTOP_SRC)/desktop.mk
