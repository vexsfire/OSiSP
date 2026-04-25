#define _DEFAULT_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include <sys/wait.h>
#include <termios.h>
#include <string.h>
#include <time.h>

struct termios orig_termios;

void reset_terminal_mode() {
    tcsetattr(0, TCSANOW, &orig_termios);
}

void set_conio_terminal_mode() {
    struct termios new_termios;
    tcgetattr(0, &orig_termios);
    memcpy(&new_termios, &orig_termios, sizeof(new_termios));
    atexit(reset_terminal_mode);
    new_termios.c_lflag &= ~(ICANON | ECHO);
    new_termios.c_cc[VMIN] = 0;
    new_termios.c_cc[VTIME] = 0;
    tcsetattr(0, TCSANOW, &new_termios);
}

int kbhit() {
    char ch;
    int n = read(0, &ch, 1);
    if (n > 0) return ch;
    return 0;
}

volatile sig_atomic_t alarm_triggered = 0;
void alarm_handler(int sig) {
    (void)sig;
    alarm_triggered = 1;
}

void child_process(int child_idx) {
    pid_t ppid = getppid();
    pid_t pid = getpid();

    sigset_t sigusr1_mask;
    sigemptyset(&sigusr1_mask);
    sigaddset(&sigusr1_mask, SIGUSR1);
    sigprocmask(SIG_BLOCK, &sigusr1_mask, NULL); 

    struct { int a; int b; } data;
    int stats[4] = {0}; 

    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = alarm_handler;
    sigaction(SIGALRM, &sa, NULL);

    while(1) {
        memset(stats, 0, sizeof(stats));
        for(int i = 0; i < 101; i++) {
            alarm_triggered = 0;
            ualarm(1000, 0); 
            
            while(!alarm_triggered) {
                data.a = 0; data.b = 0;
                data.a = 1; data.b = 1;
            }
            
            if (data.a == 0 && data.b == 0) stats[0]++;
            else if (data.a == 0 && data.b == 1) stats[1]++;
            else if (data.a == 1 && data.b == 0) stats[2]++;
            else if (data.a == 1 && data.b == 1) stats[3]++;
        }

        int sig;
        sigwait(&sigusr1_mask, &sig);

        printf("C_%02d | PPID: %d | PID: %d | {0,0}: %d, {0,1}: %d, {1,0}: %d, {1,1}: %d\r\n",
                child_idx, ppid, pid, stats[0], stats[1], stats[2], stats[3]);
        fflush(stdout);

        kill(ppid, SIGUSR2);
    }
}

int main(void) {
    set_conio_terminal_mode();

    sigset_t sigusr2_mask;
    sigemptyset(&sigusr2_mask);
    sigaddset(&sigusr2_mask, SIGUSR2);
    sigprocmask(SIG_BLOCK, &sigusr2_mask, NULL);

    pid_t children[100];
    int child_count = 0;
    int current_child = 0;

    printf("Управление: '+' - добавить, '-' - убрать, 'k' - убить всех, 'l' - список, 'q' - выход\r\n");

    while(1) {
        int c = kbhit();
        if (c == '+') {
            pid_t pid = fork();
            if (pid == 0) {
                child_process(child_count);
                exit(0);
            } else if (pid > 0) {
                children[child_count++] = pid;
                printf("[P] Создан C_%02d (PID: %d)\r\n", child_count - 1, pid);
            }
        } else if (c == '-') {
            if (child_count > 0) {
                pid_t p = children[--child_count];
                kill(p, SIGTERM);
                waitpid(p, NULL, 0);
                printf("[P] Удален C_%02d, осталось: %d\r\n", child_count, child_count);
                if (current_child >= child_count) current_child = 0;
            }
        } else if (c == 'l') {
            printf("[P] PID родителя: %d\r\n", getpid());
            for(int i = 0; i < child_count; i++) {
                printf("    C_%02d PID: %d\r\n", i, children[i]);
            }
        } 
        // ТОТ САМЫЙ БЛОК ДЛЯ СИМВОЛА 'k'
        else if (c == 'k') {
            for(int i = 0; i < child_count; i++) {
                kill(children[i], SIGTERM);
                waitpid(children[i], NULL, 0);
            }
            child_count = 0;
            current_child = 0;
            printf("[P] Все дочерние процессы успешно удалены.\r\n");
        } 
        else if (c == 'q') {
            for(int i = 0; i < child_count; i++) {
                kill(children[i], SIGTERM);
                waitpid(children[i], NULL, 0);
            }
            break;
        }

        if (child_count > 0) {
            if (current_child >= child_count) current_child = 0;
            kill(children[current_child], SIGUSR1);

            struct timespec ts = {0, 100000000}; 
            if (sigtimedwait(&sigusr2_mask, NULL, &ts) == SIGUSR2) {
                current_child = (current_child + 1) % child_count;
            }
        }
        usleep(10000); 
    }

    return 0;
}