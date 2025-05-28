#ifndef _ECHO_H
#define _ECHO_H

#include "../filesystem/ext2.h"
#include "user/user-shell.h"

typedef struct {
    char     content[512];
    uint32_t len_content;
    char     filename[256];
    uint8_t  len_filename;
} EchoArgs;

bool  parse_echo_args(const char *line, EchoArgs *out);
void  echo(const EchoArgs *args);

#endif