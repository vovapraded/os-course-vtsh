#include "parser.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

static size_t count_words(const char *line) {
    size_t count = 0;
    const char *cursor = line;

    while (*cursor != '\0') {
        while (isspace((unsigned char)*cursor)) {
            cursor++;
        }
        if (*cursor == '\0') {
            break;
        }

        count++;
        while (*cursor != '\0' && !isspace((unsigned char)*cursor)) {
            cursor++;
        }
    }
    return count;
}

static int is_operator(const char *word) {
    return strcmp(word, ";") == 0 || strcmp(word, "&&") == 0 ||
           strcmp(word, "||") == 0 || strcmp(word, "|") == 0 ||
           strcmp(word, "&") == 0;
}

ParseResult parse_simple_command(const char *line, SimpleCommand *command) {
    *command = (SimpleCommand){0};
    size_t word_count = count_words(line);
    if (word_count == 0) {
        return PARSE_OK;
    }

    command->storage = strdup(line);
    if (command->storage == NULL) {
        return PARSE_NO_MEMORY;
    }
    command->argv = calloc(word_count + 1, sizeof(*command->argv));
    if (command->argv == NULL) {
        free_simple_command(command);
        return PARSE_NO_MEMORY;
    }

    char *cursor = command->storage;
    while (*cursor != '\0') {
        while (isspace((unsigned char)*cursor)) {
            cursor++;
        }
        if (*cursor == '\0') {
            break;
        }

        command->argv[command->argc++] = cursor;
        while (*cursor != '\0' && !isspace((unsigned char)*cursor)) {
            cursor++;
        }
        if (*cursor != '\0') {
            *cursor++ = '\0';
        }
    }

    for (size_t index = 0; index < command->argc; index++) {
        if (is_operator(command->argv[index])) {
            free_simple_command(command);
            return PARSE_UNSUPPORTED_OPERATOR;
        }
    }
    return PARSE_OK;
}

void free_simple_command(SimpleCommand *command) {
    free(command->argv);
    free(command->storage);
    *command = (SimpleCommand){0};
}

static int chain_operator(const char *word, ChainOperator *operator) {
    if (strcmp(word, ";") == 0) {
        *operator = CHAIN_SEQUENCE;
    } else if (strcmp(word, "&&") == 0) {
        *operator = CHAIN_AND;
    } else if (strcmp(word, "||") == 0) {
        *operator = CHAIN_OR;
    } else if (strcmp(word, "|") == 0) {
        *operator = CHAIN_PIPE;
    } else {
        return 0;
    }
    return 1;
}

static ParseResult append_command(const char *segment, CommandChain *chain) {
    SimpleCommand command;
    ParseResult result = parse_simple_command(segment, &command);
    if (result != PARSE_OK) {
        return result;
    }
    if (command.argc == 0) {
        free_simple_command(&command);
        return PARSE_INVALID_SYNTAX;
    }
    chain->commands[chain->count++] = command;
    return PARSE_OK;
}

static ParseResult split_chain(char *storage, CommandChain *chain) {
    char *segment = storage;
    char *cursor = storage;

    while (*cursor != '\0') {
        while (isspace((unsigned char)*cursor)) {
            cursor++;
        }
        if (*cursor == '\0') {
            break;
        }

        char *word = cursor;
        while (*cursor != '\0' && !isspace((unsigned char)*cursor)) {
            cursor++;
        }
        char separator = *cursor;
        *cursor = '\0';

        if (strcmp(word, "&") == 0) {
            return PARSE_UNSUPPORTED_OPERATOR;
        }
        ChainOperator operator;
        if (chain_operator(word, &operator)) {
            *word = '\0';
            *cursor = separator;
            ParseResult result = append_command(segment, chain);
            if (result != PARSE_OK) {
                return result;
            }
            chain->operators[chain->count - 1] = operator;
            segment = cursor;
        } else {
            *cursor = separator;
        }
    }
    return append_command(segment, chain);
}

ParseResult parse_command_chain(const char *line, CommandChain *chain) {
    *chain = (CommandChain){0};
    size_t word_count = count_words(line);
    if (word_count == 0) {
        return PARSE_OK;
    }

    chain->commands = calloc(word_count, sizeof(*chain->commands));
    chain->operators = calloc(word_count, sizeof(*chain->operators));
    char *storage = strdup(line);
    if (chain->commands == NULL || chain->operators == NULL || storage == NULL) {
        free(storage);
        free_command_chain(chain);
        return PARSE_NO_MEMORY;
    }

    ParseResult result = split_chain(storage, chain);
    free(storage);
    if (result != PARSE_OK) {
        free_command_chain(chain);
    }
    return result;
}

void free_command_chain(CommandChain *chain) {
    for (size_t index = 0; index < chain->count; index++) {
        free_simple_command(&chain->commands[index]);
    }
    free(chain->commands);
    free(chain->operators);
    *chain = (CommandChain){0};
}
