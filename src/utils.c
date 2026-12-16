#include "docker.h"

void write_file(const char *file_name, const char *data) {
    int fd = open(file_name, O_WRONLY | O_CREAT);
    if (fd < 0 || write(fd, data, strlen(data)) < 1) {
        perror("write");
        _exit(1);
    }
    close(fd);
}

void edit_files(const char *dir, const char *file, const char *data) {
    char path[2048];
    snprintf(path, sizeof path, "%s/%s", dir, file);
    write_file(path, data);
}

