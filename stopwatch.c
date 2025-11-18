// stopwatch.c
// Compile: gcc -O2 -std=c11 -Wall -Wextra -o stopwatch stopwatch.c

#include <stdio.h>
#include <stdlib.h>
#include <termios.h>
#include <unistd.h>
#include <fcntl.h>
#include <time.h>
#include <signal.h>
#include <string.h>

static struct termios orig_termios;
static int show_ms = 1; // milliseconds enabled by default

static void restore_terminal(void) {
    tcsetattr(STDIN_FILENO, TCSANOW, &orig_termios);
    printf("\033[?25h"); // show cursor
    fflush(stdout);
}

static void on_signal(int signo) {
    (void)signo;
    restore_terminal();
    printf("\n");
    _Exit(128 + (signo & 0xFF));
}

static int set_nonblocking(int fd) {
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags == -1) return -1;
    return fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}

static void enable_raw_mode(void) {
    if (tcgetattr(STDIN_FILENO, &orig_termios) == -1) {
        perror("tcgetattr");
        exit(1);
    }
    atexit(restore_terminal);

    struct termios raw = orig_termios;
    raw.c_lflag &= ~(ECHO | ICANON);
    raw.c_cc[VMIN] = 0;
    raw.c_cc[VTIME] = 0;
    if (tcsetattr(STDIN_FILENO, TCSANOW, &raw) == -1) {
        perror("tcsetattr");
        exit(1);
    }

    printf("\033[?25l"); // hide cursor
    fflush(stdout);

    if (set_nonblocking(STDIN_FILENO) == -1) {
        perror("fcntl");
        restore_terminal();
        exit(1);
    }
}

static long long ts_to_ns(const struct timespec *t) {
    return (long long)t->tv_sec * 1000000000LL + (long long)t->tv_nsec;
}

int main(int argc, char *argv[]) {
    // parse flags
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-s") == 0 || strcmp(argv[i], "--seconds") == 0) {
            show_ms = 0;
        } else if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            printf("Usage: %s [OPTIONS]\n\n", argv[0]);
            printf("Options:\n");
            printf("  -s, --seconds   Show only HH:MM:SS (disable milliseconds)\n");
            printf("  -h, --help      Show this help message\n");
            return 0;
        } else {
            fprintf(stderr, "Unknown option: %s\n", argv[i]);
            return 1;
        }
    }

    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);
    signal(SIGHUP, on_signal);

    enable_raw_mode();

    puts("Stopwatch started. Press 'p' (or SPACE) to pause/resume, 'q' to quit.");

    struct timespec last;
    clock_gettime(CLOCK_MONOTONIC, &last);

    long long acc_ns = 0;
    int paused = 0;
    char buf[32];

    while (1) {
        ssize_t n = read(STDIN_FILENO, buf, sizeof(buf));
        if (n > 0) {
            for (ssize_t i = 0; i < n; ++i) {
                char c = buf[i];
                if (c == 'p' || c == 'P' || c == ' ') {
                    if (!paused) {
                        struct timespec now;
                        clock_gettime(CLOCK_MONOTONIC, &now);
                        acc_ns += ts_to_ns(&now) - ts_to_ns(&last);
                        paused = 1;
                    } else {
                        clock_gettime(CLOCK_MONOTONIC, &last);
                        paused = 0;
                    }
                } else if (c == 'q' || c == 'Q') {
                    if (!paused) {
                        struct timespec now;
                        clock_gettime(CLOCK_MONOTONIC, &now);
                        acc_ns += ts_to_ns(&now) - ts_to_ns(&last);
                    }
                    restore_terminal();

                    long long total_ms = acc_ns / 1000000LL;
                    int ms = (int)(total_ms % 1000);
                    long long total_s = total_ms / 1000;
                    int s = (int)(total_s % 60);
                    long long total_m = total_s / 60;
                    int m = (int)(total_m % 60);
                    long long h = total_m / 60;

                    if (show_ms)
                        printf("\nStopped. Final time: %02lld:%02d:%02d.%03d\n", h, m, s, ms);
                    else
                        printf("\nStopped. Final time: %02lld:%02d:%02d\n", h, m, s);
                    return 0;
                }
            }
        }

        long long elapsed_ns;
        if (!paused) {
            struct timespec now;
            clock_gettime(CLOCK_MONOTONIC, &now);
            elapsed_ns = acc_ns + (ts_to_ns(&now) - ts_to_ns(&last));
        } else {
            elapsed_ns = acc_ns;
        }

        long long total_ms = elapsed_ns / 1000000LL;
        int ms = (int)(total_ms % 1000);
        long long total_s = total_ms / 1000;
        int s = (int)(total_s % 60);
        long long total_m = total_s / 60;
        int m = (int)(total_m % 60);
        long long h = total_m / 60;

        printf("\r\033[KElapsed: ");
        if (show_ms)
            printf("%02lld:%02d:%02d.%03d %s", h, m, s, ms, paused ? "[PAUSED]" : "");
        else
            printf("%02lld:%02d:%02d %s", h, m, s, paused ? "[PAUSED]" : "");
        fflush(stdout);

        struct timespec req = {0, 50 * 1000000L};
        nanosleep(&req, NULL);
    }

    restore_terminal();
    return 0;
}

