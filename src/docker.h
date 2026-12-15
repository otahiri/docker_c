#ifndef DOCKER_H
#define _GNU_SOURCE
#include <unistd.h>
#include <string.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <fcntl.h>
#define STACK_SIZE (1024 * 1024)

struct args {
	char *path;
	char **cmd;
	char* user;
	int gid;
	int uid;
	int *pipefd;
	char* fs_cgroup;
	char* root_cgroup;
};


#endif // DEBUG
