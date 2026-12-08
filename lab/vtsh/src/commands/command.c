#include "builtins.h"
#include "command.h"
#include "executor.h"
#include "parser.h"

#include <stdio.h>
#include <string.h>

typedef CommandAction (*BuiltinHandler)(const SimpleCommand *, int *);

typedef struct {
    const char *name;
    BuiltinHandler handle;
} Builtin;

static const Builtin builtins[] = {
    {.name = "exit", .handle = handle_exit},
    {.name = "cd", .handle = handle_cd},
};

static BuiltinHandler find_builtin(const char *name) {
    size_t builtin_count = sizeof(builtins) / sizeof(builtins[0]);
    for (size_t index = 0; index < builtin_count; index++) {
        if (strcmp(name, builtins[index].name) == 0) {
            return builtins[index].handle;
        }
    }
    return NULL;
}

static CommandAction dispatch_command(const SimpleCommand *command,
                                      int *last_status) {
    BuiltinHandler builtin = find_builtin(command->argv[0]);
    if (builtin != NULL) {
        return builtin(command, last_status);
    }
    *last_status = run_external_command(command);
    return COMMAND_CONTINUE;
}

static int should_run(ChainOperator operator, int last_status) {
    return operator == CHAIN_SEQUENCE ||
           (operator == CHAIN_AND && last_status == 0) ||
           (operator == CHAIN_OR && last_status != 0);
}

static int has_builtin_in_pipeline(const CommandChain *chain) {
    for (size_t index = 0; index < chain->count; index++) {
        int in_pipeline =
            (index > 0 && chain->operators[index - 1] == CHAIN_PIPE) ||
            (index + 1 < chain->count && chain->operators[index] == CHAIN_PIPE);
        if (in_pipeline && find_builtin(chain->commands[index].argv[0]) != NULL) {
            return 1;
        }
    }
    return 0;
}

CommandAction process_command(const char *line, int *last_status) {
    CommandChain chain;
    ParseResult parsed = parse_command_chain(line, &chain);
    if (parsed != PARSE_OK) {
        if (parsed == PARSE_UNSUPPORTED_OPERATOR) {
            fputs("vtsh: syntax error: operators are not supported yet\n", stderr);
            *last_status = 2;
        } else if (parsed == PARSE_INVALID_SYNTAX) {
            fputs("vtsh: syntax error: expected a command\n", stderr);
            *last_status = 2;
        } else {
            perror("vtsh: parse command");
            *last_status = 1;
        }
        return COMMAND_CONTINUE;
    }

    if (has_builtin_in_pipeline(&chain)) {
        fputs("vtsh: syntax error: builtins cannot be used in pipelines\n", stderr);
        *last_status = 2;
        free_command_chain(&chain);
        return COMMAND_CONTINUE;
    }

    CommandAction action = COMMAND_CONTINUE;
    for (size_t first = 0; first < chain.count;) {
        size_t last = first;
        while (last + 1 < chain.count && chain.operators[last] == CHAIN_PIPE) {
            last++;
        }

        if (first == 0 || should_run(chain.operators[first - 1], *last_status)) {
            if (last > first) {
                *last_status = run_pipeline(&chain.commands[first], last - first + 1);
            } else {
                action = dispatch_command(&chain.commands[first], last_status);
                if (action == COMMAND_EXIT) {
                    break;
                }
            }
        }
        first = last + 1;
    }

    free_command_chain(&chain);
    return action;
}
