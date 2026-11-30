/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   docker.c                                           :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: otahiri- <otahiri-@student.1337.ma>        +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/30 19:12:44 by otahiri-          #+#    #+#             */
/*   Updated: 2026/11/30 19:12:46 by otahiri-         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#define _GNU_SOURCE
#include <sched.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#define STACK_SIZE (1024 * 1024)

void print_args(char**args){
	for (int i = 0; args[i]; i++)
		puts(args[i]);
}

int run_cmd(void *args){
	char **commands = (char **)args;
	// print_args(commands);
	char command[265];
	int len = snprintf(command, sizeof command, "%s%s", "/bin/", commands[0]);
	puts(command);
	if (len < 0 || len >= sizeof command){
		perror("command is too long");
		return  EXIT_FAILURE;
	}
	execv(command, commands);
	perror("execv");
	_exit(127);
	return 0;
}

int main(int argc,char **argv)
{
	if ( argc < 2){
		fprintf(stderr, "usage: %s [args]\n", argv[0]);
		return EXIT_SUCCESS;
	}
	void *commands = malloc(sizeof(char*) * argc);
	char* stack = malloc(STACK_SIZE);
	if (!commands || !stack){
		perror("malloc");
		return EXIT_FAILURE;
	}

	pid_t pid = clone(run_cmd, stack + STACK_SIZE, SIGCHLD,memcpy(commands, &argv[1],sizeof(char *) * argc));
	if (pid < 0){
		perror("clone");
		return EXIT_FAILURE;
	}
	int status;
	waitpid(pid, &status, 0);
	if (WIFEXITED(status))
		printf("hello this is process with pid %d status code: %d\n", pid, status);
	else if (WIFSIGNALED(status))
		printf("child %d killed by signal %d\n", pid, status);

	return  EXIT_SUCCESS;
}
