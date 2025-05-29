#include "find.h"

static void find_recursive(uint32_t current_dir_inode, char* current_path_str, const char* target_filename, uint8_t target_filename_len) {
    char dir_buffer[FIND_DIR_BUFFER_SIZE];
    struct EXT2DriverRequest request;
    int8_t readdir_retcode;
    char next_path_buffer[MAX_PATH_LEN];
    putsAttribute path_print_attr;

    path_print_attr.text_color = COLOR_WHITE;

    request.buf = dir_buffer;
    request.buffer_size = FIND_DIR_BUFFER_SIZE;
    request.parent_inode = current_dir_inode;
    request.name = NULL;
    request.name_len = 0;
    request.is_directory = true;

    syscall(1, (uint32_t)&request, (uint32_t)&readdir_retcode, 0);

    if (readdir_retcode == 0) {
        uint32_t offset = 0;
        struct EXT2DirectoryEntry *entry;

        while (offset < request.buffer_size) {
            entry = (struct EXT2DirectoryEntry *)(dir_buffer + offset);

            if (entry->inode == 0 || entry->rec_len == 0) {
                break;
            }

            char *entry_name_ptr = NULL;
            syscall(11, (uint32_t)entry, (uint32_t)&entry_name_ptr, 0);

            if (entry_name_ptr == NULL) {
                offset += entry->rec_len;
                if (entry->rec_len == 0) break;
                continue;
            }
            
            if ((entry->name_len == 1 && entry_name_ptr[0] == '.') ||
                (entry->name_len == 2 && entry_name_ptr[0] == '.' && entry_name_ptr[1] == '.')) {
                offset += entry->rec_len;
                if (entry->rec_len == 0) break;
                continue;
            }

            if (entry->name_len == target_filename_len && 
                memcmp(entry_name_ptr, target_filename, target_filename_len) == 0) {
                
                strcpy(next_path_buffer, current_path_str);
                if (strcmp(current_path_str, "/") != 0) {
                    strcat(next_path_buffer, "/");
                }
                strncat(next_path_buffer, entry_name_ptr, entry->name_len);
                
                path_print_attr.count = strlen(next_path_buffer);
                syscall(6, (uint32_t)next_path_buffer, (uint32_t)&path_print_attr, (uint32_t)&cursor_position);
                print_newline();
            }

            if (entry->file_type == EXT2_FT_DIR) {
                strcpy(next_path_buffer, current_path_str);
                if (strcmp(current_path_str, "/") != 0) {
                    if (strlen(next_path_buffer) + 1 < MAX_PATH_LEN) { // Check for trailing slash
                        strcat(next_path_buffer, "/");
                    }
                }
                if (strlen(next_path_buffer) + entry->name_len < MAX_PATH_LEN) {
                    strncat(next_path_buffer, entry_name_ptr, entry->name_len);
                    find_recursive(entry->inode, next_path_buffer, target_filename, target_filename_len);
                }
            }
            
            offset += entry->rec_len;
            if (entry->rec_len == 0) break;
        }
    }
}

void find_command(char* args[], int arg_count) {
    if (arg_count != 1) {
        char msg_usage[] = "Usage: find <filename>\n";
        putsAttribute pa = {strlen(msg_usage), COLOR_WHITE};
        syscall(6, (uint32_t)msg_usage, (uint32_t)&pa, (uint32_t)&cursor_position);
        print_newline();
        return;
    }

    const char* filename_to_find = args[0];
    uint8_t filename_len = strlen(filename_to_find);

    // if (filename_len == 0 || filename_len > MAX_NAME_LEN) {
    //     char err_msg[] = "find: invalid filename.\n";
    //     putsAttribute pa_err = {strlen(err_msg), COLOR_LIGHT_RED};
    //     syscall(6, (uint32_t)err_msg, (uint32_t)&pa_err, (uint32_t)&cursor_position);
    //     print_newline();
    //     return;
    // }
    
    char initial_path[MAX_PATH_LEN];
    strcpy(initial_path, "/");

    find_recursive(EXT2_ROOT_INO, initial_path, filename_to_find, filename_len);
}