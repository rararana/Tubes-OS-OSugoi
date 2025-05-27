#include "rm.h"

void rm(Arg* arg) {
    struct EXT2DriverRequest request = {
        .parent_inode = EXT2_ROOT_INO, 
        .buffer_size = 0,
        .is_directory = false, 
    };

    memcpy(request.name, arg->info, arg->len_info);
    request.name_len = arg->len_info;

    uint8_t ret_code;
    syscall(3, (uint32_t)&request, (uint32_t)&ret_code, 0);

    // Output hasil buat test
    switch (ret_code) {
        case 0:
            puts("File deleted successfully.\n");
            break;
        case 1:
            puts("Error: File not found.\n");
            break;
        case 2:
            puts("Error: Directory is not empty.\n");
            break;
        case 3:
            puts("Error: Invalid parent directory.\n");
            break;
        default:
            puts("Error: Unknown.\n");
            break;
    }
}
