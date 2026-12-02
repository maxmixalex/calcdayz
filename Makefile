CC ?= cc
PYTHON ?= python3
CFLAGS ?= -O2 -g
WARNINGS := -Wall -Wextra -Wpedantic
CPPFLAGS += -Iinclude
CORE_SOURCES := $(wildcard src/core/*.c)
RENDER_SOURCES := $(wildcard src/render/*.c)
SOURCES := $(CORE_SOURCES) $(RENDER_SOURCES) platform/common/runtime.c
SDL_CFLAGS ?= $(shell sdl2-config --cflags 2>/dev/null)
SDL_LIBS ?= $(shell sdl2-config --libs 2>/dev/null)
DESKTOP := build/desktop/calcdayz

.PHONY: all desktop ce nspire cg classpad test assets clean help
all: desktop
desktop: $(DESKTOP)
$(DESKTOP): $(SOURCES) platform/desktop/main.c $(wildcard include/cdz/*.h) $(wildcard src/core/*.h) Makefile $(wildcard src/core/*.inc) $(wildcard src/render/*.inc) $(wildcard platform/common/*.h)
	mkdir -p $(@D)
	$(CC) -std=c11 $(CPPFLAGS) $(CFLAGS) $(WARNINGS) $(SDL_CFLAGS) $(SOURCES) platform/desktop/main.c -o $@ $(SDL_LIBS)
ce:
	$(PYTHON) tools/catalog_ce.py
	rm -f build/ce/CDZ.8xp build/ce/CDZ.8xp.*.8xv
	$(MAKE) -f platform/ce/Makefile
	$(PYTHON) tools/assets_ce.py
	@if test -f "$$(cedev-config --prefix)/runtime/clibs.8xg"; then mkdir -p build/ce/dependencies; cp "$$(cedev-config --prefix)/runtime/clibs.8xg" build/ce/dependencies/; fi
nspire:
	$(MAKE) -C platform/nspire
cg:
	cd platform/cg && fxsdk build-cg
classpad:
	$(MAKE) -C platform/classpad
test: build/tests/test_core build/tests/test_acceptance build/tests/test_render build/tests/test_ce_storage build/tests/test_stdio_storage build/tests/test_save_semantics build/tests/test_scenarios build/tests/test_ce_catalog build/tests/test_ce_resources
	build/tests/test_core
	build/tests/test_acceptance
	build/tests/test_render
	build/tests/test_ce_storage
	build/tests/test_stdio_storage
	build/tests/test_save_semantics
	build/tests/test_scenarios
	build/tests/test_ce_catalog
	build/tests/test_ce_resources
build/tests/test_core: $(CORE_SOURCES) $(wildcard include/cdz/*.h) $(wildcard src/core/*.h) Makefile $(wildcard src/core/*.inc) tests/test_core.c
	mkdir -p build/tests
	$(CC) -std=c11 $(CPPFLAGS) $(CFLAGS) $(WARNINGS) $(CORE_SOURCES) tests/test_core.c -o $@
build/tests/test_acceptance: $(CORE_SOURCES) $(wildcard include/cdz/*.h) $(wildcard src/core/*.h) Makefile $(wildcard src/core/*.inc) tests/test_acceptance.c
	mkdir -p build/tests
	$(CC) -std=c11 $(CPPFLAGS) $(CFLAGS) $(WARNINGS) $(CORE_SOURCES) tests/test_acceptance.c -o $@
build/tests/test_render: $(CORE_SOURCES) $(RENDER_SOURCES) $(wildcard include/cdz/*.h) $(wildcard src/core/*.h) Makefile $(wildcard src/core/*.inc) $(wildcard src/render/*.inc) tests/test_render.c
	mkdir -p build/tests
	$(CC) -std=c11 $(CPPFLAGS) $(CFLAGS) $(WARNINGS) $(CORE_SOURCES) $(RENDER_SOURCES) tests/test_render.c -o $@
build/tests/test_ce_storage: $(CORE_SOURCES) $(wildcard include/cdz/*.h) $(wildcard src/core/*.h) Makefile $(wildcard src/core/*.inc) platform/ce/storage.c tests/ce_mock/fileioc.h tests/test_ce_storage.c
	mkdir -p build/tests
	$(CC) -std=c11 $(CPPFLAGS) -Itests/ce_mock $(CFLAGS) $(WARNINGS) $(CORE_SOURCES) platform/ce/storage.c tests/test_ce_storage.c -o $@
build/tests/test_stdio_storage: $(CORE_SOURCES) $(wildcard include/cdz/*.h) $(wildcard src/core/*.h) Makefile $(wildcard src/core/*.inc) platform/common/stdio_storage.h tests/test_stdio_storage.c
	mkdir -p build/tests
	$(CC) -std=c11 $(CPPFLAGS) $(CFLAGS) $(WARNINGS) $(CORE_SOURCES) tests/test_stdio_storage.c -o $@
build/tests/test_save_semantics: $(CORE_SOURCES) $(wildcard include/cdz/*.h) $(wildcard src/core/*.h) Makefile $(wildcard src/core/*.inc) tests/test_save_semantics.c
	mkdir -p build/tests
	$(CC) -std=c11 $(CPPFLAGS) $(CFLAGS) $(WARNINGS) $(CORE_SOURCES) tests/test_save_semantics.c -o $@
build/tests/test_scenarios: $(CORE_SOURCES) $(wildcard include/cdz/*.h) $(wildcard src/core/*.h) Makefile $(wildcard src/core/*.inc) tests/test_scenarios.c
	mkdir -p build/tests
	$(CC) -std=c11 $(CPPFLAGS) $(CFLAGS) $(WARNINGS) $(CORE_SOURCES) tests/test_scenarios.c -o $@
build/tests/catalog/CDZDATA.bin: data/items.csv tools/catalog_ce.py
	$(PYTHON) tools/catalog_ce.py --raw-only --output build/tests/catalog
build/tests/test_ce_catalog: src/core/content.c $(wildcard src/core/*.inc) $(wildcard include/cdz/*.h) $(wildcard src/core/*.h) Makefile platform/ce/catalog.c tests/test_ce_catalog.c build/tests/catalog/CDZDATA.bin
	$(CC) -std=c11 $(CPPFLAGS) -DCDZ_EXTERNAL_ITEMS=1 $(CFLAGS) $(WARNINGS) src/core/content.c platform/ce/catalog.c tests/test_ce_catalog.c -o $@
build/tests/test_ce_resources: $(CORE_SOURCES) $(RENDER_SOURCES) $(wildcard src/core/*.inc) $(wildcard src/render/*.inc) $(wildcard include/cdz/*.h) $(wildcard src/core/*.h) Makefile platform/ce/catalog.c platform/ce/resources.c platform/ce/resources.h tests/test_ce_resources.c build/tests/catalog/CDZDATA.bin
	$(CC) -std=c11 $(CPPFLAGS) -Itests/ce_mock -DCDZ_EXTERNAL_ITEMS=1 $(CFLAGS) $(WARNINGS) $(CORE_SOURCES) $(RENDER_SOURCES) platform/ce/catalog.c platform/ce/resources.c tests/test_ce_resources.c -o $@
assets:
	test -n "$(ORIGINAL_DIR)" || { echo 'Set ORIGINAL_DIR to the extracted Original 1.4.1 asset directory'; exit 1; }
	$(PYTHON) tools/assets.py compile "$(ORIGINAL_DIR)"
	$(PYTHON) tools/assets.py verify assets/calcdayz.cdza
clean:
	rm -rf build
help:
	@echo 'make desktop | ce | nspire | cg | classpad | test'
	@echo 'Desktop needs SDL2 development headers; native targets need their SDK in PATH.'
