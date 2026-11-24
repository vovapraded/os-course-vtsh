#ifndef VTSH_BUILTINS_H
#define VTSH_BUILTINS_H

#include "command.h"
#include "parser.h"

CommandAction handle_exit(const SimpleCommand *command, int *last_status);
CommandAction handle_cd(const SimpleCommand *command, int *last_status);

#endif
