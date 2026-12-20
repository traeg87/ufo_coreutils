# Portable Makefile wrapper. Build logic lives in build.sh (POSIX sh).
PREFIX = /usr/local

all:
	@if [ ! -f config.mk ]; then ./configure; fi
	@sh ./build.sh

check: all
	@sh ./tests/run.sh

clean:
	rm -rf build

install: all
	mkdir -p $(DESTDIR)$(PREFIX)/bin
	cp build/bin/* $(DESTDIR)$(PREFIX)/bin/

.PHONY: all check clean install
