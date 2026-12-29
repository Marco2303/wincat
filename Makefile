# Makefile for wincat: builds the distributed executable bin/cat.exe.
#
# Requires GCC and a POSIX make/shell, for example the MSYS2 UCRT64 shell:
#     pacman -S mingw-w64-ucrt-x86_64-gcc make
#
# Targets:
#     make            build bin/cat.exe (default)
#     make clean      remove the built executable
#     make rebuild    clean, then build
#     make version    print the version defined in the source
#     make help       list these targets
#
# Variables can be overridden on the command line, e.g. "make CC=clang".

CC      = gcc
CFLAGS  = -std=c11 -Wall -Wextra -O2
LDFLAGS = -s -static

SRC     = src/wincat.c
BIN     = bin/cat.exe

# The version has a single source of truth: WINCAT_VERSION in the source.
VERSION := $(shell sed -n 's/^\#define WINCAT_VERSION *"\(.*\)"/\1/p' $(SRC))

.PHONY: all clean rebuild version help

all: $(BIN)

$(BIN): $(SRC)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(SRC) -o $@ $(LDFLAGS)
	@echo "Built $@ (wincat $(VERSION))"

clean:
	rm -f $(BIN)

rebuild: clean all

version:
	@echo $(VERSION)

help:
	@echo "make            build $(BIN)"
	@echo "make clean      remove $(BIN)"
	@echo "make rebuild    clean, then build"
	@echo "make version    print the version ($(VERSION))"
