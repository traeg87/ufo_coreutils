# Portable Makefile wrapper. Build logic lives in build.sh (POSIX sh).
PREFIX = /usr/local
MANDIR = $(PREFIX)/share/man/man1

all:
	@if [ ! -f config.mk ]; then ./configure; fi
	@sh ./build.sh

check: all
	@sh ./tests/run.sh
	@sh ./tests/edge.sh
	@sh ./tests/fuzz.sh
	@sh ./tests/traceability.sh

differential: all
	@sh ./tests/differential.sh

alibc:
	@ALIBC_DIR="$(ALIBC_DIR)" sh ./build-alibc.sh

clean:
	rm -rf build

install: all
	mkdir -p $(DESTDIR)$(PREFIX)/bin $(DESTDIR)$(MANDIR)
	cp build/bin/* $(DESTDIR)$(PREFIX)/bin/
	cp man/*.1 $(DESTDIR)$(MANDIR)/

.PHONY: all check differential alibc clean install
