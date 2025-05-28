#include "cat.h"

#define BUFFER_SIZE 2048

extern CurrentWorkingDirectory current_working_directory;
extern CP cursor_position;

void cat(Arg* argument) {
    char filename[256] = {0};
   
    int name_len = (argument->len_info > 255) ? 255 : argument->len_info;
    memcpy(filename, argument->info, name_len);
    filename[name_len] = '\0';
    
    char file_buffer[BUFFER_SIZE];
    for (uint32_t i = 0; i < BUFFER_SIZE; i++) {
        file_buffer[i] = 0x0;
    }
   
    struct EXT2DriverRequest file_request = {
        .buf = file_buffer,
        .name = filename,
        .name_len = name_len,
        .parent_inode = current_working_directory.current_inode,
        .buffer_size = BUFFER_SIZE,
        .is_directory = false
    };
   
    uint8_t result;
    syscall(0, (uint32_t) &file_request, (uint32_t) &result, 0);
    if (result == 0) {
        uint32_t i = 0;
        char current_char = file_buffer[i];

        while (current_char != 0x0 && i < BUFFER_SIZE) {
            if (current_char == '\n') {
                cursor_position.col = 0;
                cursor_position.row++;
            } else {
                syscall(5, (uint32_t) &current_char, COLOR_WHITE, (uint32_t) &cursor_position);
                cursor_position.col++;
            }
            i++;
            current_char = file_buffer[i];
        }
    } else {
        char error_msg[] = "cat: file not found or cannot be read\n";
        for (int j = 0; error_msg[j] != '\0'; j++) {
            if (error_msg[j] == '\n') {
                cursor_position.col = 0;
                cursor_position.row++;
            } else {
                syscall(5, (uint32_t) &error_msg[j], COLOR_WHITE, (uint32_t) &cursor_position);
                cursor_position.col++;
            }
        }
    }
    
    cursor_position.col = 0;
    cursor_position.row++;
}