run: build
	./build/example

dbg: build
	gf2 -ex run --args ./build/example cmd

build:
	#!/usr/bin/env bash
	if [ ! -d build ] || [ ! -f build/meson-private/coredata.dat ]; then just _wipe; fi
	meson compile -v -C build

wipe: _wipe
	just run

_wipe:
	meson setup --wipe build
