# Makefile
CC = gcc
CFLAGS = -std=c11 -g2 -ggdb -pedantic -W -Wall -Wextra -pthread
LDFLAGS = -pthread

.SUFFIXES: 
.SUFFIXES: .c .o

DEBUG = ./build/linux/debug
RELEASE = ./build/linux/release
OUT_DIR = $(DEBUG)

vpath %.c .
vpath %.o $(OUT_DIR)

ifeq ($(MODE), release)
    CFLAGS = -std=c11 -pedantic -W -Wall -Wextra -Werror -pthread
    OUT_DIR = $(RELEASE)
endif

# Объекты
SERVER_OBJ = $(OUT_DIR)/myserver.o
CLIENT_OBJ = $(OUT_DIR)/myclient.o

# Программы
SERVER_PROG = $(OUT_DIR)/myserver
CLIENT_PROG = $(OUT_DIR)/myclient

all: dirs $(SERVER_PROG) $(CLIENT_PROG)

dirs:
	@mkdir -p $(OUT_DIR)

$(SERVER_PROG): $(SERVER_OBJ)
	$(CC) $(LDFLAGS) $^ -o $@

$(CLIENT_PROG): $(CLIENT_OBJ)
	$(CC) $(LDFLAGS) $^ -o $@

$(OUT_DIR)/%.o: %.c
	$(CC) -c $(CFLAGS) $^ -o $@

.PHONY: clean dirs
clean:
	@rm -rf ./build