#ifndef _COMMAND_CD
#define _COMMAND_CD

#include "../../user/user-shell.h"
#include "../../filesystem/ext2.h"
#include "../../interrupt/command.h"

/**
 * Change current working directory to root
 */
void cd_root();

/**
 * Refresh current working directory state (update variables, UI, etc.)
 */
void cd_refresh();

/**
 * Change directory to the given path
 * @param argument Pointer to argument struct containing target path
 */
void cd(Arg* argument);

#endif