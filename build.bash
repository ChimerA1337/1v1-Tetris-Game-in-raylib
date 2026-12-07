#!/bin/bash

gcc src/controller/main.c \
    src/model/*.c \
    src/view/*.c \
    src/controller/*.c \
    src/net/*.c \
    -Iinclude \
    -o tetorisu-linux \
    -lraylib -lGL -lm -lpthread -ldl -lrt -lX11 -lenet
