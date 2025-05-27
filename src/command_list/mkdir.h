#ifndef _MKDIR
#define _MKDIR

#include "user/user-shell.h"
#include "filesystem/ext2.h"
#include "stdlib/string.h"
#include "framebuffer/framebuffer.h"
#include "filesystem/ext2.h"

void mkdir(Arg* argument);

void mkdir_simple(char* dir_name);

uint32_t get_current_directory_inode();

uint32_t get_directory_inode_number(uint32_t parent_inode, char* dir_name, uint8_t name_len);

uint32_t get_directory_inode_number(uint32_t parent_inode, char* dir_name, uint8_t name_len);

#endif