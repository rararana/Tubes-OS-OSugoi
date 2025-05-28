#include <stdint.h> 
#include <stdbool.h>
#include "user-shell.h"
#include "../filesystem/ext2.h"
#include "../interrupt/interrupt.h"
#include "../stdlib/string.h"
#include "../command_list/mkdir.h"
#include "../stdlib/string.h"

#define BLOCK_COUNT 16 

/* STRUCT to be used*/
CP cursor_position = {
    .row = 0,
    .col = 0
};

CurrentWorkingDirectory current_working_directory;

void syscall(uint32_t eax, uint32_t ebx, uint32_t ecx, uint32_t edx) { 
    __asm__ volatile("mov %0, %%ebx" : /* <Empty> */ : "r"(ebx)); 
    __asm__ volatile("mov %0, %%ecx" : /* <Empty> */ : "r"(ecx)); 
    __asm__ volatile("mov %0, %%edx" : /* <Empty> */ : "r"(edx)); 
    __asm__ volatile("mov %0, %%eax" : /* <Empty> */ : "r"(eax)); 
    // Note : gcc usually use %eax as intermediate register, 
    //        so it need to be the last one to mov 
    __asm__ volatile("int $0x30"); 
}

void initialize_shell_cwd(void) {
    current_working_directory.current_inode = EXT2_ROOT_INO; // EXT2_ROOT_INO dari ext2.h (nilainya 1)
    strcpy(current_working_directory.current_path_string, "/");
    // strcpy akan otomatis menambahkan null terminator.
}

uint32_t get_inode_number_from(Arg *arg) {
    // 1. salin path ke buffer yang bisa diubah
    char path[256];
    memcpy(path, arg->info, arg->len_info);
    path[arg->len_info] = '\0';

    // 2. mulai dari root atau cwd
    uint32_t inode = (path[0] == '/') 
                       ? EXT2_ROOT_INO 
                       : current_working_directory.current_inode;

    // 3. pisah segmen
    char *saveptr;
    char *seg = strtok_r((path[0]=='/') ? path+1 : path, "/", &saveptr);

    // 4. iterasi sampai segmen sebelum terakhir
    while (seg != NULL) {
        char *next = strtok_r(NULL, "/", &saveptr);
        if (next == NULL) {
            // seg adalah final name → berhenti sebelum lookup final
            break;
        }
        inode = ext2_lookup(inode, seg);
        if (inode == 0) return 0;  // error: direktori tidak ada
        seg = next;
    }

    // inode sekarang adalah parent directory
    return inode;
}


/* BUILT IN FUNCTIONS TO HELP */

void handle_keyboard_input(char *buf){
    if(*buf == '\b'){
        if (cursor_position.col > 3){ // ADJUST
            cursor_position.col--;
            syscall(5, (uint32_t) 0x0, COLOR_WHITE, (uint32_t) &cursor_position);
        }
    } else {
        syscall(5, (uint32_t) buf, COLOR_WHITE, (uint32_t) &cursor_position);
        cursor_position.col++;
    }
    syscall(8, cursor_position.row, cursor_position.col, COLOR_WHITE);
}

void get_command(CommandStruct *command, Arg *args_list){
    char buf;

    while(true){
        syscall(4, (uint32_t) &buf, 0, 0);

        if (buf == '\n' || buf == '\r' || buf == 0x1C) {
            break;
        }

        if(buf != 0x0){
            handle_keyboard_input(&buf);
            if(buf == '\b'){
                if(command->len_info > 0){
                    command->info[command->len_info] = 0x0;
                    command->len_info--;
                }
            }
            else if(buf == ' '){
                command->info[command->len_info] = ' ';
                command->len_info++;
            }
            else {
                command->info[command->len_info] = buf;
                command->len_info++;
            }
        }
    }
    
    buf = 0x0;

    // parsing
    uint32_t first_space_location = -1;
    bool isFirst = false;

    uint32_t i = 0;
    bool isArgs = false;
    while(i < command->len_info){
        isArgs = false;
        // find first space
        while(i < command->len_info){
            buf = command->info[i];
            if(buf == ' '){
                if(!isFirst){
                    first_space_location = i;
                    isFirst = true;
                }
                break;
            }
            i++;
        }

        // find first letter of args
        while(buf == ' ' && i < command->len_info){
            isArgs = true;
            buf = command->info[i];
            if(buf != ' '){
                // first_args = i;
                break;
            }
            i++;
        }

        // parse args
        while(buf != ' ' && buf != 0x0 && i < command->len_info){
            uint32_t *idx = &args_list[command->argument_neff].len_info;
            args_list[command->argument_neff].info[*idx] = buf;
            (*idx)++;
            i++;
            buf = command->info[i];
        }

        if(isArgs){
            command->argument_neff++;
        }
    }

    // clean up
    command->len_info = ((int) first_space_location != -1) ? first_space_location : i;
    cursor_position.col = 0;
    cursor_position.row++;
}


void print_user(){
    putsAttribute p = {
        .count = 13,
        .text_color = COLOR_LIGHT_GREEN,
    };
    syscall(6, (uint32_t) "osugoii@OS-IF", (uint32_t) &p, (uint32_t) &cursor_position);

    p.count = 1 ;
    p.text_color = COLOR_WHITE ;
    syscall(6, (uint32_t) "osugoii@OS-IF", (uint32_t) &p, (uint32_t) &cursor_position);

    p.count = 1 ;
    p.text_color = COLOR_WHITE ;
    syscall(6, (uint32_t) ":", (uint32_t) &p, (uint32_t) &cursor_position);

    // Menggunakan current_working_directory.current_path_string untuk path
    p.count = strlen(current_working_directory.current_path_string);
    p.text_color = COLOR_RED;
    syscall(6, (uint32_t) current_working_directory.current_path_string, (uint32_t) &p, (uint32_t) &cursor_position);

    p.count = 2;
    p.text_color = COLOR_BROWN;

    syscall(6, (uint32_t) "$ ", (uint32_t) &p, (uint32_t) &cursor_position);

    // call move text cursor
    syscall(8, cursor_position.row, cursor_position.col, COLOR_WHITE);
}

void print_unknown(char* command, int size){
    char message[2048];
    int i=0;
    for(i=0; i<size; i++){
        message[i] = command[i];
    }

    putsAttribute p = {
        .count = i,
        .text_color = COLOR_WHITE
    };

    syscall(6, (uint32_t) &message, (uint32_t) &p, (uint32_t) &cursor_position);

    char message2[] = " : command not found";
    p.count = sizeof(message2) / sizeof(message2[0]);
    p.text_color = COLOR_RED;

    for(int j = 0; j < (int) p.count; j++){
        message[i] = message2[j];
        i++;
    }

    syscall(6, (uint32_t) &message2, (uint32_t) &p, (uint32_t) &cursor_position);

    cursor_position.col = 0;
    cursor_position.row++;
}


void print_newline() {
    cursor_position.col = 0;
    cursor_position.row++;
    syscall(8, cursor_position.row, cursor_position.col, COLOR_WHITE);

    // Menggunakan current_working_directory.current_path_string untuk path
    p.count = strlen(current_working_directory.current_path_string);
    p.text_color = COLOR_RED;
    syscall(6, (uint32_t) current_working_directory.current_path_string, (uint32_t) &p, (uint32_t) &cursor_position);

    p.count = 2;
    p.text_color = COLOR_BROWN;

    syscall(6, (uint32_t) "$ ", (uint32_t) &p, (uint32_t) &cursor_position);

    // call move text cursor
    syscall(8, cursor_position.row, cursor_position.col, COLOR_WHITE);
}

void print_unknown(char* command, int size){
    char message[2048];
    int i=0;
    for(i=0; i<size; i++){
        message[i] = command[i];
    }

    putsAttribute p = {
        .count = i,
        .text_color = COLOR_WHITE
    };

    syscall(6, (uint32_t) &message, (uint32_t) &p, (uint32_t) &cursor_position);

    char message2[] = " : command not found";
    p.count = sizeof(message2) / sizeof(message2[0]);
    p.text_color = COLOR_RED;

    for(int j = 0; j < (int) p.count; j++){
        message[i] = message2[j];
        i++;
    }

    syscall(6, (uint32_t) &message2, (uint32_t) &p, (uint32_t) &cursor_position);

    cursor_position.col = 0;
    cursor_position.row++;
}


void print_newline() {
    cursor_position.col = 0;
    cursor_position.row++;
    syscall(8, cursor_position.row, cursor_position.col, COLOR_WHITE);
}

int main(void) { 

    initialize_shell_cwd();

    // GET ROOT
    // struct BlockBuffer      bl[2] = {0};
    // struct EXT2DriverRequest request = { 
    //     .buf                   = &bl,
    //     .name                  = "shell", 
    //     .parent_inode          = 1, 
    //     .buffer_size           = BLOCK_SIZE * BLOCK_COUNT, 
    //     .name_len              = 5, 
    // }; 


    // int32_t retcode; 
    // syscall(0, (uint32_t) &request, (uint32_t) &retcode, 0); 
    // if (retcode == 0) syscall(6, (uint32_t) "owo\n", 4, 0xF); 


    syscall(7, 0, 0, 0); 
    cursor_position.col = 0;
    cursor_position.row = 0;

    // test_keyboard_simple();

    CommandStruct command;
    Arg args_list[DEFAULT_ARGS_COUNT];

    // putsAttribute p = {
    //     .count = 0,
    //     .text_color = COLOR_WHITE
    // };

    cursor_position.col = 0;
    cursor_position.row = 0;

    // test_keyboard_simple();

    CommandStruct command;
    Arg args_list[DEFAULT_ARGS_COUNT];

    // putsAttribute p = {
    //     .count = 0,
    //     .text_color = COLOR_WHITE
    // };

    while (true) {
        print_user();

        memset(&command, 0x0, sizeof(CommandStruct));
        memset(&args_list, 0x0, sizeof(args_list));

        get_command(&command, args_list);
        // p.count = strlen(command.info);
        // syscall(6, (uint32_t) command.info, (uint32_t) &p, (uint32_t) &cursor_position);

        memset(&command, 0x0, sizeof(CommandStruct));
        memset(&args_list, 0x0, sizeof(args_list));

        get_command(&command, args_list);
        if(!memcmp(command.info, "mkdir", command.len_info)){
            mkdir(&args_list[0]);
            //cd_refresh();
        }
        // p.count = strlen(command.info);
        // syscall(6, (uint32_t) command.info, (uint32_t) &p, (uint32_t) &cursor_position);
    } 
 
    return 0; 
}