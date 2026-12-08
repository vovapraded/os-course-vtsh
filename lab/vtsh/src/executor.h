#ifndef VTSH_EXECUTOR_H
#define VTSH_EXECUTOR_H

#include "parser.h"

int run_external_command(const SimpleCommand *command);
int run_pipeline(const SimpleCommand *commands, size_t count);

#endif
