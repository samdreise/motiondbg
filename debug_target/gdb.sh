#!/usr/bin/env bash

set -eou pipefail
cd "$(dirname "$0")" 

g++ -std=c++23 -g -O0 target.cpp -o target

gdb -q --interpreter=mi3 \
    -iex "set style emoji off" \
    -iex "set confirm off" \
    -iex "set pagination off" \
    -iex "set mi-async on" \
    --args target

