#include "parser.h"

#include <stdlib.h>
#include <string.h>

#define WHITESPACE " \t\n\r\v\f"

static size_t count_words(const char *line) {
    size_t count = 0;
    while (*line != '\0') {
        line += strspn(line, WHITESPACE);
        if (*line == '\0') break;
        count++;
        line += strcspn(line, WHITESPACE);
    }
    return count;
}

static int chain_operator(const char *word, size_t length, ChainOperator *op) {
    if (length == 1 && word[0] == ';') {
        *op = CHAIN_SEQUENCE;
    } else if (length == 2 && strncmp(word, "&&", 2) == 0) {
        *op = CHAIN_AND;
    } else if (length == 2 && strncmp(word, "||", 2) == 0) {
        *op = CHAIN_OR;
    } else if (length == 1 && word[0] == '|') {
        *op = CHAIN_PIPE;
    } else {
        return 0;
    }
    return 1;
}

void free_simple_command(SimpleCommand *command) {
    free(command->argv);
    free(command->storage);
    *command = (SimpleCommand){0};
}

static ParseResult parse_owned_command(char *storage, SimpleCommand *command) {
    *command = (SimpleCommand){.storage = storage};
    size_t words = count_words(storage);
    if (words == 0) {
        free_simple_command(command);
        return PARSE_INVALID_SYNTAX;
    }

    command->argv = calloc(words + 1, sizeof(*command->argv));
    if (command->argv == NULL) {
        free_simple_command(command);
        return PARSE_NO_MEMORY;
    }

    char *saveptr = NULL;
    for (char *word = strtok_r(storage, WHITESPACE, &saveptr);
         word != NULL;
         word = strtok_r(NULL, WHITESPACE, &saveptr)) {
        ChainOperator ignored;
        if (strcmp(word, "&") == 0 ||
            chain_operator(word, strlen(word), &ignored)) {
            free_simple_command(command);
            return PARSE_UNSUPPORTED_OPERATOR;
        }
        command->argv[command->argc++] = word;
    }
    return PARSE_OK;
}

ParseResult parse_simple_command(const char *line, SimpleCommand *command) {
    *command = (SimpleCommand){0};
    if (count_words(line) == 0) return PARSE_OK;
    char *storage = strdup(line);
    if (storage == NULL) return PARSE_NO_MEMORY;
    return parse_owned_command(storage, command);
}

static ParseResult append_command(const char *start, const char *end,
                                  CommandChain *chain) {
    char *storage = strndup(start, (size_t)(end - start));
    if (storage == NULL) return PARSE_NO_MEMORY;

    SimpleCommand command;
    ParseResult result = parse_owned_command(storage, &command);
    if (result == PARSE_OK) chain->commands[chain->count++] = command;
    return result;
}

static ParseResult split_chain(const char *line, CommandChain *chain) {
    const char *segment = line;
    const char *cursor = line;
    while (*cursor != '\0') {
        cursor += strspn(cursor, WHITESPACE);
        if (*cursor == '\0') break;

        const char *word = cursor;
        cursor += strcspn(cursor, WHITESPACE);
        size_t length = (size_t)(cursor - word);
        if (length == 1 && word[0] == '&') return PARSE_UNSUPPORTED_OPERATOR;

        ChainOperator op;
        if (chain_operator(word, length, &op)) {
            ParseResult result = append_command(segment, word, chain);
            if (result != PARSE_OK) return result;
            chain->operators[chain->count - 1] = op;
            segment = cursor;
        }
    }
    return append_command(segment, line + strlen(line), chain);
}

void free_command_chain(CommandChain *chain) {
    for (size_t i = 0; i < chain->count; i++)
        free_simple_command(&chain->commands[i]);
    free(chain->commands);
    free(chain->operators);
    *chain = (CommandChain){0};
}

ParseResult parse_command_chain(const char *line, CommandChain *chain) {
    *chain = (CommandChain){0};
    size_t words = count_words(line);
    if (words == 0) return PARSE_OK;

    chain->commands = calloc(words, sizeof(*chain->commands));
    chain->operators = calloc(words, sizeof(*chain->operators));
    if (chain->commands == NULL || chain->operators == NULL) {
        free_command_chain(chain);
        return PARSE_NO_MEMORY;
    }
    ParseResult result = split_chain(line, chain);
    if (result != PARSE_OK) free_command_chain(chain);
    return result;
}
