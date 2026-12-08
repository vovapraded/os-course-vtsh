#ifndef VTSH_PARSER_H
#define VTSH_PARSER_H

#include <stddef.h>

typedef struct {
    char *storage;
    char **argv;
    size_t argc;
} SimpleCommand;

typedef enum {
    CHAIN_SEQUENCE,
    CHAIN_AND,
    CHAIN_OR,
    CHAIN_PIPE,
} ChainOperator;

typedef struct {
    SimpleCommand *commands;
    ChainOperator *operators;
    size_t count;
} CommandChain;

typedef enum {
    PARSE_OK,
    PARSE_INVALID_SYNTAX,
    PARSE_UNSUPPORTED_OPERATOR,
    PARSE_NO_MEMORY,
} ParseResult;

/* argv points into storage. Release both with free_simple_command(). */
ParseResult parse_simple_command(const char *line, SimpleCommand *command);
void free_simple_command(SimpleCommand *command);

/* operators[i] connects commands[i] to commands[i + 1]. */
ParseResult parse_command_chain(const char *line, CommandChain *chain);
void free_command_chain(CommandChain *chain);

#endif
