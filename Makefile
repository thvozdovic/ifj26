# IFJ26 -> IFJcode26 compiler
# Authors: Tomáš Hvozdovič (xhvozdt00)

CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -pedantic
.PHONY: format clean test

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
