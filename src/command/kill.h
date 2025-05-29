#ifndef _KILL_H
#define _KILL_H
#include "kill.h"
#include "../stdlib/string.h"     // strlen, memcpy kalau perlu
#include "../interrupt/interrupt.h"           // jika enum / #define nomor syscall dideklarasikan di sini
#include "../framebuffer/framebuffer.h"  // putsAttribute, COLOR_*, cursor_position
#include "../user/user-shell.h"   // print_unknown(), print_newline() → sesuaikan

void kill(Arg *argument);

#endif