#include "docker.h"
#include <unistd.h>

int run(char *const args[]) {
    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        _exit(1);
    }
    if (pid == 0) {
        execv(args[0], args);
        perror(args[0]);
        _exit(1);
    }
    int status;
    waitpid(pid, &status, 0);
    if (WIFEXITED(status)) {
        printf("child with id %d done\n", pid);
        return WEXITSTATUS(status);
    } else if (WIFSIGNALED(status)) {
        printf("child with id %d segfaulted\n", pid);
        return 128 + WTERMSIG(status);
    }
    return -1;
}

void clean_files(char *user_file) {
    char command[100];
    int uid = getuid();
    snprintf(command, sizeof command, "rm -rf %s", user_file);
    char folder[2048];
    snprintf(folder, sizeof folder,
             "/sys/fs/cgroup/user.slice/user-%d.slice/user@%d.service/%s", uid,
             uid, user_file);
    if (rmdir(folder) < 0 && errno != EBUSY) {
        perror("rmdir");
        _exit(1);
    }
    system(command);
}

int main(int argc, char **argv) {
    if (argc < 3) {
        printf("usage: %s rfs_tarball_path command\n", argv[0]);
        _exit(1);
    }

    char *user_file = mkdtemp(strdup("user_XXXXXX"));
    if (!user_file) {
        perror("mkdtemp");
        _exit(1);
    };

    char *stack = malloc(STACK_SIZE);
    if (!stack) {
        perror("malloc");
        _exit(1);
    }
    pid_t com = fork();
    if (com == 0) {
        execlp("tar", "tar", "-xf", argv[1], "-C", user_file, (char *)NULL);
    }
    waitpid(com, NULL, 0);
    pid_t pid = start_proc(stack, user_file, argv);
    int status;
    waitpid(pid, &status, 0);
    clean_files(user_file);
    free(stack);
    free(user_file);
    if (WIFEXITED(status)) {
        printf("child with id %d done\n", pid);
        return WEXITSTATUS(status);
    } else if (WIFSIGNALED(status)) {
        printf("child with id %d segfaulted\n", pid);
        return WEXITSTATUS(status);
    }
}
