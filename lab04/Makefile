CC = gcc
CFLAGS = -std=c11 -pedantic -W -Wall -Wextra
TARGET = lab04
SRC_DIR = src
OBJ_DIR = build

# Режимы сборки [cite: 529, 850-853]
ifeq ($(MODE), release)
    CFLAGS += -Werror
else
    CFLAGS += -g -ggdb
endif

SRCS = $(wildcard $(SRC_DIR)/*.c)
OBJS = $(patsubst $(SRC_DIR)/%.c, $(OBJ_DIR)/%.o, $(SRCS))

all: $(OBJ_DIR) $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.c
	$(CC) $(CFLAGS) -c -o $@ $<

$(OBJ_DIR):
	mkdir -p $(OBJ_DIR)

clean: # [cite: 527]
	rm -rf $(OBJ_DIR) $(TARGET)

.PHONY: all clean
