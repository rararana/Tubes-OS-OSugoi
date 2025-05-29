// ls.h
#ifndef LS_H
#define LS_H

#include "../user/user-shell.h"         // Untuk syscall, CurrentWorkingDirectory, cursor_position, putsAttribute, COLOR_ defines
// #include "../filesystem/ext2.h" // Untuk EXT2DriverRequest, EXT2DirectoryEntry, EXT2_FT_DIR, get_entry_name
#include "../stdlib/string.h"   // Untuk strlen, memset (jika diperlukan, tapi user-shell.h sudah include)


void ls_command(void);

#endif // LS_H