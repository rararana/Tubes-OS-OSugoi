#include "mkdir.h"

#define EXT2_ROOT_INO 1      // Root inode in EXT2
#define BLOCK_SIZE 512      // EXT2 block size

extern CurrentWorkingDirectory current_working_directory;

void mkdir(Arg* argument) {
    // Parse nama direktori dari argument
    char dirname[256] = {0};
    
    // Copy nama direktori
    int name_len = (argument->len_info > 255) ? 255 : argument->len_info;
    memcpy(dirname, argument->info, name_len);
    dirname[name_len] = '\0';
    
    // Setup EXT2DriverRequest untuk mkdir (menggunakan write syscall seperti kernel)
    // Untuk sementara selalu buat di root directory
    struct EXT2DriverRequest folder_request = {
        .buf = NULL,                              // NULL untuk mkdir
        .name = dirname,                          // Nama direktori
        .name_len = name_len,                     // Panjang nama
        .parent_inode = current_working_directory.current_inode, // Parent inode dari CWD
        .buffer_size = 0,                         // 0 untuk mkdir
        .is_directory = true                      // Flag direktori
    };
    
    // Call write syscall untuk membuat direktori
    uint8_t result;
    syscall(2, (uint32_t) &folder_request, (uint32_t) &result, 0);
}