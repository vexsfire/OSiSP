#define _GNU_SOURCE

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>
#include <errno.h>
#include <getopt.h>
#include <locale.h>

// Структура для статистики
typedef struct {
    long total;
    long files;
    long dirs;
    long links;
    long other;
} FileStats;

// Опции
typedef struct {
    int show_files;
    int show_dirs;
    int show_links;
    int sort;
    int type_specified;
} Options;

// Узел списка для путей
typedef struct PathNode {
    char *path;
    struct PathNode *next;
} PathNode;

typedef struct {
    PathNode *head;
    int count;
} PathList;

void add_path(PathList *list, const char *path) {
    PathNode *node = malloc(sizeof(PathNode));
    if (!node) return;
    node->path = strdup(path);
    node->next = list->head;
    list->head = node;
    list->count++;
}

void append_path(PathList *list, PathNode **tail, const char *path) {
    PathNode *node = malloc(sizeof(PathNode));
    if (!node) return;
    node->path = strdup(path);
    node->next = NULL;
    if (!list->head) list->head = node;
    else (*tail)->next = node;
    *tail = node;
    list->count++;
}

void free_paths(PathList *list) {
    PathNode *current = list->head;
    while (current) {
        PathNode *temp = current;
        current = current->next;
        free(temp->path);
        free(temp);
    }
    list->head = NULL; 
    list->count = 0;
}

int compare_paths(const void *a, const void *b) {
    return strcoll(*(const char **)a, *(const char **)b);
}

void print_sorted(PathList *list) {
    if (list->count == 0) return;
    char **paths = malloc(list->count * sizeof(char *));
    PathNode *curr = list->head;
    for (int i = 0; i < list->count; i++) {
        paths[i] = curr->path;
        curr = curr->next;
    }
    qsort(paths, list->count, sizeof(char *), compare_paths);
    for (int i = 0; i < list->count; i++) printf("%s\n", paths[i]);
    free(paths);
}

int should_print(const struct stat *st, Options *opts) {
    if (!opts->type_specified) return 1;
    if (S_ISLNK(st->st_mode) && opts->show_links) return 1;
    if (S_ISDIR(st->st_mode) && opts->show_dirs) return 1;
    if (S_ISREG(st->st_mode) && opts->show_files) return 1;
    return 0;
}

void walk_directory(const char *dirpath, Options *opts, FileStats *stats, PathList *sort_list) {
    DIR *dir = opendir(dirpath);
    if (!dir) {
        fprintf(stderr, "opendir(%s): %s\n", dirpath, strerror(errno));
        return;
    }

    struct dirent *entry;
    struct stat st;
    PathList subdirs = {NULL, 0};
    PathNode *subdirs_tail = NULL;

    while ((entry = readdir(dir)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) continue;

        size_t len = strlen(dirpath) + strlen(entry->d_name) + 2;
        char *fullpath = malloc(len);
        snprintf(fullpath, len, "%s/%s", dirpath, entry->d_name);

        if (lstat(fullpath, &st) == -1) {
            free(fullpath);
            continue;
        }

        stats->total++;
        if (S_ISLNK(st.st_mode)) stats->links++;
        else if (S_ISDIR(st.st_mode)) stats->dirs++;
        else if (S_ISREG(st.st_mode)) stats->files++;
        else stats->other++;

        if (should_print(&st, opts)) {
            if (opts->sort) add_path(sort_list, fullpath);
            else printf("%s\n", fullpath);
        }

        if (S_ISDIR(st.st_mode)) append_path(&subdirs, &subdirs_tail, fullpath);
        free(fullpath);
    }
    closedir(dir);

    PathNode *curr = subdirs.head;
    while (curr) {
        walk_directory(curr->path, opts, stats, sort_list);
        curr = curr->next;
    }
    free_paths(&subdirs);
}

int main(int argc, char *argv[]) {
    setlocale(LC_ALL, "");
    Options opts = {0, 0, 0, 0, 0};
    char *start_dir = ".";
    int opt;

    // "ldfsh" БЕЗ плюса в начале позволяет перемешивать аргументы
    while ((opt = getopt(argc, argv, "ldfsh")) != -1) {
        switch (opt) {
            case 'l': opts.show_links = 1; opts.type_specified = 1; break;
            case 'd': opts.show_dirs = 1; opts.type_specified = 1; break;
            case 'f': opts.show_files = 1; opts.type_specified = 1; break;
            case 's': opts.sort = 1; break;
            case 'h': 
                fprintf(stderr, "Использование: %s [путь] [-l -d -f -s]\n", argv[0]);
                return 0;
            default: return 1;
        }
    }

    if (optind < argc) {
        start_dir = argv[optind];
    }

    if (!opts.type_specified) {
        opts.show_files = opts.show_dirs = opts.show_links = 1;
    }

    struct stat st;
    if (lstat(start_dir, &st) == -1) {
        fprintf(stderr, "Ошибка доступа к %s: %s\n", start_dir, strerror(errno));
        return 1;
    }

    FileStats stats = {0, 0, 0, 0, 0};
    PathList sort_list = {NULL, 0};

    // Печатаем корень, если он подходит под фильтр
    if (should_print(&st, &opts)) {
        if (opts.sort) add_path(&sort_list, start_dir);
        else printf("%s\n", start_dir);
    }

    walk_directory(start_dir, &opts, &stats, &sort_list);

    if (opts.sort) {
        print_sorted(&sort_list);
        free_paths(&sort_list);
    }

    fprintf(stderr, "total=%ld files=%ld dirs=%ld links=%ld\n", 
            stats.total, stats.files, stats.dirs, stats.links);

    return 0;
}
