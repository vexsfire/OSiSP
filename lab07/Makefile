CC = gcc
# Обязательные флаги компилятора согласно методичке (с добавлением _GNU_SOURCE для F_OFD)
CFLAGS = -std=c11 -g2 -ggdb -pedantic -W -Wall -Wextra -D_GNU_SOURCE

DEBUG = ./build/debug
RELEASE = ./build/release
OUT_DIR = $(DEBUG)

# Переключение режима
ifeq ($(MODE), release)
    CFLAGS = -std=c11 -pedantic -W -Wall -Wextra -Werror -D_GNU_SOURCE
    OUT_DIR = $(RELEASE)
endif

PROG = $(OUT_DIR)/lab07
GEN = $(OUT_DIR)/generator

.PHONY: all clean directories

all: directories $(PROG) $(GEN)

directories:
	@mkdir -p $(OUT_DIR)

# Сборка основной программы
$(PROG): src/main.c src/record.h
	$(CC) $(CFLAGS) src/main.c -o $@

# Сборка генератора данных
$(GEN): src/generator.c src/record.h
	$(CC) $(CFLAGS) src/generator.c -o $@

# Очистка каталога с проектом
clean:
	rm -rf build