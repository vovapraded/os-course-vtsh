#include "vtsh.h"

#include "commands/command.h"

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <unistd.h>

#define VTSH_PROMPT "vtsh> "
enum { EXECUTING, READING, INTERRUPTED };
static volatile sig_atomic_t input_state = EXECUTING;

const char *vtsh_prompt(void) {
    return VTSH_PROMPT;
}

static void handle_interrupt(int signo) {
    (void)signo;
    if (input_state != EXECUTING) {
        static const char new_prompt[] = "\n" VTSH_PROMPT;
        int saved_errno = errno;
        input_state = INTERRUPTED;
        (void)write(STDOUT_FILENO, new_prompt, sizeof(new_prompt) - 1);
        errno = saved_errno;
    }
}

static ssize_t read_command_line(char **line, size_t *capacity, int interactive,
                                 int *last_status) {
    if (interactive) {
        input_state = READING;
        fputs(vtsh_prompt(), stdout);
        fflush(stdout);
    }

    ssize_t length;
    for (;;) {
        length = getline(line, capacity, stdin);
        if (input_state != INTERRUPTED || !ferror(stdin) || errno != EINTR) {
            break;
        }
        clearerr(stdin);
    }
    if (input_state == INTERRUPTED) {
        *last_status = 128 + SIGINT;
    }
    input_state = EXECUTING;
    return length;
}

int vtsh_run(void) {
    char *line = NULL;
    size_t capacity = 0;
    int interactive = isatty(STDIN_FILENO);
    int result = EXIT_SUCCESS;
    int last_status = 0;

    /* A child may need the bytes immediately following the command's newline. */
    if (setvbuf(stdin, NULL, _IONBF, 0) != 0) {
        fputs("vtsh: cannot disable stdin buffering\n", stderr);
        return EXIT_FAILURE;
    }
    if (interactive) {
        struct sigaction interrupt = {.sa_handler = handle_interrupt};
        if (sigemptyset(&interrupt.sa_mask) == -1 ||
            sigaction(SIGINT, &interrupt, NULL) == -1) {
            perror("vtsh: SIGINT");
            return EXIT_FAILURE;
        }
    }

    for (;;) {
        ssize_t length = read_command_line(&line, &capacity, interactive, &last_status);
        if (length < 0) {
            if (ferror(stdin)) {
                perror("vtsh: getline");
                result = EXIT_FAILURE;
            } else {
                result = last_status;
            }
            break;
        }

        if (length > 0 && line[length - 1] == '\n') {
            line[length - 1] = '\0';
        }

        if (process_command(line, &last_status) == COMMAND_EXIT) {
            result = last_status;
            break;
        }
    }

    free(line);
    return result;
}
