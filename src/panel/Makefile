CXX ?= g++
CXXFLAGS ?= -O2 -fPIC
PKG ?= pkg-config

QTERM_CFLAGS := $(shell $(PKG) --cflags qtermwidget5)
QTERM_LIBS := $(shell $(PKG) --libs qtermwidget5)

panel: panel.cpp
	$(CXX) $(CXXFLAGS) $(QTERM_CFLAGS) $< -o $@ $(QTERM_LIBS)

install: panel
	install -Dm755 panel /usr/local/bin/panel
	install -Dm755 panel-run /usr/local/bin/panel-run

clean:
	rm -f panel

.PHONY: install clean
