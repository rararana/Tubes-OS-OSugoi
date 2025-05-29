#ifndef EXEC_H
#define EXEC_H

#include "../user/user-shell.h"   
#include "../stdlib/string.h"
#include "../filesystem/ext2.h"

#define PROCESS_NAME_LENGTH_MAX2          32

#include <stdint.h>
// #define PROCESS_NAME_LENGTH_MAX 256
void exec_command(char* args[], int arg_count);

#endif