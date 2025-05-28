#include "cp.h"

void cp(Arg* arg1, Arg* arg2){
    struct EXT2DriverRequest request = {
        .parent_inode = EXT2_ROOT_INO, 
        .buffer_size = 0,
        .is_directory = false, 
    };

    memcpy(request.name, arg1->info, arg1->len_info);
    request.name_len = arg1->len_info;

    uint8_t buffer[BLOCK_SIZE * 8]; // ex max 8 blok
    request.buf = buffer;

    uint8_t read_status;
    syscall(0, (uint32_t)&request, (uint32_t)&read_status, 0);

    struct EXT2DriverRequest probe_req = {
        .parent_inode = current_working_directory.current_inode,
        .name_len = arg2->len_info,
        .buf = buffer,
        .buffer_size = sizeof(buffer),
        .is_directory = false
    };
    memcpy(probe_req.name, arg2->info, arg2->len_info);

    uint8_t probe_result;
    syscall(0, (uint32_t)&probe_req, (uint32_t)&probe_result, 0);

    struct EXT2DriverRequest write_request = {
        .buf = buffer,
        .buffer_size = request.buffer_size,
        .is_directory = false
    };

    if (probe_result != 0) {
        write_request.parent_inode = current_working_directory.current_inode;
        memcpy(write_request.name, arg2->info, arg2->len_info);
        write_request.name_len = arg2->len_info;
    } else {
        write_request.parent_inode = get_inode_number_from(arg2); // Anda perlu implementasi fungsi ini
        memcpy(write_request.name, arg1->info, arg1->len_info);
        write_request.name_len = arg1->len_info;
    }

    uint8_t write_status;
    syscall(2, (uint32_t)&write_request, (uint32_t)&write_status, 0);
    if (write_status != 0) {
        puts("Error: Failed to write destination file.\n");
    } else {
        puts("File copied successfully.\n");
    }

}
