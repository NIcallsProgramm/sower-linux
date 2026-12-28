CXX ?= g++
CXXFLAGS ?= -O2
PKG = gtk+-3.0
reaper_sower.so: sower.cpp midi.h reaper_api.h dock.h dock.inc themes.h
	$(CXX) $(CXXFLAGS) -std=c++17 -Wall -Wextra -fvisibility=hidden -fPIC -shared -Wl,-z,defs -o $@ $< $(shell pkg-config --cflags --libs $(PKG)) -pthread
clean:
	rm -f reaper_sower.so
.PHONY: clean
