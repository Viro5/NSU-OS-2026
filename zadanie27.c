
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <errno.h>

int wait_for(pid_t pid, int *status) {
    while (waitpid(pid, status, 0) == -1) {
        if (errno != EINTR) {
            perror("waitpid");
            return -1;
        }
    }
    return 0;
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <filename>\n", argv[0]);
        return 1;
    }

    int fd = open(argv[1], O_RDONLY);
    if (fd == -1) {
        perror("open");
        return 1;
    }

    int pipefd[2];

    if (pipe(pipefd) == -1) {
        perror("pipe");
        close(fd);
        return 1;
    }

    pid_t grep_pid = fork();

    if (grep_pid == -1) {
        perror("fork");
        close(fd);
        close(pipefd[0]);
        close(pipefd[1]);
        return 1;
    }

    if (grep_pid == 0) {
        close(pipefd[0]);

        if (dup2(fd, STDIN_FILENO) == -1 ||
            dup2(pipefd[1], STDOUT_FILENO) == -1) {
            perror("dup2");
            _exit(1);
        }

        close(fd);
        close(pipefd[1]);

        execlp("grep", "grep", "^$", (char *)NULL);

        perror("execlp grep");
        _exit(127);
    }

    pid_t wc_pid = fork();

    if (wc_pid == -1) {
        perror("fork");
        close(fd);
        close(pipefd[0]);
        close(pipefd[1]);
        waitpid(grep_pid, NULL, 0);
        return 1;
    }

    if (wc_pid == 0) {
        close(pipefd[1]);

        if (dup2(pipefd[0], STDIN_FILENO) == -1) {
            perror("dup2");
            _exit(1);
        }

        close(pipefd[0]);
        close(fd);

        execlp("wc", "wc", "-l", (char *)NULL);

        perror("execlp wc");
        _exit(127);
    }

    close(fd);
    close(pipefd[0]);
    close(pipefd[1]);

    int grep_status;
    int wc_status;

    if (wait_for(wc_pid, &wc_status) == -1 ||
        wait_for(grep_pid, &grep_status) == -1) {
        return 1;
    }

    if (!WIFEXITED(wc_status) || WEXITSTATUS(wc_status) != 0) {
        fprintf(stderr, "wc failed\n");
        return 1;
    }

    if (!WIFEXITED(grep_status) || WEXITSTATUS(grep_status) > 1) {
        fprintf(stderr, "grep failed\n");
        return 1;
    }

    return 0;
}
