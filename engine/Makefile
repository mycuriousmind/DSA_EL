CC ?= cc
CFLAGS := -std=c11 -Wall -Wextra -Werror -pedantic
CPPFLAGS := -Isrc -Itests
BUILD := build
ENGINE_SOURCES := $(wildcard src/*.c src/ds/*.c src/io/*.c src/os/*.c)
LIB_SOURCES := $(filter-out src/main.c,$(ENGINE_SOURCES))
TEST_SOURCES := $(wildcard tests/*.c)
HEADERS := $(wildcard src/ds/*.h src/io/*.h src/os/*.h tests/*.h)

ifeq ($(OS),Windows_NT)
PYTHON ?= python
EXE := .exe
MKDIR_BUILD = if not exist $(BUILD) mkdir $(BUILD)
REMOVE_BUILD = if exist $(BUILD) rmdir /S /Q $(BUILD)
else
PYTHON ?= python3
MKDIR_BUILD = mkdir -p $(BUILD)
REMOVE_BUILD = rm -rf $(BUILD)
endif

ENGINE := $(BUILD)/osim_engine$(EXE)
TEST_RUNNER := $(BUILD)/test_runner$(EXE)

.PHONY: all clean test sanitize

all: $(ENGINE)

$(BUILD):
	$(MKDIR_BUILD)

$(ENGINE): $(ENGINE_SOURCES) $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(ENGINE_SOURCES) -o $@

$(TEST_RUNNER): $(LIB_SOURCES) $(TEST_SOURCES) $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LIB_SOURCES) $(TEST_SOURCES) -o $@

test: $(ENGINE) $(TEST_RUNNER)
	./$(TEST_RUNNER)
	$(PYTHON) tests/test_cli.py $(ENGINE)

sanitize:
	$(MAKE) BUILD=$(BUILD)/sanitize CFLAGS="$(CFLAGS) -g -fno-omit-frame-pointer -fsanitize=address,undefined" test

clean:
	$(REMOVE_BUILD)
