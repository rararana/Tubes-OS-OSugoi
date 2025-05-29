#include <stdint.h> 
#include <stdbool.h>
#include "user-shell.h"
#include "../filesystem/ext2.h"
#include "../interrupt/interrupt.h"
#include "../stdlib/string.h"
#include "../command/mkdir.h"
#include "../command/ls.h"
#include "../command/rm.h"
#include "../command/cat.h"
#include "../command/echo.h"
#include "../command/cp.h"
#include "../command/cd.h"
#include "../command/mv.h"
#include "../command/find.h"
#include "../command/exec.h"
#include "../command/kill.h"

#define BLOCK_COUNT 16 
#define MAX(a, b) ((a) > (b) ? (a) : (b))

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


/* BUILT IN FUNCTIONS TO HELP */

void handle_keyboard_input(char *buf){

    uint32_t prompt_len = strlen("osugoii@OS-IF:") + strlen(current_working_directory.current_path_string) + strlen("$ ");

    if(*buf == '\b'){
        if ((unsigned int)cursor_position.col > prompt_len){ // ADJUST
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
}

// Helper function to show success message
void show_success_msg(char *suc_msg) {
    putsAttribute pa = {
        .count = strlen(suc_msg),
        .text_color = COLOR_YELLOW,
    };
    syscall(6, (uint32_t) suc_msg, (uint32_t) &pa, (uint32_t) &cursor_position);
    print_newline();
}

// Helper function to show error message
void show_cd_error(char *error_msg) {
    putsAttribute p_attr_err;
    p_attr_err.count = strlen(error_msg);
    p_attr_err.text_color = COLOR_LIGHT_RED;
    syscall(6, (uint32_t)error_msg, (uint32_t)&p_attr_err, (uint32_t)&cursor_position);
    print_newline();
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


    CommandStruct command;
    Arg args_list[DEFAULT_ARGS_COUNT];

    while (true) {
        print_user();

        memset(&command, 0x0, sizeof(CommandStruct));
        memset(&args_list, 0x0, sizeof(args_list));

        get_command(&command, args_list);
        if(!memcmp(command.info, "mkdir", MAX(command.len_info, 5))){
            mkdir(&args_list[0]);
        } else if(!memcmp(command.info, "ls",  MAX(command.len_info, 2))){
            ls_command();
        } else if(!memcmp(command.info, "rm",  MAX(command.len_info, 2))){
            rm(&args_list[0]);
        } else if(!memcmp(command.info, "cat", MAX(command.len_info, 3))){
            cat(&args_list[0]);
        } else if(!memcmp(command.info, "echo",  MAX(command.len_info, 4))){
            EchoArgs eargs = {0};
            if (parse_echo_args(&command.info[command.len_info], &eargs))
                echo(&eargs);
            else
                show_cd_error("echo: command is not complete");
        } else if(!memcmp(command.info, "cp",  MAX(command.len_info, 2))){
            if (command.argument_neff >= 2)
                cp(&args_list[0], &args_list[1]);
            else
                show_cd_error("cp: command is not complete");
        } else if(!memcmp(command.info, "cd",  MAX(command.len_info, 2))) {
            cd_command(args_list[0].info);
        } else if (!memcmp(command.info, "mv",  MAX(command.len_info, 2))) {
            if (command.argument_neff >= 2) {
                char* mv_args_ptr[2]; 
                mv_args_ptr[0] = args_list[0].info;
                mv_args_ptr[1] = args_list[1].info;
                mv_command(mv_args_ptr, 2); 
            } else {
                show_cd_error("mv: missing source or destination operand");
            }
        } else if (!memcmp(command.info, "find",  MAX(command.len_info, 4))) {
            if (command.argument_neff >= 1) {
                char* find_args[1];
                find_args[0] = args_list[0].info;
                find_command(find_args, 1);
            } else {
                show_cd_error("find: missing filename operand");
            }
        } else if (!memcmp(command.info, "cls", MAX(command.len_info, 3))) {
            syscall(9,0,0,0);
            cursor_position.row = 0;
            cursor_position.col = 0;
            syscall(8, cursor_position.row, cursor_position.col, COLOR_WHITE);
        } 
        else if (command.len_info == 4 && memcmp(command.info, "exec", 4) == 0) {
            if (command.argument_neff >= 1) {
                // exec_command mengharapkan char* args[] dan int arg_count
                // args_list[0].info adalah filepath.
                // Jika exec_command hanya butuh filepath, kita bisa panggil langsung:
                // exec_command_single_arg(args_list[0].info); 
                // Tapi jika mengikuti pola mv_command(char* [], int), maka:
                char* exec_args_ptr[1]; // Hanya argumen pertama (filepath) yang relevan untuk exec sederhana
                exec_args_ptr[0] = args_list[0].info;
                exec_command(exec_args_ptr, 1); // Mengirimkan filepath sebagai elemen pertama array
            } 
            else {
                char msg_exec_err[] = "exec: missing filepath operand\n";
                putsAttribute pa_err = {strlen(msg_exec_err), COLOR_LIGHT_RED};
                syscall(6, (uint32_t)msg_exec_err, (uint32_t)&pa_err, (uint32_t)&cursor_position);
                print_newline();
            }
        }
        else if (command.len_info == 5 && memcmp(command.info, "clock", 5) == 0) {
            if (command.argument_neff == 0) { // clock tidak menerima argumen
                char* clock_exec_path_ptr[1];
                // Asumsikan executable 'clock' ada di root atau path yang diketahui kernel
                // atau exec_command bisa menangani resolusi path sederhana.
                // Untuk menjalankan clock.c, Anda harus sudah mengkompilasinya menjadi
                // executable (misal "clock") dan memasukkannya ke filesystem image.
                clock_exec_path_ptr[0] = "clock"; // Nama file executable clock
                exec_command(clock_exec_path_ptr, 1); // Gunakan exec_command untuk menjalankan "clock"
            } else {
                char msg_clock_err[] = "clock: command does not take arguments\n";
                putsAttribute pa_err = {strlen(msg_clock_err), COLOR_LIGHT_RED};
                syscall(6, (uint32_t)msg_clock_err, (uint32_t)&pa_err, (uint32_t)&cursor_position);
                print_newline();
            }
        } else if(!memcmp(command.info, "kill", MAX(command.len_info, 4))) {
            kill(&args_list[0]);
        } else if (command.len_info == 2 && !memcmp(command.info, "ps", 2)) {
            uint32_t process_count = 0;
            syscall(15, 0xFFFFFFFF, (uint32_t)&process_count, 0); // Sub-op: get count

            // Header disesuaikan dengan lebar kolom yang direncanakan
            // PID (6) | NAME (12)      | COMMAND
            // "PID   " "NAME        " "COMMAND"
            char header[] = "PID   NAME        COMMAND"; 
            putsAttribute p_attr_header = { .count = strlen(header), .text_color = COLOR_WHITE };
            syscall(6, (uint32_t)header, (uint32_t)&p_attr_header, (uint32_t)&cursor_position);
            print_newline();
            
            char pad_buffer[20]; // Buffer untuk spasi padding

            for (uint32_t i = 0; i < process_count; i++) {
                uint32_t pid_val;
                char name_from_kernel[11]; 
                memset(name_from_kernel, 0, 11);

                syscall(15, i, (uint32_t)&pid_val, (uint32_t)name_from_kernel); // Sub-op: get info

                if (pid_val == (uint32_t)-1) { 
                    continue; 
                }

                char temp_str_pid[12]; 
                itoa_simple(pid_val, temp_str_pid,10);

                char command_display_path[64]; 
                strcpy(command_display_path, "/bin/"); 
                strcat(command_display_path, name_from_kernel); 

                putsAttribute p_attr_data = { .text_color = COLOR_WHITE };
                
                // 1. Cetak PID
                p_attr_data.count = strlen(temp_str_pid);
                syscall(6, (uint32_t)temp_str_pid, (uint32_t)&p_attr_data, (uint32_t)&cursor_position);

                // 2. Padding untuk PID agar mencapai lebar kolom 6
                int spaces_after_pid = 6 - strlen(temp_str_pid);
                if (spaces_after_pid < 1) spaces_after_pid = 1; // Minimal 1 spasi
                if (spaces_after_pid >= (int)sizeof(pad_buffer)) spaces_after_pid = sizeof(pad_buffer) -1;
                memset(pad_buffer, ' ', spaces_after_pid);
                pad_buffer[spaces_after_pid] = '\0';
                p_attr_data.count = strlen(pad_buffer);
                syscall(6, (uint32_t)pad_buffer, (uint32_t)&p_attr_data, (uint32_t)&cursor_position);
                
                // 3. Cetak NAME (nama pendek dari kernel)
                p_attr_data.count = strlen(name_from_kernel);
                syscall(6, (uint32_t)name_from_kernel, (uint32_t)&p_attr_data, (uint32_t)&cursor_position);

                // 4. Padding untuk NAME agar mencapai lebar kolom 12 (setelah PID)
                int spaces_after_name = 12 - strlen(name_from_kernel);
                if (spaces_after_name < 1) spaces_after_name = 1; // Minimal 1 spasi
                if (spaces_after_name >= (int)sizeof(pad_buffer)) spaces_after_name = sizeof(pad_buffer) -1;
                memset(pad_buffer, ' ', spaces_after_name);
                pad_buffer[spaces_after_name] = '\0';
                p_attr_data.count = strlen(pad_buffer);
                syscall(6, (uint32_t)pad_buffer, (uint32_t)&p_attr_data, (uint32_t)&cursor_position);

                // 5. Cetak COMMAND
                p_attr_data.count = strlen(command_display_path);
                syscall(6, (uint32_t)command_display_path, (uint32_t)&p_attr_data, (uint32_t)&cursor_position);
                
                print_newline();
            }
        }
        else {
            print_unknown(command.info, command.len_info);
        }
    } 
 
    return 0; 
}