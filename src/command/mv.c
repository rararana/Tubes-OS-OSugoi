#include "mv.h"

void mv(Arg* arg_from, Arg* arg_to) {
    struct EXT2RenameOrMoveRequest req = {0};

    // Isi data lama
    req.old_parent_inode_num = current_working_directory.current_inode;
    int from_len = (arg_from->len_info > MAX_NAME_LEN) ? MAX_NAME_LEN : arg_from->len_info;
    memcpy(req.old_name, arg_from->info, from_len);
    req.old_name_len = from_len;

    // Isi data baru
    req.new_parent_inode_num = current_working_directory.current_inode; // Default sama folder sekarang
    int to_len = (arg_to->len_info > MAX_NAME_LEN) ? MAX_NAME_LEN : arg_to->len_info;
    memcpy(req.new_name, arg_to->info, to_len);
    req.new_name_len = to_len;

    uint8_t rc = 0;
    syscall(7, (uint32_t)&req, (uint32_t)&rc, 0);
}