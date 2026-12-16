# docker_c
## introduction
docker containers are simply processes that specific namespaces to isolate themselves from the host process.
some notable name spaces or:
### file system:
simply put the process gets a copy of the main process mount table it can then mount its own stuff like procs dev etc...
### PID:
this makes the process clone the pid (process id) of its parent, so if you look at the pid of the child it will say it is pid 1, this makes it possible to run stuff inside the process as a root.
### files:
this is the file descriptor table, so the process cannot see the open files of its parent

another aspect of the docker containers is that you can set the resources it can use this is done by creating a cgroup directory assigning it to the child process by  writing the child pid into the cgroup.procs file and setting the limit to any resource and then mounting it.
(note that you cannot set cgroup resources for a process after mouting it, this can cause huge issues, so it is always in the order mentioned above).
## instructions
to run the program you must have a minimal rootfs in  a tar format in the directory.
first run:
```
make
```

this create a binary called docker
to use this binary  you must do:
```
./docker PATH_TO_ROOTFS COMMAND
```

this will create the container in the current directory and run the command
