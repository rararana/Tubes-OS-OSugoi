#include "mv.h"

static uint32_t get_name_and_parent_inode_from_path(const char *path, uint32_t cwd_inode, char *name_buffer, uint8_t *name_len_out) {
    const char *last_slash = strrchr(path, '/');
    uint32_t parent_inode;
    const char *name_part;

    if (last_slash == NULL) {
        parent_inode = cwd_inode;
        name_part = path;
    } else {
        if (last_slash == path) { 
            parent_inode = EXT2_ROOT_INO;
            name_part = path + 1;
        } else {
            char parent_path_temp[MAX_PATH_LEN];
            uint32_t parent_path_len = last_slash - path;
            if (parent_path_len >= MAX_PATH_LEN) parent_path_len = MAX_PATH_LEN -1;
            strncpy(parent_path_temp, path, parent_path_len);
            parent_path_temp[parent_path_len] = '\0';
            
            name_part = last_slash + 1;

            // struct EXT2DriverRequest parent_stat_req;
            // int8_t stat_ret;
            // char temp_stat_buf[16]; 
            
            // uint32_t current_resolve_inode = EXT2_ROOT_INO;
            // if (parent_path_temp[0] != '/') {
            //      current_resolve_inode = cwd_inode;
            // }

            if (strcmp(parent_path_temp, "/") == 0 || parent_path_len == 0) {
                 parent_inode = EXT2_ROOT_INO;
            } else {
                // Placeholder: Full path resolution to inode is complex without specific syscall
                // This basic attempt will only work for simple cases or fail
                // For now, if parent_path_temp is not "/", assume it's relative to CWD or root (if starts with /)
                // This part needs a robust path_to_inode syscall for correctness
                parent_inode = EXT2_ROOT_INO; // Fallback, likely incorrect for nested paths
                if (parent_path_temp[0] != '/') {
                    parent_inode = cwd_inode; 
                }
            }
        }
    }

    *name_len_out = strlen(name_part);
    // if (*name_len_out > MAX_NAME_LEN) *name_len_out = MAX_NAME_LEN;
    strncpy(name_buffer, name_part, *name_len_out);
    name_buffer[*name_len_out] = '\0';
    
    return parent_inode;
}

static uint32_t get_inode_if_is_directory(uint32_t parent_inode_of_target, const char* target_name, uint8_t target_name_len) {
    if (target_name == NULL || target_name_len == 0) return 0;

    char dir_entries_buffer[1024];
    struct EXT2DriverRequest dir_req;
    int8_t readdir_retcode;

    dir_req.buf = dir_entries_buffer;
    dir_req.buffer_size = sizeof(dir_entries_buffer);
    dir_req.parent_inode = parent_inode_of_target;
    dir_req.name = NULL; 
    dir_req.name_len = 0; 
    dir_req.is_directory = true;

    syscall(1, (uint32_t)&dir_req, (uint32_t)&readdir_retcode, 0);

    if (readdir_retcode == 0) {
        uint32_t offset = 0;
        struct EXT2DirectoryEntry *entry;
        while (offset < dir_req.buffer_size ) {
            entry = (struct EXT2DirectoryEntry *)(dir_entries_buffer + offset);
            if (entry->inode == 0 || entry->rec_len == 0) break;

            if (entry->name_len == target_name_len) {
                char *current_entry_name_ptr = NULL;
                syscall(11, (uint32_t)entry, (uint32_t)&current_entry_name_ptr, 0);
                if (current_entry_name_ptr && memcmp(current_entry_name_ptr, target_name, target_name_len) == 0) {
                    if (entry->file_type == EXT2_FT_DIR) {
                        return entry->inode;
                    } else {
                        return 0; 
                    }
                }
            }
            offset += entry->rec_len;
            if (entry->rec_len == 0) break;
        }
    }
    return 0; 
}


void mv_command(char* args[], int arg_count) {
    if (arg_count != 2) {
        char msg_usage[] = "Usage: mv <source> <target>\n";
        putsAttribute pa = {strlen(msg_usage), COLOR_WHITE};
        syscall(6, (uint32_t)msg_usage, (uint32_t)&pa, (uint32_t)&cursor_position);
        print_newline();
        return;
    }

    char *source_full_path = args[0];
    char *target_full_path = args[1];

    struct EXT2RenameOrMoveRequest mv_req_params;
    int8_t retcode;
    char temp_old_name_buf[MAX_NAME_LEN + 1];
    char temp_new_name_buf[MAX_NAME_LEN + 1];
    // char temp_target_parent_path_buf[MAX_PATH_LEN];
    char temp_target_basename_buf[MAX_NAME_LEN + 1];

    mv_req_params.old_parent_inode_num = get_name_and_parent_inode_from_path(source_full_path, current_working_directory.current_inode, temp_old_name_buf, &mv_req_params.old_name_len);
    strncpy(mv_req_params.old_name, temp_old_name_buf, mv_req_params.old_name_len);
    mv_req_params.old_name[mv_req_params.old_name_len] = '\0';

    if (mv_req_params.old_name_len == 0) {
        char err_msg[] = "mv: invalid source.\n";
        putsAttribute pa_err = {strlen(err_msg), COLOR_LIGHT_RED};
        syscall(6, (uint32_t)err_msg, (uint32_t)&pa_err, (uint32_t)&cursor_position);
        print_newline();
        return;
    }

    uint32_t target_parent_inode_for_stat;
    uint8_t target_basename_len;
    target_parent_inode_for_stat = get_name_and_parent_inode_from_path(target_full_path, current_working_directory.current_inode, temp_target_basename_buf, &target_basename_len);
    
    uint32_t target_path_as_dir_inode = 0;
    if (target_basename_len > 0) {
       target_path_as_dir_inode = get_inode_if_is_directory(target_parent_inode_for_stat, temp_target_basename_buf, target_basename_len);
    }


    if (target_path_as_dir_inode != 0) {
        mv_req_params.new_parent_inode_num = target_path_as_dir_inode;
        strncpy(mv_req_params.new_name, temp_old_name_buf, mv_req_params.old_name_len);
        mv_req_params.new_name[mv_req_params.old_name_len] = '\0';
        mv_req_params.new_name_len = mv_req_params.old_name_len;
    } else {
        mv_req_params.new_parent_inode_num = get_name_and_parent_inode_from_path(target_full_path, current_working_directory.current_inode, temp_new_name_buf, &mv_req_params.new_name_len);
        strncpy(mv_req_params.new_name, temp_new_name_buf, mv_req_params.new_name_len);
        mv_req_params.new_name[mv_req_params.new_name_len] = '\0';
    }
    
    if (mv_req_params.new_name_len == 0) {
        char err_msg[] = "mv: invalid target.\n";
        putsAttribute pa_err = {strlen(err_msg), COLOR_LIGHT_RED};
        syscall(6, (uint32_t)err_msg, (uint32_t)&pa_err, (uint32_t)&cursor_position);
        print_newline();
        return;
    }

    if (mv_req_params.old_parent_inode_num == mv_req_params.new_parent_inode_num &&
        mv_req_params.old_name_len == mv_req_params.new_name_len &&
        memcmp(mv_req_params.old_name, mv_req_params.new_name, mv_req_params.old_name_len) == 0) {
        char msg[] = "mv: source and target are the same.\n";
        putsAttribute pa = {strlen(msg), COLOR_WHITE};
        syscall(6, (uint32_t)msg, (uint32_t)&pa, (uint32_t)&cursor_position);
        print_newline();
        return;
    }

    syscall(12, (uint32_t)&mv_req_params, (uint32_t)&retcode, 0);

    if (retcode != 0) {
        // char err_prefix[] = "mv: operation failed (code ";
        // char err_suffix[] = ")\n";
        // char code_buf[4]; // Cukup untuk -127 hingga 127
        
        // Buat fungsi itoa sederhana jika belum ada di stdlib Anda
        // Untuk sementara, tampilkan kode error mentah atau pesan generik
        if (retcode == 1) { char msg[] = "mv: source not found or target is problematic.\n"; putsAttribute pa={strlen(msg), COLOR_LIGHT_RED}; syscall(6, (uint32_t)msg, (uint32_t)&pa, (uint32_t)&cursor_position); }
        else if (retcode == 2) { char msg[] = "mv: target already exists.\n"; putsAttribute pa={strlen(msg), COLOR_LIGHT_RED}; syscall(6, (uint32_t)msg, (uint32_t)&pa, (uint32_t)&cursor_position); }
        else if (retcode == 3) { char msg[] = "mv: invalid parent directory.\n"; putsAttribute pa={strlen(msg), COLOR_LIGHT_RED}; syscall(6, (uint32_t)msg, (uint32_t)&pa, (uint32_t)&cursor_position); }
        else if (retcode == 4) { char msg[] = "mv: cannot move a directory into itself.\n"; putsAttribute pa={strlen(msg), COLOR_LIGHT_RED}; syscall(6, (uint32_t)msg, (uint32_t)&pa, (uint32_t)&cursor_position); }
        else { char msg[] = "mv: operation failed with unknown code.\n"; putsAttribute pa={strlen(msg), COLOR_LIGHT_RED}; syscall(6, (uint32_t)msg, (uint32_t)&pa, (uint32_t)&cursor_position); }
        print_newline();
    } else {
        // Jika operasi mv berhasil dan path CWD mungkin terpengaruh, idealnya CWD di-refresh.
        // Contoh: jika Anda ada di /a dan melakukan `mv /a /b`, maka CWD string "/a" tidak valid lagi.
        // Atau jika Anda di /a/c dan melakukan `mv /a /z`, CWD string "/a/c" menjadi "/z/c".
        // Ini kompleks dan membutuhkan cara untuk mendapatkan path string baru dari inode CWD saat ini.
        // Untuk saat ini, kita tidak mengupdate CWD string secara otomatis setelah mv.
    }
}