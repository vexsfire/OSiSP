CC = gcc
CFLAGS = -std=c11 -pedantic -W -Wall -Wextra
LIBS = -lpthread

ifeq ($(MODE), release)
	CFLAGS += -Werror
else
	CFLAGS += -g -ggdb
endif

all: gen sort_index

gen: src/gen.c
	$(CC) $(CFLAGS) $< -o $@

sort_index: src/sort_index.c
	$(CC) $(CFLAGS) $< -o $@ $(LIBS)

clean:
	rm -f gen sort_index