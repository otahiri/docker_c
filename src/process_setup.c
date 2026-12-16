#include "docker.h"
#include <unistd.h>

struct args *creat_cgroup(int pid, int uid, char *user, char **arg) {
    struct args *a = malloc(sizeof(struct args));
    snprintf(a->root_cgroup, sizeof a->root_cgroup,
             "/sys/fs/cgroup/user.slice/user-%d.slice/user@%d.service/%s", uid,
             uid, user);
    snprintf(a->fs_cgroup, sizeof a->fs_cgroup, "./%s/sys/fs", user);
    if (mkdir(a->fs_cgroup, 0755) < 0) {
        perror("mkdir");
        _exit(1);
    }
    char *test[19] = {"/bin/ls", a->fs_cgroup};
    snprintf(a->fs_cgroup, sizeof a->fs_cgroup, "%s/sys/fs/cgroup", user);
    if (mkdir(a->fs_cgroup, 0755) < 0) {
        perror("mkdir");
        _exit(1);
    }
    if (mkdir(a->root_cgroup, 0755) < 0) {
        perror("mkdir user space");
        _exit(1);
    }
    char num[15];
    snprintf(num, sizeof num, "%d", pid);
    edit_files(a->root_cgroup, "cgroup.procs", num);
    edit_files(a->root_cgroup, "memory.max", "50M");

    a->path = arg[1];
    a->cmd = &arg[2];
    a->uid = getuid();
    a->gid = getgid();
    a->user = user;
    return a;
}
pid_t start_proc(char *stack, char* user_file, char **argv){

    int flags = CLONE_NEWNS | CLONE_NEWUSER | CLONE_NEWPID | CLONE_NEWUTS | SIGCHLD;
    int pipefd[2];
    if (pipe(pipefd) < 0) {
        perror("pipe");
        _exit(1);
    }
    pid_t pid = clone(child, stack + STACK_SIZE, flags, pipefd);
    struct args *a = creat_cgroup(pid, getuid(), user_file, argv);
    close(pipefd[0]);
    if (write(pipefd[1], a, sizeof *a) < 0) {
        perror("write");
        _exit(1);
    }
    close(pipefd[1]);
	return pid;
}
