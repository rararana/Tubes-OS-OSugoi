#ifndef _CP_H
#define _CP_H

#include <stdint.h>
#include <stdbool.h>
#include "../filesystem/ext2.h"
#include "user/user-shell.h"

void cp(Arg *src, Arg *dst);

#endif
