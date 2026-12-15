#include "docker.h"
#include <errno.h>
#include <fcntl.h>
#include <sched.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

static void write_file(const char *file_name, const char *data) {
    int fd = open(file_name, O_WRONLY | O_CREAT);
    if (fd < 0 || write(fd, data, strlen(data)) < 1) {
        perror("write");
        _exit(1);
    }
    close(fd);
}

static void edit_files(const char *dir, const char *file, const char *data) {
    char path[2048];
    snprintf(path, sizeof path, "%s/%s", dir, file);
    write_file(path, data);
}
struct args *creat_cgroup(int pid, int uid, char *user, char **arg) {
    char root_cgroup[2048];
    char root_fs_cgroup[2048];
    snprintf(root_cgroup, sizeof root_cgroup,
             "/sys/fs/cgroup/user.slice/user-%d.slice/user@%d.service/%s", uid,
             uid, user);
    snprintf(root_fs_cgroup, sizeof root_fs_cgroup, "./%s/sys/fs", user);
    if (mkdir(root_fs_cgroup, 0755) < 0) {
        perror("mkdir");
        _exit(1);
    }
    char *test[19] = {"/bin/ls", root_fs_cgroup};
    snprintf(root_fs_cgroup, sizeof root_fs_cgroup, "%s/sys/fs/cgroup", user);
    if (mkdir(root_fs_cgroup, 0755) < 0) {
        perror("mkdir");
        _exit(1);
    }
    if (mkdir(root_cgroup, 0755) < 0) {
        perror("mkdir user space");
        _exit(1);
    }
    char num[15];
    snprintf(num, sizeof num, "%d", pid);
    edit_files(root_cgroup, "cgroup.procs", num);
    edit_files(root_cgroup, "memory.max", "50MB");
    struct args *a = malloc(sizeof(struct args));

    a->path = arg[1];
    a->cmd = &arg[2];
    a->uid = getuid();
    a->gid = getgid();
    a->user = user;
    return a;
}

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

int child(void *args) {
    int *pipefd = (int *)args;
    close(pipefd[1]);
    char buf[64];
    struct args *a;
    if (read(pipefd[0], a, sizeof(struct args)) != sizeof(struct args)) {
        perror("read");
        _exit(1);
    }
    write_file("/proc/self/setgroups", "deny");
    snprintf(buf, sizeof buf, "0 %d 1", a->gid);
    write_file("/proc/self/gid_map", buf);
    snprintf(buf, sizeof buf, "0 %d 1", a->uid);
    write_file("/proc/self/uid_map", buf);
    if (mount("none", "/", "none", MS_REC | MS_PRIVATE, NULL) < 0) {
        perror("/");
        _exit(1);
    };
    if (mount(a->user, a->user, "none", MS_REC | MS_BIND, NULL) < 0) {
        perror(a->user);
        _exit(1);
    }
    char file[64];
    snprintf(file, sizeof file, "./%s/proc", a->user);
    if (mount("proc", file, "proc", 0, NULL) < 0) {
        perror(file);
        _exit(1);
    }

    if (mount(a->root_cgroup, a->fs_cgroup, "none", MS_BIND, NULL) < 0) {
        perror("mount cgroup");
        _exit(1);
    }
    if (chdir(a->user)) {
        perror("chdir");
        return 1;
    };
    syscall(SYS_pivot_root, ".", ".");
    umount2(".", MNT_DETACH);
    if (chdir("/")) {
        perror("chroot");
        return 1;
    }
    unlink("/etc/resolv.conf");
    int fd = open("/etc/resolv.conf", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    char *ns = "nameserver 1.1.1.1\nnameserver 8.8.8.8\n";
    if (fd < 0 || write(fd, ns, strlen(ns)) < 1) {
        perror("write");
    }
    free(a->user);
    if (umount("/sys/fs/cgroup") < 0 && errno != EBUSY) {
        perror("umount");
    }
    execv(a->cmd[0], a->cmd);
    perror("execv");
    return 1;
}

int main(int argc, char **argv) {
    if (argc < 3) {
        printf("usage: %s rfs_tarball_path command\n", argv[0]);
        _exit(1);
    }

    int flags =
        CLONE_NEWNS | CLONE_NEWUSER | CLONE_NEWPID | CLONE_NEWUTS | SIGCHLD;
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
    int pipefd[2];
    if (pipe(pipefd) < 0) {
        perror("pipe");
        _exit(1);
    }
    pid_t pid = clone(child, stack + STACK_SIZE, flags, pipefd);
    struct args *a = creat_cgroup(pid, getuid(), user_file, argv);
    close(pipefd[0]);
    if (write(pipefd[1], &a, sizeof(pid_t)) < 0) {
        perror("write");
        _exit(1);
    }
    close(pipefd[1]);
    int status;
    waitpid(pid, &status, 0);
    int uid = getuid();
    free(stack);
    char command[100];
    snprintf(command, sizeof command, "rm -rf %s", user_file);
    char folder[2048];
    snprintf(folder, sizeof folder,
             "/sys/fs/cgroup/user.slice/user-%d.slice/user@%d.service/%s",
             uid, uid, user_file);
    if (rmdir(folder) < 0 && errno != EBUSY) {
        perror("rmdir");
        _exit(1);
    }
    free(user_file);
    system(command);
    if (WIFEXITED(status)) {
        printf("child with id %d done\n", pid);
        return WEXITSTATUS(status);
    } else if (WIFSIGNALED(status)) {
        printf("child with id %d segfaulted\n", pid);
        return WEXITSTATUS(status);
    }
}
