#include "mkdir.h"

#define EXT2_ROOT_INO 1      // Root inode in EXT2
#define BLOCK_SIZE 512      // EXT2 block size

extern CurrentWorkingDirectory cwd;
CurrentWorkingDirectory cwd = {.neff = 0};
extern int8_t read_directory(struct EXT2DriverRequest *request);
extern struct EXT2DirectoryEntry *get_directory_entry(void *ptr, uint32_t offset);
extern char *get_entry_name(void *entry);
extern void framebuffer_write_string(uint8_t row, uint8_t col, const char* str, uint8_t fg, uint8_t bg);

void mkdir(Arg* argument) {
    // Parse nama direktori dari argument
    char dirname[256] = {0};
    
    // Copy nama direktori
    int name_len = (argument->len_info > 255) ? 255 : argument->len_info;
    memcpy(dirname, argument->info, name_len);
    dirname[name_len] = '\0';
    
    // Setup EXT2DriverRequest untuk mkdir (menggunakan write syscall seperti kernel)
    // Untuk sementara selalu buat di root directory
    struct EXT2DriverRequest folder_request = {
        .buf = NULL,                              // NULL untuk mkdir
        .name = dirname,                          // Nama direktori
        .name_len = name_len,                     // Panjang nama
        .parent_inode = get_current_directory_inode(), // Parent inode dari CWD
        .buffer_size = 0,                         // 0 untuk mkdir
        .is_directory = true                      // Flag direktori
    };
    
    // Call write syscall untuk membuat direktori
    uint8_t result;
    syscall(2, (uint32_t) &folder_request, (uint32_t) &result, 0);
    
    if (result == 0) {
        framebuffer_write_string(9, 0, "Directory created successfully\n", 0xF, 0x0);

    } else {
        // Handle error codes
        switch (result) {
            case 1:
                framebuffer_write_string(10, 0, "Error: Directory already exists\n", 0xF, 0x0);
                //printf("Error: Directory already exists\n");
                break;
            case 2:
                framebuffer_write_string(10, 0, "Error: Invalid directory name\n", 0xF, 0x0);
                break;
            case 3:
                framebuffer_write_string(10, 0, "Error: No space left on device\n", 0xF, 0x0);
                break;
            case 4:
                framebuffer_write_string(10, 0, "Error: Permission denied\n", 0xF, 0x0);
                break;
            default:
                framebuffer_write_string(10, 0, "Failed to create directory\n", 0xF, 0x0);
                break;
        }
    }
}

void mkdir_simple(char* dir_name) {
    uint8_t name_len = strlen(dir_name);
    
    struct EXT2DriverRequest folder_request = {
        .buf = NULL,
        .name = dir_name,
        .name_len = name_len,
        .parent_inode = EXT2_ROOT_INO,
        .buffer_size = 0,
        .is_directory = true
    };
    
    uint8_t result;
    syscall(2, (uint32_t) &folder_request, (uint32_t) &result, 0);
    
    if (result == 0) {
        framebuffer_write_string(10, 0, "Directory created in root.\n", 0xF, 0x0);
        //printf("Directory '%s' created in root.\n", dir_name);
    } else {
        framebuffer_write_string(10, 0, "Failed to create directory\n", 0xF, 0x0);
        //printf("Failed to create directory '%s'. Error: %d\n", dir_name, result);
    }
}

uint32_t get_current_directory_inode() {
    if (cwd.neff == 0) {
        return EXT2_ROOT_INO;
    }
    
    uint32_t current_inode = EXT2_ROOT_INO;
    
    for (uint32_t i = 0; i < cwd.neff; i++) {
        char dirname[256] = {0};
        memcpy(dirname, cwd.path[i].info, cwd.path[i].len_info);
        dirname[cwd.path[i].len_info] = '\0';
        
        uint32_t next_inode = get_directory_inode_number(current_inode, dirname, cwd.path[i].len_info);
        if (next_inode == 0) {
            //printf("Warning: Invalid path in CWD, resetting to root\n");
            cwd.neff = 0;
            return EXT2_ROOT_INO;
        }
        current_inode = next_inode;
    }
    
    return current_inode;
}

// void print_current_path() {
//     if (cwd.neff == 0) {
//         printf("/");
//         return;
//     }
    
//     for (uint32_t i = 0; i < cwd.neff; i++) {
//         printf("/");
//         for (uint32_t j = 0; j < cwd.path[i].len_info; j++) {
//             printf("%c", cwd.path[i].info[j]);
//         }
//     }
// }

// int add_to_cwd_path(char* dirname) {
//     if (cwd.neff >= 10) {
//         //printf("Error: Path too deep (max 10 directories)\n");
//         return -1;
//     }
    
//     uint8_t len = strlen(dirname);
//     memcpy(cwd.path[cwd.neff].info, dirname, len);
//     cwd.path[cwd.neff].len_info = len;
//     cwd.path[cwd.neff].len_ext = 0;
//     cwd.neff++;
    
//     return 0;
// }

// // Helper function untuk remove last directory dari CWD path
// void remove_from_cwd_path() {
//     if (cwd.neff > 0) {
//         cwd.neff--;
//         // Clear the removed entry
//         memset(&cwd.path[cwd.neff], 0, sizeof(Arg));
//     }
// }

uint32_t get_directory_inode_number(uint32_t parent_inode, char* dir_name, uint8_t name_len) {
    uint8_t dir_buffer[BLOCK_SIZE];
    uint32_t found_inode = 0;
    
    struct EXT2DriverRequest read_req = {
        .buf = dir_buffer,
        .name = NULL,
        .name_len = 0,
        .parent_inode = parent_inode,
        .buffer_size = BLOCK_SIZE,
        .is_directory = true
    };
    
    if (read_directory(&read_req) == 0) {
        uint32_t offset = 0;

        while (offset < BLOCK_SIZE) {
            struct EXT2DirectoryEntry* entry = get_directory_entry(dir_buffer, offset);
            if (entry->inode == 0 && entry->rec_len == 0) break;
            if (entry->rec_len == 0) break;
            if (entry->inode != 0 && 
                entry->name_len == name_len && 
                memcmp(get_entry_name(entry), dir_name, name_len) == 0) {
                found_inode = entry->inode;
                break;
            }
            if (offset + entry->rec_len > BLOCK_SIZE) break;
            offset += entry->rec_len;
        }
    }
    
    return found_inode;
}