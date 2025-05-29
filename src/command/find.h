#ifndef FIND_H
#define FIND_H

#include "../user/user-shell.h"   
#include "../stdlib/string.h"
#include "../filesystem/ext2.h"

#define FIND_DIR_BUFFER_SIZE 1024 

void find_command(char* args[], int arg_count);

#endif