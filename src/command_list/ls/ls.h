#ifndef _COMMAND_LS
#define _COMMAND_LS

#include "../../user/user-shell.h"
#include "../../filesystem/ext2.h"
#include "../../interrupt/command.h"

/**
 * Menampilkan isi current working directory ke layar.
 * @param argument Pointer ke Arg, tapi saat ini argumen tidak digunakan.
 */
void ls (Arg* argument);

#endif