#!/bin/sh
# Build AppRecipes.SaveAnywhere.asi. Put the bin folder of llvm-mingw (i686) in PATH first.
set -e
cd "$(dirname "$0")"
i686-w64-mingw32-clang -O2 -Wall -Wextra -Werror -shared -s -static save_anywhere.c -o AppRecipes.SaveAnywhere.asi
