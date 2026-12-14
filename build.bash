#!/bin/bash

gcc src/model/*.c \
    src/view/*.c \
    src/controller/*.c \
    src/net/*.c \
    src/shared/*.c \
    -Iinclude -O3 \
    -o tetorisu-linux \
    -lraylib -lGL -lm -lpthread -ldl -lrt -lX11 -lenet
