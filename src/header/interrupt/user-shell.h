#ifndef _USER_SHELL
#define _USER_SHELL

#include "header/stdlib/string.h"
#include "header/driver/ext2.h"

#define DEFAULT_ARGS_COUNT 10

/**
 * Extra Attribute for PUTS
 * 
 * Biar bisa passing cursor_pointer, daripada nambah param edi esi
 */

 /* CURSOR STATE */
typedef struct {
    int32_t row;
    int32_t col;
} CP;

typedef struct {
    uint32_t count;
    uint32_t text_color;
} putsExtraAttribute;

typedef struct {
    char info[8];
    char ext[3];
    uint32_t len_info;
    uint8_t len_ext;
} Arg;

typedef struct {
    char info[2048];
    uint32_t len_info;
    uint32_t argument_neff;
} CommandStruct;

typedef struct {
    Arg path[10];
    uint32_t neff;
} CurrentWorkingDirectory;

/* Global var used */
extern CP cursor_position;
extern struct FAT32DriverState current_dir;
extern CurrentWorkingDirectory current_working_directory;

/* FUNCITON LIST */
void syscall(uint32_t eax, uint32_t ebx, uint32_t ecx, uint32_t edx);

uint32_t get_entry_row(Arg *argument);

uint32_t get_cluster_number();

uint32_t get_parent_cluster_number();

// uint32_t get_cluster_number_self(struct FAT32DirectoryEntry *p);

#endif