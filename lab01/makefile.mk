# Компилятор и базовые флаги (строгие флаги по отчету)
CC = gcc
CFLAGS = -Wall -Wextra -Werror -std=c11 -D_GNU_SOURCE
# -Wall -Wextra -Werror гарантируют отсутствие предупреждений [cite: 110]

# Имена исполняемых файлов [cite: 159, 163]
TARGET = dirwalk
TARGET_DEBUG = dirwalk_debug

# Пути к исходникам и папкам сборки [cite: 74-80, 151-155]
SRC = src/dirwalk.c
OBJ_DIR = build
OBJ_RELEASE = $(OBJ_DIR)/release/dirwalk.o
OBJ_DEBUG = $(OBJ_DIR)/debug/dirwalk.o

# Цель по умолчанию — оптимизированная сборка
all: release

# Сборка release версии [cite: 105, 157]
release: $(TARGET)

$(TARGET): $(OBJ_RELEASE)
	$(CC) $(OBJ_RELEASE) -o $(TARGET)

$(OBJ_RELEASE): $(SRC)
	@mkdir -p $(OBJ_DIR)/release
	$(CC) $(CFLAGS) -O2 -c $(SRC) -o $(OBJ_RELEASE)

# Сборка debug версии с отладочной информацией [cite: 106, 161]
debug: $(TARGET_DEBUG)

$(TARGET_DEBUG): $(OBJ_DEBUG)
	$(CC) $(OBJ_DEBUG) -o $(TARGET_DEBUG)

$(OBJ_DEBUG): $(SRC)
	@mkdir -p $(OBJ_DIR)/debug
	$(CC) $(CFLAGS) -g -c $(SRC) -o $(OBJ_DEBUG)

# Запуск проверки утечек памяти через valgrind
valgrind: debug
	valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./$(TARGET_DEBUG) .

# Удаление промежуточных файлов сборки [cite: 108, 190, 200]
clean:
	rm -rf $(OBJ_DIR)

# Полная очистка проекта (включая бинарники)
distclean: clean
	rm -f $(TARGET) $(TARGET_DEBUG)

.PHONY: all release debug clean distclean valgrind
