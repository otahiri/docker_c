#ifndef DOCKER_H
#define _GNU_SOURCE
#include <unistd.h>
#include <string.h>
#include <stdio.h>
#include <sys/types.h>
#include <fcntl.h>
#include <errno.h>
#include <sched.h>
#include <signal.h>
#include <stdbool.h>
#include <stdlib.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <linux/if_tun.h>
#define STACK_SIZE (1024 * 1024)

typedef struct {
	char *path;
	char **cmd;
	char* user;
	int gid;
	int uid;
	int *pipefd;
	char fs_cgroup[2048];
	char root_cgroup[2048];
}t_args;


int child(void *args);
void edit_files(const char *dir, const char *file, const char *data);
void write_file(const char *file_name, const char *data);
pid_t start_proc(char *stack, char* user_file, char **argv);

#endif // DEBUG
