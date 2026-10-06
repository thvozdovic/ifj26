# IFJ26 -> IFJcode26 compiler
# Authors: Tomáš Hvozdovič (xhvozdt00)

CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -pedantic
.PHONY: format clean

ifj26: $(wildcard src/*.c src/*.h)
	$(CC) $(CFLAGS) src/*.c -o ifj26 -g

format:
	clang-format -i $(wildcard src/*.c src/*.h)

clean:
	rm -f ifj26
