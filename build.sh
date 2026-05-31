#!/bin/bash
set -e
gcc -Wall -Wextra -o lotus main.c lexer.c parser.c codegen.c
