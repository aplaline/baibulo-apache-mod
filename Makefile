APXS       ?= apxs
APR_CONFIG ?= apr-1-config
APU_CONFIG ?= apu-1-config
HTTPD      ?= $(shell $(APXS) -q SBINDIR)/$(shell $(APXS) -q TARGET)

# Pure logic, depends on APR/APR-util only (unit-tested without httpd)
CORE_SOURCES = \
	src/query_string.c \
	src/query_string_version_extractor.c \
	src/version_header_version_extractor.c \
	src/referer_header_version_extractor.c \
	src/cookie_version_extractor.c \
	src/default_version_extractor.c \
	src/compound_version_extractor.c \
	src/version_extractors.c \
	src/storage.c

# Apache httpd glue
MODULE_SOURCES = \
	src/mod_baibulo.c \
	src/config.c \
	src/static_content_manager.c

HEADERS = $(wildcard src/*.h)
MODULE  = .libs/mod_baibulo.so

TEST_SOURCES = $(wildcard tests/unit/*.c)
TEST_BINARY  = tests/unit/run_tests

CC       ?= cc
CFLAGS   ?= -O2 -g
WARNINGS  = -Wall -Wextra -Wno-unused-parameter
TEST_CFLAGS = $(CFLAGS) $(WARNINGS) -Isrc \
              $(shell $(APR_CONFIG) --cppflags --cflags --includes) \
              $(shell $(APU_CONFIG) --includes)
TEST_LIBS   = $(shell $(APU_CONFIG) --link-ld --libs) $(shell $(APR_CONFIG) --link-ld --libs)

.PHONY: all install test unit-test integration-test clean

all: $(MODULE)

$(MODULE): $(CORE_SOURCES) $(MODULE_SOURCES) $(HEADERS)
	$(APXS) -c -Wc,"$(WARNINGS)" -o mod_baibulo.la $(MODULE_SOURCES) $(CORE_SOURCES)

# Installs the module and the a2enmod-style snippets (Debian/Ubuntu)
install: $(MODULE)
	$(APXS) -i -n baibulo mod_baibulo.la
	@if [ -d /etc/apache2/mods-available ]; then \
		install -m 644 conf/baibulo.load /etc/apache2/mods-available/baibulo.load; \
		install -m 644 conf/baibulo.conf /etc/apache2/mods-available/baibulo.conf; \
		echo "Installed /etc/apache2/mods-available/baibulo.{load,conf} - run 'a2enmod baibulo'"; \
	fi

$(TEST_BINARY): $(TEST_SOURCES) tests/unit/test.h $(CORE_SOURCES) $(HEADERS)
	$(CC) $(TEST_CFLAGS) -o $@ $(TEST_SOURCES) $(CORE_SOURCES) $(TEST_LIBS)

unit-test: $(TEST_BINARY)
	./$(TEST_BINARY)

integration-test: $(MODULE)
	HTTPD="$(HTTPD)" MODULE="$(CURDIR)/$(MODULE)" ./tests/integration/run.sh

test: unit-test integration-test

clean:
	rm -rf .libs src/.libs *.la src/*.la src/*.lo src/*.slo src/*.o $(TEST_BINARY)
