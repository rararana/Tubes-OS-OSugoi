#include "cd.h"

extern CP cursor_position;
extern CurrentWorkingDirectory current_working_directory;
uint32_t current_directory_inode = EXT2_ROOT_INO;

void cd_root() {
    current_working_directory.neff = 0;
    current_directory_inode = EXT2_ROOT_INO;
    cd_refresh();
}

// Fungsi untuk menyegarkan tampilan UI atau variabel terkait CWD
void cd_refresh() {
    puts("\n", NULL, &cursor_position);
    puts("Working Directory: /", NULL, &cursor_position);
    for (uint32_t i = 0; i < current_working_directory.neff; i++) {
        puts(current_working_directory.path[i].info, NULL, &cursor_position);
        puts("/", NULL, &cursor_position);
    }
    puts("\n> ", NULL, &cursor_position);
}

// Fungsi utama untuk berpindah direktori
void cd(Arg* argument) {
    if (argument->len_info == 0) {
        puts("Path kosong.\n", NULL, &cursor_position);
        return;
    }
    if (argument->info[0] == '.' && argument->info[1] == '.' && argument->len_info == 2) {
        if (current_working_directory.neff == 0) {
            puts("Sudah di root.\n", NULL, &cursor_position);
            return;
        }
        current_working_directory.neff--;
        current_directory_inode = get_parent_inode(current_directory_inode);  // fungsi ini harus bisa bekerja tanpa current_dir juga
        cd_refresh();
        return;
    }
    struct EXT2Inode* inode_target = get_inode_by_name_from_parent(
        current_directory_inode,
        argument->info,
        argument->len_info
    );
    if (inode_target == NULL) {
        puts("Direktori tidak ditemukan.\n", NULL, &cursor_position);
        return;
    }
    if ((inode_target->i_mode & EXT2_S_IFDIR) == 0) {
        puts("Bukan direktori.\n", NULL, &cursor_position);
        return;
    }
    strncpy(current_working_directory.path[current_working_directory.neff].info,
            argument->info, argument->len_info);
    current_working_directory.path[current_working_directory.neff].info[argument->len_info] = '\0';
    current_working_directory.path[current_working_directory.neff].len_info = argument->len_info;
    current_working_directory.neff++;
    current_directory_inode = inode_target->i_block[0];;
    cd_refresh();
}