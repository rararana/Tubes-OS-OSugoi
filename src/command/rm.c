#include "rm.h"

#define EXT2_ROOT_INO 1      // Root inode in EXT2
#define BLOCK_SIZE 512      // EXT2 block size

extern CurrentWorkingDirectory current_working_directory;

void rm(Arg* arg) {
    char filename[256] = {0};
    int len = (arg->len_info > 255) ? 255 : arg->len_info;
    memcpy(filename, arg->info, len);

    struct EXT2DriverRequest req = {
        .buf          = NULL,                    // delete, no payload
        .name         = filename,
        .name_len     = len,
        .parent_inode = current_working_directory.current_inode,
        .buffer_size  = 0,
        .is_directory = false
    };

    uint8_t rc;
    syscall(3, (uint32_t)&req, (uint32_t)&rc, 0);
}