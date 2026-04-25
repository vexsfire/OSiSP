CC = gcc
CFLAGS = -std=c11 -pedantic -W -Wall -Wextra

# Цели сборки
all: parent child

parent: parent.c
	$(CC) $(CFLAGS) parent.c -o parent

child: child.c
	$(CC) $(CFLAGS) child.c -o child

# Очистка без ошибок (флаг -f игнорирует отсутствие файлов)
clean:
	rm -f parent child