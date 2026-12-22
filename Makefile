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
	@sh ./tests/extra.sh
	@sh ./tests/dropin.sh
	@sh ./tests/profile.sh
	@sh ./tests/package.sh
	@sh ./tests/largefile.sh
	@sh ./tests/32bit.sh
	@sh ./tests/fatelf.sh

differential: all
	@sh ./tests/differential.sh
	@sh ./tests/extra-diff.sh
	@sh ./tests/manifest.sh

alibc:
	@ALIBC_DIR="$(ALIBC_DIR)" sh ./build-alibc.sh

clean:
	rm -rf build

install: all
	mkdir -p $(DESTDIR)$(PREFIX)/bin $(DESTDIR)$(MANDIR)
	cp build/bin/* $(DESTDIR)$(PREFIX)/bin/
	@if [ -f build/libstdbuf.so ]; then cp build/libstdbuf.so $(DESTDIR)$(PREFIX)/bin/; fi
	cp man/*.1 $(DESTDIR)$(MANDIR)/

.PHONY: all check differential alibc clean install
