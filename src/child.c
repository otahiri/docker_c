#include "docker.h"
#include <net/if.h>

void bind_tun(char *cwd) {
	char target_dir[2048];
	char target_dev[2048];
	snprintf(target_dir, sizeof target_dir, "%s/dev/net", cwd);
	snprintf(target_dev, sizeof target_dev, "%s/dev/net/tun", cwd);
	if ( mkdir(target_dir, 0755) < 0){
		perror("mkdir");
		_exit(1);
	}
	int fd = open(target_dev, O_WRONLY |O_CREAT);
	if (fd < 0){
		perror("open");
		_exit(1);
	}
	if (mount("/dev/net/tun", target_dev, NULL, MS_BIND, NULL) < 0){
		perror("mount");
		_exit(1);
	};
}

void register_tap(){
	struct ifreq *l;
}

void set_id(t_args *a) {
    char buf[64];
    write_file("/proc/self/setgroups", "deny");
    snprintf(buf, sizeof buf, "0 %d 1", a->gid);
    write_file("/proc/self/gid_map", buf);
    snprintf(buf, sizeof buf, "0 %d 1", a->uid);
    write_file("/proc/self/uid_map", buf);
}

void mount_proc(t_args *a) {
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
}

void chroot_setup(t_args *a) {
    if (chdir(a->user)) {
        perror("chdir");
        _exit(1);
    };
    syscall(SYS_pivot_root, ".", ".");
    umount2(".", MNT_DETACH);
    if (chdir("/")) {
        perror("chroot");
        _exit(1);
    }
}

void set_dns() {
    unlink("/etc/resolv.conf");
    int fd = open("/etc/resolv.conf", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    char *ns = "nameserver 1.1.1.1\nnameserver 8.8.8.8\n";
    if (fd < 0 || write(fd, ns, strlen(ns)) < 1) {
        perror("write");
    }
}

int child(void *args) {
    int *pipefd = (int *)args;
    close(pipefd[1]);
    t_args a;
    int res = read(pipefd[0], &a, sizeof(t_args));
    if (res != sizeof(t_args)) {
        perror("read");
        _exit(1);
    }
    close(pipefd[0]);
    set_id(&a);
	bind_tun(a.user);
    mount_proc(&a);
    chroot_setup(&a);
    set_dns();
    sethostname(a.user, strlen(a.user));
    free(a.user);
    if (umount("/sys/fs/cgroup") < 0 && errno != EBUSY) {
        perror("umount");
    }
    execv(a.cmd[0], a.cmd);
    perror("execv");
    return 1;
}
