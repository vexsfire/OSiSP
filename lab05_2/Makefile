CC = gcc
CFLAGS = -std=c11 -g -ggdb -pedantic -W -Wall -Wextra
ifeq ($(MODE), release)
    CFLAGS = -std=c11 -pedantic -W -Wall -Wextra -Werror
endif

.PHONY: all clean

all: lab05

lab05: lab05.c
	$(CC) $(CFLAGS) $< -o $@ -pthread

clean:
	rm -f lab05