#!/bin/bash

LIBS="-lraylib -lGL -lm -lpthread -ldl -lrt -lX11 -lenet"
CURL_DEF=""
CURL_LINK=""
for cand in /usr/lib/x86_64-linux-gnu/libcurl.so /usr/lib64/libcurl.so /usr/local/lib/libcurl.so /usr/lib/libcurl.so; do
    if [ -e "$cand" ]; then CURL_LINK="-lcurl"; break; fi
done
if [ -z "$CURL_LINK" ] && [ -e /usr/lib/x86_64-linux-gnu/libcurl.so.4 ]; then
    CURL_LINK="/usr/lib/x86_64-linux-gnu/libcurl.so.4"
fi
if [ -n "$CURL_LINK" ]; then
    CURL_DEF="-DTETORISU_HAVE_CURL=1"
    LIBS="$LIBS $CURL_LINK"
else
    echo "build.bash: libcurl not found - building without native HTTP transport (online login/ELO disabled at runtime); install libcurl4-openssl-dev to enable"
fi

SRCS="src/model/*.c src/view/*.c src/controller/*.c src/net/*.c src/shared/*.c"
if [ "${DEBUG:-0}" = "1" ]; then
    mkdir -p build
    echo "DEBUG=1: building build/tetorisu_debug with -g -O0 -fsanitize=address,undefined"
    gcc $SRCS -Iinclude -g -O0 -fsanitize=address,undefined $CURL_DEF -o build/tetorisu_debug $LIBS
else
    gcc $SRCS -Iinclude -O3 $CURL_DEF -o tetorisu-linux $LIBS
fi
