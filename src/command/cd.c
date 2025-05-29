// cd.c
#include "cd.h"
#include "../stdlib/string.h"

void cd_command(char *path) {
    struct EXT2DriverRequest request;
    int8_t retcode;
    
    // Handle empty path or NULL - go to root directory
    if (path == NULL || path[0] == '\0') {
        current_working_directory.current_inode = ROOT_INODE;
        // Update current working directory path to root
        strcpy(current_working_directory.current_path_string, "/");
        return;
    }
    
    // Handle special cases
    if (strcmp(path, ".") == 0) {
        // Stay in current directory - no change needed
        return;
    }
    
    if (strcmp(path, "..") == 0) {
        // Go to parent directory
        if (current_working_directory.current_inode == ROOT_INODE) {
            // Already at root, can't go up further
            return;
        }
        
        // Find parent directory by reading current directory and looking for ".." entry
        char dir_buffer[1024];
        request.buf = dir_buffer;
        request.buffer_size = 1024;
        request.parent_inode = current_working_directory.current_inode;
        request.name = NULL;
        request.name_len = 0;
        request.is_directory = true;
        
        syscall(1, (uint32_t)&request, (uint32_t)&retcode, 0);
        
        if (retcode == 0) {
            uint32_t offset = 0;
            struct EXT2DirectoryEntry *entry;
            
            while (offset < request.buffer_size) {
                entry = (struct EXT2DirectoryEntry *)(dir_buffer + offset);
                
                if (entry->inode == 0 || entry->rec_len == 0) {
                    break;
                }
                
                char *name = NULL;
                syscall(11, (uint32_t)entry, (uint32_t)&name, 0);
                
                if (name != NULL && name[0] == '.' && name[1] == '.' && entry->name_len == 2) {
                    // Found ".." entry - this is parent inode
                    current_working_directory.current_inode = entry->inode;
                    
                    // Update path by removing last directory component
                    char *last_slash = strrchr(current_working_directory.current_path_string, '/');
                    if (last_slash != NULL && last_slash != current_working_directory.current_path_string) {
                        *last_slash = '\0'; // Remove last component
                    } else {
                        strcpy(current_working_directory.current_path_string, "/"); // Go to root
                    }
                    return;
                }
                
                offset += entry->rec_len;
                if (entry->rec_len == 0) break;
            }
        }
        
        // If we can't find parent, show error
        show_cd_error("cd: cannot access parent directory");
        return;
    }
    
    // Handle absolute path (starts with '/')
    uint32_t target_inode;
    if (path[0] == '/') {
        target_inode = ROOT_INODE;
        path++; // Skip the leading '/'
        
        // If path is just "/", go to root
        if (*path == '\0') {
            current_working_directory.current_inode = ROOT_INODE;
            strcpy(current_working_directory.current_path_string, "/");
            return;
        }
    } else {
        // Relative path - start from current directory
        target_inode = current_working_directory.current_inode;
    }
    
    // Parse path components separated by '/'
    char path_copy[256];
    strcpy(path_copy, path);
    char *token = strtok(path_copy, "/");
    char new_path[256];
    
    // Initialize new_path based on whether we started from root or current dir
    if (path[0] == '/' || current_working_directory.current_inode == ROOT_INODE) {
        strcpy(new_path, "/");
    } else {
        strcpy(new_path, current_working_directory.current_path_string);
    }
    
    while (token != NULL) {
        // Skip empty tokens (caused by consecutive slashes)
        if (strlen(token) == 0) {
            token = strtok(NULL, "/");
            continue;
        }
        
        // Look for the directory in current target_inode
        if (!find_directory_entry(target_inode, token, &target_inode)) {
            show_cd_error("cd: no such file or directory");
            return;
        }
        
        // Update path
        if (strcmp(new_path, "/") != 0) {
            strcat(new_path, "/");
        }
        strcat(new_path, token);
        
        token = strtok(NULL, "/");
    }
    
    // Verify that target is actually a directory
    if (!is_directory(target_inode)) {
        show_cd_error("cd: not a directory");
        return;
    }
    
    // Success - update current working directory
    current_working_directory.current_inode = target_inode;
    strcpy(current_working_directory.current_path_string, new_path);
    char com[256];
    sprintf(com, "moved to %s", new_path);
    putsAttribute pa = {
        .count = strlen(com),
        .text_color = COLOR_GREEN,
    };
    syscall(6, (uint32_t) com, (uint32_t) &pa, (uint32_t) &cursor_position);
    print_newline();
}

// Helper function to find directory entry by name
bool find_directory_entry(uint32_t parent_inode, char *name, uint32_t *found_inode) {
    char dir_buffer[1024];
    struct EXT2DriverRequest request;
    int8_t retcode;
    
    request.buf = dir_buffer;
    request.buffer_size = 1024;
    request.parent_inode = parent_inode;
    request.name = NULL;
    request.name_len = 0;
    request.is_directory = true;
    
    syscall(1, (uint32_t)&request, (uint32_t)&retcode, 0);
    
    if (retcode != 0) {
        return false;
    }
    
    uint32_t offset = 0;
    struct EXT2DirectoryEntry *entry;
    
    while (offset < request.buffer_size) {
        entry = (struct EXT2DirectoryEntry *)(dir_buffer + offset);
        
        if (entry->inode == 0 || entry->rec_len == 0) {
            break;
        }
        
        // Get the name using syscall 11 (same as in ls.c)
        char *entry_name = NULL;
        syscall(11, (uint32_t)entry, (uint32_t)&entry_name, 0);
        
        if (entry_name != NULL && entry->name_len == strlen(name) && strcmp(entry_name, name) == 0) {
            *found_inode = entry->inode;
            return true;
        }
        
        offset += entry->rec_len;
        if (entry->rec_len == 0) break;
    }
    
    return false;
}

// Helper function to check if inode is a directory
bool is_directory(uint32_t inode) {
    // You might need to implement this based on your filesystem structure
    // This could involve reading the inode data and checking file type
    // For now, we'll use a simple approach - try to read it as directory
    char test_buffer[BLOCK_SIZE];
    struct EXT2DriverRequest request;
    int8_t retcode;
    
    request.buf = test_buffer;
    request.buffer_size = BLOCK_SIZE;
    request.parent_inode = inode;
    request.name = "";
    request.name_len = 0;
    request.is_directory = true;
    
    syscall(1, (uint32_t)&request, (uint32_t)&retcode, 0);
    
    return (retcode == 0); // If we can read it as directory, it's a directory
}

// Helper function to show error message
void show_cd_error(char *error_msg) {
    putsAttribute p_attr_err;
    p_attr_err.count = strlen(error_msg);
    p_attr_err.text_color = COLOR_LIGHT_RED;
    syscall(6, (uint32_t)error_msg, (uint32_t)&p_attr_err, (uint32_t)&cursor_position);
    cursor_position.row++;
    cursor_position.col = 0;
}