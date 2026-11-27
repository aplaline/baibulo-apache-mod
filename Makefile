APXS       ?= apxs
APR_CONFIG ?= apr-1-config
APU_CONFIG ?= apu-1-config
HTTPD      ?= $(shell $(APXS) -q SBINDIR)/$(shell $(APXS) -q TARGET)

SOURCES = mod_baibulo.c baibulo_core.c
MODULE  = .libs/mod_baibulo.so

CC       ?= cc
CFLAGS   ?= -O2 -g
WARNINGS  = -Wall -Wextra -Wno-unused-parameter
TEST_CFLAGS = $(CFLAGS) $(WARNINGS) $(shell $(APR_CONFIG) --cppflags --cflags --includes) \
              $(shell $(APU_CONFIG) --includes)
TEST_LIBS   = $(shell $(APU_CONFIG) --link-ld --libs) $(shell $(APR_CONFIG) --link-ld --libs)

.PHONY: all install test unit-test integration-test clean

all: $(MODULE)

$(MODULE): $(SOURCES) baibulo_core.h
	$(APXS) -c -Wc,"$(WARNINGS)" -o mod_baibulo.la $(SOURCES)

# Installs the module and enables it (writes LoadModule / a2enmod-style snippets)
install: $(MODULE)
	$(APXS) -i -n baibulo mod_baibulo.la
	@if [ -d /etc/apache2/mods-available ]; then \
		install -m 644 conf/baibulo.load /etc/apache2/mods-available/baibulo.load; \
		install -m 644 conf/baibulo.conf /etc/apache2/mods-available/baibulo.conf; \
		echo "Installed /etc/apache2/mods-available/baibulo.{load,conf} - run 'a2enmod baibulo'"; \
	fi

tests/unit/test_baibulo_core: tests/unit/test_baibulo_core.c baibulo_core.c baibulo_core.h
	$(CC) $(TEST_CFLAGS) -o $@ tests/unit/test_baibulo_core.c baibulo_core.c $(TEST_LIBS)

unit-test: tests/unit/test_baibulo_core
	./tests/unit/test_baibulo_core

integration-test: $(MODULE)
	HTTPD="$(HTTPD)" MODULE="$(CURDIR)/$(MODULE)" ./tests/integration/run.sh

test: unit-test integration-test

clean:
	rm -rf .libs *.la *.lo *.slo *.o tests/unit/test_baibulo_core
