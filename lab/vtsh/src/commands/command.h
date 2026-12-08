#ifndef VTSH_COMMAND_H
#define VTSH_COMMAND_H

typedef enum {
    COMMAND_CONTINUE,
    COMMAND_EXIT,
} CommandAction;

CommandAction process_command(const char *line, int *last_status);

#endif
