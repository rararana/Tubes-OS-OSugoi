#ifndef _USER_SHELL
#define _USER_SHELL

#include "../stdlib/string.h"
#include "../filesystem/ext2.h"

#define DEFAULT_ARGS_COUNT 10
#define MAX_PATH_LEN 256

/**
 * Extra Attribute for PUTS
 */

 /* CURSOR STATE */
typedef struct {
    int32_t row;
    int32_t col;
} CP;

typedef struct {
    uint32_t count;
    uint32_t text_color;
} putsAttribute;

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
    uint32_t current_inode;
    char current_path_string[MAX_PATH_LEN];
} CurrentWorkingDirectory;

// 4-bit VGA text colors
#define COLOR_BLACK         0x0
#define COLOR_BLUE          0x1
#define COLOR_GREEN         0x2
#define COLOR_CYAN          0x3
#define COLOR_RED           0x4
#define COLOR_MAGENTA       0x5
#define COLOR_BROWN         0x6
#define COLOR_LIGHT_GRAY    0x7
#define COLOR_DARK_GRAY     0x8
#define COLOR_LIGHT_BLUE    0x9
#define COLOR_LIGHT_GREEN   0xA
#define COLOR_LIGHT_CYAN    0xB
#define COLOR_LIGHT_RED     0xC
#define COLOR_PINK          0xD
#define COLOR_YELLOW        0xE
#define COLOR_WHITE         0xF

/* Global var used */
extern CP cursor_position;
extern struct FAT32DriverState current_dir;
extern CurrentWorkingDirectory current_working_directory;

/* FUNCTION LIST */
void syscall(uint32_t eax, uint32_t ebx, uint32_t ecx, uint32_t edx);

uint32_t get_entry_row(Arg *argument);

uint32_t get_cluster_number();

uint32_t get_parent_cluster_number();

void initialize_shell_cwd(void);

void print_newline(void);

void print_unknown(char* command, int size);

void show_cd_error(char *error_msg);

void show_success_msg(char *suc_msg);

#endif