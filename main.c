#include <stdio.h>

int main(int argc, char **argv) {
  if (argc != 2) {
    fprintf(stderr, "Usage: lotus <source-file>\n");
    return 1;
  }

  printf("Compiling: %s\n", argv[1]);
  return 0;
}
