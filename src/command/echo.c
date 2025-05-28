#include "echo.h"

bool parse_echo_args(const char *line, EchoArgs *out) {
    const char *p = line;
    while (*p == ' ') p++;               

    if (*p != '\'') return false;          
    p++;                                  

    while (*p && *p != '\'' &&
           out->len_content < sizeof(out->content)-1) {
        out->content[out->len_content++] = *p++;
    }
    if (*p != '\'') return false;          
    out->content[out->len_content] = '\0';
    p++;                                  

    while (*p == ' ') p++;               
    // if (*p != '>') return false;          
    // p++;                                  
    // while (*p == ' ') p++;                

    while (*p && *p != ' ' &&
           out->len_filename < sizeof(out->filename)-1) {
        out->filename[out->len_filename++] = *p++;
    }
    out->filename[out->len_filename] = '\0';

    return (out->len_content && out->len_filename);
}

void echo(const EchoArgs *args) {
    struct EXT2DriverRequest req = {
        .buf          = (void*) args->content,
        .name         = (char*) args->filename,
        .name_len     = args->len_filename,
        .parent_inode = current_working_directory.current_inode,
        .buffer_size  = args->len_content,
        .is_directory = false
    };
    int8_t ret;
    syscall(2, (uint32_t)&req, (uint32_t)&ret, 0);
}