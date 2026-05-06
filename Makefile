CC ?= cc
CFLAGS ?= -Wall -Wextra -O2
GTK_CFLAGS := $(shell pkg-config --cflags gtk+-2.0)
GTK_LIBS := $(shell pkg-config --libs gtk+-2.0) -lm

all: exact-sudoku smoke-test

exact-sudoku: main.o
	$(CC) $(CFLAGS) -o $@ $^ $(GTK_LIBS)

main.o: main.c
	$(CC) $(CFLAGS) $(GTK_CFLAGS) -c -o $@ $<

smoke-test: smoke_test.o
	$(CC) $(CFLAGS) -o $@ $^

smoke_test.o: smoke_test.c
	$(CC) $(CFLAGS) -c -o $@ $<

clean:
	rm -f main.o smoke_test.o exact-sudoku smoke-test

.PHONY: all clean
