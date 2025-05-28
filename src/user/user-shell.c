#include <stdint.h> 
#include <stdbool.h>
#include "user-shell.h"
#include "../filesystem/ext2.h"
#include "../interrupt/interrupt.h"
#include "../stdlib/string.h"
#include "../command_list/ls.h"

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


/* BUILT IN FUNCTIONS TO HELP */

void handle_keyboard_input(char *buf_char_ptr){ // buf_char_ptr adalah pointer ke char
    uint32_t prompt_len = strlen("osugoii@OS-IF:") + strlen(current_working_directory.current_path_string) + strlen("$ ");

    if(*buf_char_ptr == '\b'){ // Backspace
        if ((unsigned int)cursor_position.col > prompt_len){ // Hanya jika kursor setelah prompt
            cursor_position.col--;
            // Panggil syscall 5 dengan 0x0 (NULL) untuk menandakan backspace/erase ke kernel
            syscall(5, (uint32_t)0x0, COLOR_WHITE, (uint32_t)&cursor_position);
        }
    } else { // Karakter biasa
        // Panggil syscall 5 dengan pointer ke karakter
        syscall(5, (uint32_t)buf_char_ptr, COLOR_WHITE, (uint32_t)&cursor_position);
        cursor_position.col++; // Shell mengupdate kolomnya sendiri
    }
    // Selalu set posisi kursor hardware setelah memproses input
    syscall(8, cursor_position.row, cursor_position.col, COLOR_WHITE);
}

void get_command(CommandStruct *command, Arg *args_list){
    char local_buf_char; // Buffer lokal untuk satu karakter dari keyboard
    
    // Kosongkan command buffer sebelum mengambil input baru
    memset(command->info, 0, sizeof(command->info));
    command->len_info = 0;
    command->argument_neff = 0; // Jika Anda menggunakan argumen parsing
    memset(args_list, 0, sizeof(Arg) * DEFAULT_ARGS_COUNT); // Jika Anda menggunakan argumen parsing

    while(true){
        syscall(4, (uint32_t)&local_buf_char, 0, 0); // Dapatkan karakter

        if (local_buf_char == '\n' || local_buf_char == '\r') { // Enter ditekan
            command->info[command->len_info] = '\0'; // Pastikan string command null-terminated
            // Jangan panggil print_newline() di sini, akan ditangani di akhir fungsi
            break;
        }

        if(local_buf_char != 0x0){ // Hanya proses jika bukan null character
            handle_keyboard_input(&local_buf_char); // Tangani tampilan karakter/backspace

            if(local_buf_char == '\b'){ // Jika itu backspace
                if(command->len_info > 0){
                    command->len_info--;
                    command->info[command->len_info] = '\0'; // Update string command
                }
            } else if (command->len_info < (sizeof(command->info) - 1)) { // Jika karakter lain dan ada ruang
                command->info[command->len_info] = local_buf_char;
                command->len_info++;
            }
        }
    }
    
    // Parsing untuk memisahkan nama perintah dan argumen (logika lama Anda)
    // "clean up" di bawah ini akan menentukan panjang dari nama perintah (kata pertama).
    uint32_t temp_idx = 0;

    // Cari spasi pertama untuk menentukan panjang nama perintah
    while(temp_idx < command->len_info && command->info[temp_idx] != ' ') {
        temp_idx++;
    }


    // Set command->len_info ke panjang nama perintah saja
    // Parsing argumen yang lebih detail akan menggunakan sisa dari command->info
    // Untuk saat ini, kita hanya fokus pada nama perintah untuk perbandingan.
    // command->len_info tetap panjang keseluruhan input sebelum parsing argumen
    // Jika ingin command.len_info hanya nama perintah:
    // command->len_info = first_space_location;
    // Namun, ini akan memotong info untuk parsing argumen. Biarkan parsing argumen Anda
    // yang kompleks menangani ini jika ada. Untuk ls sederhana, kita ekstrak nama perintah di main.


    // Mengikuti logika "rapih" sebelumnya untuk newline setelah command entry
    cursor_position.col = 0;
    cursor_position.row++;
    // Tidak perlu syscall(8,...) di sini, karena print_user() akan melakukannya untuk prompt berikutnya.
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

    p.count = strlen(current_working_directory.current_path_string);
    p.text_color = COLOR_LIGHT_RED;
    syscall(6, (uint32_t) current_working_directory.current_path_string, (uint32_t) &p, (uint32_t) &cursor_position);

    p.count = 2;
    p.text_color = COLOR_BROWN;
    syscall(6, (uint32_t) "$ ", (uint32_t) &p, (uint32_t) &cursor_position);

    syscall(8, cursor_position.row, cursor_position.col, COLOR_WHITE);
}

// Menggunakan print_unknown yang menampilkan nama perintah (seperti di versi ls-working Anda)
void print_unknown(char* command_name, uint32_t len){
    putsAttribute p;
    char suffix[] = ": command not found";

    p.text_color = COLOR_WHITE;
    p.count = len;
    syscall(6, (uint32_t)command_name, (uint32_t)&p, (uint32_t)&cursor_position);
    
    p.text_color = COLOR_LIGHT_RED;
    p.count = strlen(suffix);
    syscall(6, (uint32_t)suffix, (uint32_t)&p, (uint32_t)&cursor_position);

    // Pindah baris setelah pesan error agar prompt berikutnya rapi
    cursor_position.col = 0;
    cursor_position.row++;
    syscall(8, cursor_position.row, cursor_position.col, COLOR_WHITE);
}


void print_newline() { // Fungsi ini mungkin masih berguna untuk ls_command
    cursor_position.col = 0;
    cursor_position.row++;
    syscall(8, cursor_position.row, cursor_position.col, COLOR_WHITE);
}

int main(void) {

    initialize_shell_cwd();
    syscall(7, 0, 0, 0); // Activate keyboard
    cursor_position.col = 0;
    cursor_position.row = 0;

    CommandStruct command_struct; // Ganti nama variabel agar tidak bentrok
    Arg args_list[DEFAULT_ARGS_COUNT];

    while (true) {
        print_user(); // Tampilkan prompt

        memset(&command_struct, 0, sizeof(CommandStruct));
        memset(args_list, 0, sizeof(Arg) * DEFAULT_ARGS_COUNT); // Reset args_list

        get_command(&command_struct, args_list);

        if (command_struct.len_info > 0) {
            // Ekstrak nama perintah (kata pertama) dari command_struct.info
            // karena get_command sekarang menyimpan seluruh baris di command_struct.info
            // dan command_struct.len_info adalah panjang seluruh baris (setelah null-termination)
            char cmd_name[sizeof(command_struct.info)]; // Buffer yang cukup besar
            uint32_t i = 0;
            while(i < command_struct.len_info && command_struct.info[i] != ' ' && command_struct.info[i] != '\0') {
                cmd_name[i] = command_struct.info[i];
                i++;
            }
            cmd_name[i] = '\0'; // Null-terminate nama perintah yang diekstrak
            uint32_t cmd_name_actual_len = i;


            if (strcmp(cmd_name, "ls") == 0) {
                ls_command();
                // ls_command idealnya mengakhiri outputnya dengan newline jika ada output,
                // atau setidaknya memastikan kursor di posisi yang benar untuk prompt berikutnya.
                // Karena get_command sudah `row++`, mungkin tidak perlu apa-apa lagi di sini.
            } else {
                print_unknown(cmd_name, cmd_name_actual_len);
            }
        }
        // Jika command_struct.len_info == 0 (hanya Enter), get_command sudah menangani row++.
    }
    
    return 0;
}