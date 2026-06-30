/*
 * Mini Shell - A custom command-line interpreter written in C
 * Features: builtin commands, external command execution via fork/exec,
 *           I/O redirection (> < >>), pipes (|), background execution (&),
 *           command history.
 *
 * Compile: gcc -o myshell shell.c
 * Run:     ./myshell
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <signal.h>

#define MAX_LINE 1024
#define MAX_ARGS 64
#define MAX_HISTORY 100
#define MAX_PIPE_CMDS 10

char *history[MAX_HISTORY];
int history_count = 0;

void add_to_history(char *line) {
    if (history_count < MAX_HISTORY) {
        history[history_count++] = strdup(line);
    } else {
        free(history[0]);
        for (int i = 1; i < MAX_HISTORY; i++) history[i - 1] = history[i];
        history[MAX_HISTORY - 1] = strdup(line);
    }
}

void print_history() {
    for (int i = 0; i < history_count; i++) {
        printf("%d  %s\n", i + 1, history[i]);
    }
}

/* Split a line into a single command's argv, also detecting redirection */
typedef struct {
    char *argv[MAX_ARGS];
    int argc;
    char *infile;
    char *outfile;
    int append; /* 1 if >> */
} Command;

void parse_command(char *segment, Command *cmd) {
    cmd->argc = 0;
    cmd->infile = NULL;
    cmd->outfile = NULL;
    cmd->append = 0;

    char *token = strtok(segment, " \t\n");
    while (token != NULL) {
        if (strcmp(token, ">") == 0) {
            token = strtok(NULL, " \t\n");
            cmd->outfile = token;
            cmd->append = 0;
        } else if (strcmp(token, ">>") == 0) {
            token = strtok(NULL, " \t\n");
            cmd->outfile = token;
            cmd->append = 1;
        } else if (strcmp(token, "<") == 0) {
            token = strtok(NULL, " \t\n");
            cmd->infile = token;
        } else {
            cmd->argv[cmd->argc++] = token;
        }
        token = strtok(NULL, " \t\n");
    }
    cmd->argv[cmd->argc] = NULL;
}

/* Run a single command (with optional redirection), used for pipe stages too */
void execute_single(Command *cmd, int in_fd, int out_fd) {
    if (cmd->argc == 0) return;

    pid_t pid = fork();
    if (pid == 0) {
        /* Child process */
        if (in_fd != -1) {
            dup2(in_fd, STDIN_FILENO);
            close(in_fd);
        }
        if (out_fd != -1) {
            dup2(out_fd, STDOUT_FILENO);
            close(out_fd);
        }
        if (cmd->infile) {
            int fd = open(cmd->infile, O_RDONLY);
            if (fd < 0) { perror("open infile"); exit(1); }
            dup2(fd, STDIN_FILENO);
            close(fd);
        }
        if (cmd->outfile) {
            int flags = O_WRONLY | O_CREAT | (cmd->append ? O_APPEND : O_TRUNC);
            int fd = open(cmd->outfile, flags, 0644);
            if (fd < 0) { perror("open outfile"); exit(1); }
            dup2(fd, STDOUT_FILENO);
            close(fd);
        }
        execvp(cmd->argv[0], cmd->argv);
        fprintf(stderr, "myshell: command not found: %s\n", cmd->argv[0]);
        exit(127);
    } else if (pid > 0) {
        if (in_fd != -1) close(in_fd);
        if (out_fd != -1) close(out_fd);
        int status;
        waitpid(pid, &status, 0);
    } else {
        perror("fork");
    }
}

/* Handle a full line that may contain pipes and a trailing & for background */
void execute_line(char *line) {
    int background = 0;
    char *amp = strrchr(line, '&');
    if (amp != NULL && *(amp + 1) == '\0') {
        background = 1;
        *amp = '\0';
    }

    /* Split by pipes */
    char *segments[MAX_PIPE_CMDS];
    int seg_count = 0;
    char *seg = strtok(line, "|");
    while (seg != NULL && seg_count < MAX_PIPE_CMDS) {
        segments[seg_count++] = seg;
        seg = strtok(NULL, "|");
    }

    if (seg_count == 1) {
        Command cmd;
        parse_command(segments[0], &cmd);
        if (cmd.argc == 0) return;

        /* Builtins */
        if (strcmp(cmd.argv[0], "cd") == 0) {
            char *dir = cmd.argv[1] ? cmd.argv[1] : getenv("HOME");
            if (chdir(dir) != 0) perror("cd");
            return;
        }
        if (strcmp(cmd.argv[0], "exit") == 0) {
            printf("Exiting myshell. Bye!\n");
            exit(0);
        }
        if (strcmp(cmd.argv[0], "history") == 0) {
            print_history();
            return;
        }

        if (background) {
            pid_t pid = fork();
            if (pid == 0) {
                if (cmd.infile) {
                    int fd = open(cmd.infile, O_RDONLY);
                    dup2(fd, STDIN_FILENO); close(fd);
                }
                if (cmd.outfile) {
                    int flags = O_WRONLY | O_CREAT | (cmd.append ? O_APPEND : O_TRUNC);
                    int fd = open(cmd.outfile, flags, 0644);
                    dup2(fd, STDOUT_FILENO); close(fd);
                }
                execvp(cmd.argv[0], cmd.argv);
                fprintf(stderr, "myshell: command not found: %s\n", cmd.argv[0]);
                exit(127);
            } else {
                printf("[background pid %d]\n", pid);
            }
        } else {
            execute_single(&cmd, -1, -1);
        }
        return;
    }

    /* Multiple commands connected by pipes */
    int pipes[MAX_PIPE_CMDS - 1][2];
    for (int i = 0; i < seg_count - 1; i++) {
        if (pipe(pipes[i]) < 0) { perror("pipe"); return; }
    }

    for (int i = 0; i < seg_count; i++) {
        Command cmd;
        parse_command(segments[i], &cmd);

        int in_fd = (i == 0) ? -1 : pipes[i - 1][0];
        int out_fd = (i == seg_count - 1) ? -1 : pipes[i][1];

        pid_t pid = fork();
        if (pid == 0) {
            if (in_fd != -1) { dup2(in_fd, STDIN_FILENO); }
            if (out_fd != -1) { dup2(out_fd, STDOUT_FILENO); }
            for (int j = 0; j < seg_count - 1; j++) {
                close(pipes[j][0]);
                close(pipes[j][1]);
            }
            if (cmd.infile) {
                int fd = open(cmd.infile, O_RDONLY);
                dup2(fd, STDIN_FILENO); close(fd);
            }
            if (cmd.outfile) {
                int flags = O_WRONLY | O_CREAT | (cmd.append ? O_APPEND : O_TRUNC);
                int fd = open(cmd.outfile, flags, 0644);
                dup2(fd, STDOUT_FILENO); close(fd);
            }
            execvp(cmd.argv[0], cmd.argv);
            fprintf(stderr, "myshell: command not found: %s\n", cmd.argv[0]);
            exit(127);
        }
    }

    for (int i = 0; i < seg_count - 1; i++) {
        close(pipes[i][0]);
        close(pipes[i][1]);
    }
    for (int i = 0; i < seg_count; i++) {
        wait(NULL);
    }
}

int main() {
    char line[MAX_LINE];
    char cwd[1024];

    printf("=== Mini Shell (myshell) ===\n");
    printf("Type 'exit' to quit, 'history' to view command history.\n\n");

    while (1) {
        if (getcwd(cwd, sizeof(cwd)) != NULL) {
            printf("myshell:%s$ ", cwd);
        } else {
            printf("myshell$ ");
        }
        fflush(stdout);

        if (fgets(line, MAX_LINE, stdin) == NULL) {
            printf("\n");
            break;
        }

        /* Skip empty lines */
        char *trimmed = line;
        while (*trimmed == ' ' || *trimmed == '\t') trimmed++;
        if (trimmed[0] == '\n' || trimmed[0] == '\0') continue;

        add_to_history(line);

        char line_copy[MAX_LINE];
        strncpy(line_copy, line, MAX_LINE);
        execute_line(line_copy);
    }

    for (int i = 0; i < history_count; i++) free(history[i]);
    return 0;
}
