#!/bin/sh
# Host-side smoke test of the real game loop against stub GBDK headers:  sh gbc/test/host_build.sh
cd "$(dirname "$0")/.." || exit 1
F="-std=gnu99 -Wall -Wextra -Wno-unused-const-variable -Wno-unused-function -Wno-unused-parameter -fsanitize=address,undefined -g -Itest/stub -Isrc"
gcc $F -Dmain=game_main -c src/main.c -o /tmp/gbc_game.o && \
gcc $F -c test/host_test.c -o /tmp/gbc_host.o && \
gcc -fsanitize=address,undefined /tmp/gbc_game.o /tmp/gbc_host.o -o /tmp/gbc_host_test && /tmp/gbc_host_test
gcc $F -Dmain=game_main -fsyntax-only src/main.c >/dev/null 2>&1
gcc -std=gnu99 -Wall -Wno-unused-const-variable -Wno-unused-function -Wno-unused-parameter -Wno-unused-variable -fsanitize=address,undefined -g -Itest/stub -Isrc test/unit_test.c -o /tmp/gbc_unit && /tmp/gbc_unit
