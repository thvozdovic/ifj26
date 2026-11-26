# Project: IFJ26 to IFJcode26 Compiler
# File: Makefile
# Author: Tomáš Hvozdovič (xhvozdt00)

CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -pedantic
.PHONY: format clean test lint e2e

export IC26INT ?= $(CURDIR)/ic26int

ifj26: $(wildcard src/*.c src/*.h)
	$(CC) $(CFLAGS) src/*.c -o ifj26 -g

format:
	clang-format -i $(wildcard src/*.c src/*.h)

clean:
	rm -f ifj26 test_runner


# unit tests: every .c file except main.c (criterion inserts its own)
TEST_SRCS = $(filter-out src/main.c, $(wildcard src/*.c)) $(wildcard tests/*.c)
test:
	$(CC) $(CFLAGS) -g -Isrc $(TEST_SRCS) -o test_runner -lcriterion
	./test_runner

lint:
	cppcheck --std=c11 --enable=warning,style,performance,portability --error-exitcode=1 --inline-suppr --quiet src/

e2e: ifj26
	./tests/blackbox/run.sh

pack: ifj26
	zip -r xhvozdt00.zip src Makefile rozdeleni rozsireni dokumentace.pdf