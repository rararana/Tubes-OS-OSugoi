#include "exec.h"

void exec_command(char* args[], int arg_count) {
    if (arg_count < 1) {
        char msg_usage[] = "Usage: exec <filename>\n";
        putsAttribute pa = {strlen(msg_usage), COLOR_WHITE}; // Asumsi putsAttribute {count, color}
        syscall(6, (uint32_t)msg_usage, (uint32_t)&pa, (uint32_t)&cursor_position);
        print_newline();
        return;
    }

    char* filename = args[0];
    int32_t result_pid_or_error;

    if (strchr(filename, '/') != NULL) {
        char msg_err[] = "exec: only files in current directory allowed (no '/' in name).\n";
        putsAttribute pa_err = {strlen(msg_err), COLOR_LIGHT_RED};
        syscall(6, (uint32_t)msg_err, (uint32_t)&pa_err, (uint32_t)&cursor_position);
        print_newline();
        return;
    }

    if (strlen(filename) == 0 || strlen(filename) > PROCESS_NAME_LENGTH_MAX2) {
        char err_msg[] = "exec: invalid filename length.\n";
        putsAttribute pa_err = {strlen(err_msg), COLOR_LIGHT_RED};
        syscall(6, (uint32_t)err_msg, (uint32_t)&pa_err, (uint32_t)&cursor_position);
        print_newline();
        return;
    }
    
    syscall(14, 
            (uint32_t)filename,                         // ebx: nama file
            (uint32_t)&result_pid_or_error,             // ecx: pointer untuk hasil
            current_working_directory.current_inode);   // edx: inode CWD dari shell

    if (result_pid_or_error >= 0) { 
        // Sukses
    } else {
        char msg_err[] = "exec: failed. Code: ";
        putsAttribute pa_err = {strlen(msg_err), COLOR_LIGHT_RED};
        syscall(6, (uint32_t)msg_err, (uint32_t)&pa_err, (uint32_t)&cursor_position);
        // Anda bisa menambahkan logika untuk menampilkan kode error spesifik
        print_newline();
    }
}