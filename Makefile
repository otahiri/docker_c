# ARGS="ls"
SRC := $(wildcard src/*.c)
all: run

run:
	cc $(SRC) -g -o docker

