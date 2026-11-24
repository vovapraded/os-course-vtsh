#define _GNU_SOURCE

#include "executor.h"

#include <errno.h>
#include <sched.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

enum { CHILD_STACK_SIZE = 1024 * 1024 };

static int child_main(void *argument) {
    const SimpleCommand *command = argument;

    struct sigaction default_interrupt = {.sa_handler = SIG_DFL};
    if (sigemptyset(&default_interrupt.sa_mask) == -1 ||
        sigaction(SIGINT, &default_interrupt, NULL) == -1) {
        perror("vtsh: SIGINT");
        _exit(1);
    }

    execv(command->argv[0], command->argv);

    int status = (errno == ENOENT || errno == ENOTDIR) ? 127 : 126;
    perror(command->argv[0]);
    _exit(status);
}

typedef struct {
    const SimpleCommand *command;
    int input_fd;
    int output_fd;
    int unused_fd;
} PipelineChild;

typedef struct {
    PipelineChild *children;
    char **stacks;
    pid_t *pids;
    size_t count;
    size_t started;
    int previous_read;
} PipelineRun;

static int pipeline_child_main(void *argument) {
    const PipelineChild *child = argument;
    if (child->input_fd != -1 && dup2(child->input_fd, STDIN_FILENO) == -1) {
        perror("vtsh: dup2");
        _exit(1);
    }
    if (child->output_fd != -1 && dup2(child->output_fd, STDOUT_FILENO) == -1) {
        perror("vtsh: dup2");
        _exit(1);
    }

    int fds[] = {child->input_fd, child->output_fd, child->unused_fd};
    for (size_t index = 0; index < 3; index++) {
        int fd = fds[index];
        if (fd != -1 && !(fd == STDIN_FILENO && child->input_fd != -1) &&
            !(fd == STDOUT_FILENO && child->output_fd != -1)) {
            close(fd);
        }
    }
    return child_main((void *)child->command);
}

static int wait_for_child(pid_t pid, int *wait_status) {
    pid_t waited;
    do {
        waited = waitpid(pid, wait_status, 0);
    } while (waited == -1 && errno == EINTR);
    if (waited == -1) {
        perror("vtsh: waitpid");
        return -1;
    }
    return 0;
}

static int status_from_wait(int wait_status) {
    if (WIFEXITED(wait_status)) {
        return WEXITSTATUS(wait_status);
    }
    if (WIFSIGNALED(wait_status)) {
        int signal_number = WTERMSIG(wait_status);
        if (signal_number == SIGINT && isatty(STDIN_FILENO)) {
            putchar('\n');
        }
        return 128 + signal_number;
    }
    return 1;
}

int run_external_command(const SimpleCommand *command) {
    char *stack = malloc(CHILD_STACK_SIZE);
    if (stack == NULL) {
        perror("vtsh: allocate child stack");
        return 1;
    }

    pid_t pid = clone(child_main, stack + CHILD_STACK_SIZE, SIGCHLD,
                      (void *)command);
    if (pid == -1) {
        perror("vtsh: clone");
        free(stack);
        return 1;
    }

    int wait_status;
    int wait_failed = wait_for_child(pid, &wait_status);
    free(stack);
    return wait_failed == -1 ? 1 : status_from_wait(wait_status);
}

static void close_previous_read(PipelineRun *pipeline) {
    if (pipeline->previous_read != -1) {
        close(pipeline->previous_read);
        pipeline->previous_read = -1;
    }
}

static void release_pipeline(PipelineRun *pipeline) {
    close_previous_read(pipeline);
    if (pipeline->stacks != NULL) {
        for (size_t index = 0; index < pipeline->count; index++) {
            free(pipeline->stacks[index]);
        }
    }
    free(pipeline->stacks);
    free(pipeline->pids);
    free(pipeline->children);
}

static int prepare_pipeline(PipelineRun *pipeline) {
    pipeline->children = calloc(pipeline->count, sizeof(*pipeline->children));
    if (pipeline->children == NULL) {
        perror("vtsh: allocate pipeline children");
        return -1;
    }
    pipeline->stacks = calloc(pipeline->count, sizeof(*pipeline->stacks));
    if (pipeline->stacks == NULL) {
        perror("vtsh: allocate pipeline stacks");
        return -1;
    }
    pipeline->pids = calloc(pipeline->count, sizeof(*pipeline->pids));
    if (pipeline->pids == NULL) {
        perror("vtsh: allocate pipeline pids");
        return -1;
    }
    for (size_t index = 0; index < pipeline->count; index++) {
        pipeline->stacks[index] = malloc(CHILD_STACK_SIZE);
        if (pipeline->stacks[index] == NULL) {
            perror("vtsh: allocate child stack");
            return -1;
        }
    }
    return 0;
}

static int launch_pipeline(PipelineRun *pipeline,
                           const SimpleCommand *commands) {
    for (size_t index = 0; index < pipeline->count; index++) {
        int next[2] = {-1, -1};
        if (index + 1 < pipeline->count && pipe(next) == -1) {
            perror("vtsh: pipe");
            return -1;
        }

        pipeline->children[index] = (PipelineChild){
            .command = &commands[index],
            .input_fd = pipeline->previous_read,
            .output_fd = next[1],
            .unused_fd = next[0],
        };
        pid_t pid = clone(pipeline_child_main,
                          pipeline->stacks[index] + CHILD_STACK_SIZE,
                          SIGCHLD, &pipeline->children[index]);
        if (pid == -1) {
            perror("vtsh: clone");
            if (next[0] != -1) {
                close(next[0]);
                close(next[1]);
            }
            return -1;
        }

        pipeline->pids[pipeline->started++] = pid;
        close_previous_read(pipeline);
        if (next[1] != -1) {
            close(next[1]);
        }
        pipeline->previous_read = next[0];
    }
    return 0;
}

static void abort_pipeline(PipelineRun *pipeline) {
    close_previous_read(pipeline);
    for (size_t index = 0; index < pipeline->started; index++) {
        kill(pipeline->pids[index], SIGKILL);
    }
    for (size_t index = 0; index < pipeline->started; index++) {
        int ignored_status;
        wait_for_child(pipeline->pids[index], &ignored_status);
    }
}

static int finish_pipeline(PipelineRun *pipeline) {
    int last_wait_status = 0;
    int wait_failed = 0;
    for (size_t index = 0; index < pipeline->started; index++) {
        int wait_status;
        if (wait_for_child(pipeline->pids[index], &wait_status) == -1) {
            wait_failed = 1;
        } else if (index + 1 == pipeline->count) {
            last_wait_status = wait_status;
        }
    }
    return wait_failed ? 1 : status_from_wait(last_wait_status);
}

int run_pipeline(const SimpleCommand *commands, size_t count) {
    if (count < 2) {
        return 1;
    }
    PipelineRun pipeline = {.count = count, .previous_read = -1};
    if (prepare_pipeline(&pipeline) == -1) {
        release_pipeline(&pipeline);
        return 1;
    }
    if (launch_pipeline(&pipeline, commands) == -1) {
        abort_pipeline(&pipeline);
        release_pipeline(&pipeline);
        return 1;
    }

    int result = finish_pipeline(&pipeline);
    release_pipeline(&pipeline);
    return result;
}
