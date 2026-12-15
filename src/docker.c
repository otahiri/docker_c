#include "docker.h"
#include <errno.h>
#include <fcntl.h>
#include <sched.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <sys/mount.h>
#include <sys/syscall.h>

static void write_file(const char* file_name, const char* data){
	int fd = open(file_name, O_WRONLY | O_CREAT);
	if (fd < 0 || write(fd, data, strlen(data)) < 1) {
		perror("write");
		_exit(1);
	}
	close(fd);
}

static void edit_files(const char* dir, const char* file, const char* data) {
	char path[2048];
	snprintf(path, sizeof path, "%s/%s", dir, file);
	write_file(path, data);
}

int run(char *const args[]){
	pid_t pid = fork();
	if (pid < 0){
		perror("fork");
		_exit(1);
	}
	if (pid == 0){
		execv(args[0], args);
		perror(args[0]);
		_exit(1);
	}
	int status;
	waitpid(pid, &status, 0);
	if (WIFEXITED(status)){
		printf("child with id %d done\n", pid);
		return  WEXITSTATUS(status);
	} else if (WIFSIGNALED(status)) {
		printf("child with id %d segfaulted\n", pid);
		return  128 + WTERMSIG(status);
	
	}
	return -1;
}

int child(void *args){
	struct args *a = args;
	char buf[64];
	write_file("/proc/self/setgroups", "deny");
	snprintf(buf, sizeof buf, "0 %d 1", a->gid);
	write_file("/proc/self/gid_map", buf);
	snprintf(buf, sizeof buf, "0 %d 1", a->uid);
	write_file("/proc/self/uid_map", buf);
	if (mount("none", "/", "none", MS_REC | MS_PRIVATE, NULL) < 0) {
		perror("/");
	};
	if (mount(a->user, a->user, "none", MS_REC | MS_BIND, NULL) < 0)
		perror(a->user);
	char file[64];
	snprintf(file, sizeof file, "./%s/proc", a->user);
	if (mount("proc", file, "proc", 0, NULL) < 0)
		perror(file);

	char root_cgroup[2048];
	char root_fs_cgroup[2048];
	snprintf(root_cgroup, sizeof root_cgroup, "/sys/fs/cgroup/user.slice/user-%d.slice/user@%d.service/%s", a->uid, a->uid, a->user);
	snprintf(root_fs_cgroup, sizeof root_fs_cgroup, "./%s/sys/fs", a->user);
	if (mkdir(root_fs_cgroup, 0755) < 0)
		perror("mkdir");
	snprintf(root_fs_cgroup, sizeof root_fs_cgroup, "%s/sys/fs/cgroup", a->user);
	if (mkdir(root_fs_cgroup, 0755) < 0)
		perror("mkdir");
	if (mkdir(root_cgroup, 0755) < 0)
		perror("mkdir user space");
	edit_files(root_fs_cgroup, "memory.max", "50MB");
	if (mount(root_cgroup, root_fs_cgroup, "none", MS_BIND, NULL) < 0)
		perror("mount cgroup");
	if (chdir(a->user)) {perror("chdir"); return 1;};
	syscall(SYS_pivot_root, ".", ".");
	umount2(".",  MNT_DETACH);
	if (chdir("/")) {perror("chroot"); return 1;}
	unlink("/etc/resolv.conf");
	int fd = open("/etc/resolv.conf", O_WRONLY | O_CREAT | O_TRUNC, 0644);
	char* ns = "nameserver 1.1.1.1\nnameserver 8.8.8.8\n";
	if (fd < 0 || write(fd, ns, strlen(ns)) < 1) {perror("write");}
	free(a->user);
	if (umount("/sys/fs/cgroup") < 0 && errno != EBUSY){
		perror("umount");
	}
	execv(a->cmd[0], a->cmd);
	perror("execv");
	return 1;
}

int main(int argc,char **argv)
{
	if (argc < 3) {
		printf("usage: %s rfs_tarball_path command\n", argv[0]);
		_exit(1);
	}

	int flags = CLONE_NEWNS | CLONE_NEWUSER | CLONE_NEWPID | CLONE_NEWUTS | SIGCHLD;
	char *user_file = mkdtemp(strdup("user_XXXXXX"));
	if (!user_file){perror("mkdtemp"); _exit(1);};

	char *stack = malloc(STACK_SIZE);
	if (!stack){perror("malloc"); _exit(1);}
	pid_t com = fork();
	if (com == 0)
	{
		execlp("tar", "tar", "-xf", argv[1], "-C", user_file, (char *)NULL);
	}
	waitpid(com, NULL, 0);
	struct args a = {
	.path = argv[1],
	.cmd = &argv[2],
	.uid = getuid(),
	.gid = getgid(),
	.user = user_file,
	};
	pid_t pid = clone(child, stack + STACK_SIZE, flags, &a);
	int status;
	waitpid(pid, &status, 0);
	free(stack);
	char command[100];
	snprintf(command, sizeof command, "rm -rf %s", user_file);
	char folder[2048];
	snprintf(folder, sizeof folder, "/sys/fs/cgroup/user.slice/user-%d.slice/user@%d.service/%s", a.uid, a.uid, user_file);
	if (rmdir(folder) < 0 && errno != EBUSY) 
		perror("rmdir");
	free(user_file);
	system(command);
	if (WIFEXITED(status)){
		printf("child with id %d done\n", pid);
		return  WEXITSTATUS(status);
	} else if (WIFSIGNALED(status)) {
		printf("child with id %d segfaulted\n", pid);
		return  WEXITSTATUS(status);
	
	}
}
