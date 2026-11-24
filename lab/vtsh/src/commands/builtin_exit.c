#include "builtins.h"

#include <stdio.h>

CommandAction handle_exit(const SimpleCommand *command, int *last_status) {
    if (command->argc == 1) {
        return COMMAND_EXIT;
    }
    fputs("vtsh: exit: arguments are not supported yet\n", stderr);
    *last_status = 2;
    return COMMAND_CONTINUE;
}
