#include "vtsh.h"

#include "commands/command.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <unistd.h>

const char* vtsh_prompt(void) {
  return "vtsh> ";
}

int vtsh_run(void) {
    char *line = NULL;
    size_t capacity = 0;
    int interactive = isatty(STDIN_FILENO);
    int result = EXIT_SUCCESS;
    int last_status = 0;

    if (interactive) {
        struct sigaction ignore_interrupt = {.sa_handler = SIG_IGN};
        if (sigemptyset(&ignore_interrupt.sa_mask) == -1 ||
            sigaction(SIGINT, &ignore_interrupt, NULL) == -1) {
            perror("vtsh: SIGINT");
            return EXIT_FAILURE;
        }
    }

    for (;;) {
        if (interactive) {
            fputs(vtsh_prompt(), stdout);
            fflush(stdout);
        }

        ssize_t length = getline(&line, &capacity, stdin);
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
