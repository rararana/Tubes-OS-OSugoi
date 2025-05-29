// cd.h
#ifndef CD_H
#define CD_H

#include <stdint.h>
#include <stdbool.h>
#include "../stdlib/string.h"
#include "ls.h" // Assuming this contains common definitions

#define ROOT_INODE 1 // EXT2 root directory inode is typically 2

extern CP cursor_position;

// Function prototypes
void cd_command(char *path);
bool find_directory_entry(uint32_t parent_inode, char *name, uint32_t *found_inode);
bool is_directory(uint32_t inode);
void show_cd_error(char *error_msg);

#endif // CD_H