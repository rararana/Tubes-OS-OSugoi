#include "cp.h"
#include "../user/user-shell.h"        
#include "../stdlib/string.h"

#define CP_BUF_SIZE 4096 //max sementara              

void cp(Arg *src_arg, Arg *dst_arg)
{
    char src[256] = {0}, dst[256] = {0};
    int slen = (src_arg->len_info > 255) ? 255 : src_arg->len_info;
    int dlen = (dst_arg->len_info > 255) ? 255 : dst_arg->len_info;
    memcpy(src, src_arg->info, slen);
    memcpy(dst, dst_arg->info, dlen);

    static uint8_t buf[CP_BUF_SIZE];
    struct EXT2DriverRequest rreq = {
        .buf          = buf,
        .name         = src,
        .name_len     = slen,
        .parent_inode = current_working_directory.current_inode,
        .buffer_size  = CP_BUF_SIZE,
        .is_directory = false
    };
    int8_t rc;
    syscall(0, (uint32_t)&rreq, (uint32_t)&rc, 0);   
    if (rc != 0) { print_unknown("cp", 2); return; }

    uint32_t bytes_read = rreq.buffer_size;          

    struct EXT2DriverRequest wreq = {
        .buf          = buf,
        .name         = dst,
        .name_len     = dlen,
        .parent_inode = current_working_directory.current_inode,
        .buffer_size  = bytes_read,
        .is_directory = false
    };
    syscall(2, (uint32_t)&wreq, (uint32_t)&rc, 0);   
    if (rc != 0) { print_unknown("cp", 2); }
}
