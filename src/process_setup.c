#include "docker.h"
#include <unistd.h>

void set_id(pid_t pid) {
    char buf[64];
    char path[64];

    snprintf(path, sizeof path, "/proc/%d/setgroups", pid);
    write_file(path, "deny");
    snprintf(buf, sizeof buf, "1000 %d 1", getgid());
    snprintf(path, sizeof path, "/proc/%d/gid_map", pid);
    write_file(path, buf);
    snprintf(path, sizeof path, "/proc/%d/uid_map", pid);
    snprintf(buf, sizeof buf, "1000 %d 1", getuid());
    write_file(path, buf);
}

t_args *creat_cgroup(int pid, int uid, char *user, char **arg) {
    t_args *a = malloc(sizeof(t_args));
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
pid_t start_proc(char *stack, char *user_file, char **argv) {

    int flags = CLONE_NEWNS | CLONE_NEWUSER | CLONE_NEWPID | CLONE_NEWUTS |
                CLONE_NEWNET | SIGCHLD;
    int pipefd[2];
    if (pipe(pipefd) < 0) {
        perror("pipe");
        _exit(1);
    }
    pid_t pid = clone(child, stack + STACK_SIZE, flags, pipefd);
	set_id(pid);
	char pid_str[15];
	snprintf(pid_str, sizeof pid_str, "%d", pid);
	pid_t net = fork();
	if (net == 0){
		execlp("pasta", "pasta", "--config-net", "-t", "2222", pid_str, (char*) NULL);
		perror("pasta");
		_exit(1);
	}
	int status;
	waitpid(net, &status, 0);
	if (!WIFEXITED(status) || WEXITSTATUS(status) != 0){
		fprintf(stderr, "could not setup network\n");
		_exit(1);
	}
    t_args *a = creat_cgroup(pid, getuid(), user_file, argv);
    close(pipefd[0]);
    if (write(pipefd[1], a, sizeof *a) < 0) {
        perror("write");
        _exit(1);
    }
    close(pipefd[1]);
    return pid;
}
