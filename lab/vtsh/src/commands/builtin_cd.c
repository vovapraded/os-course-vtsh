#include "builtins.h"

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static int change_directory(const SimpleCommand *command) {
    if (command->argc > 2) {
        fputs("vtsh: cd: too many arguments\n", stderr);
        return 2;
    }

    const char *path = command->argc == 2 ? command->argv[1] : getenv("HOME");
    if (path == NULL || *path == '\0') {
        fputs("vtsh: cd: HOME is not set\n", stderr);
        return 1;
    }
    if (chdir(path) == -1) {
        perror("vtsh: cd");
        return 1;
    }
    char *cwd = getcwd(NULL, 0);
    if (cwd == NULL || setenv("PWD", cwd, 1) == -1) {
        perror("vtsh: cd: PWD");
        unsetenv("PWD");
        free(cwd);
        return 1;
    }
    free(cwd);
    return 0;
}

CommandAction handle_cd(const SimpleCommand *command, int *last_status) {
    *last_status = change_directory(command);
    return COMMAND_CONTINUE;
}
