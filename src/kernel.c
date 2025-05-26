#include <stdint.h>
#include "header/cpu/gdt.h"
#include "header/driver/framebuffer.h"
#include "header/kernel-entrypoint.h"
#include "header/cpu/interrupt.h"
#include "header/cpu/idt.h"
#include "header/driver/keyboard.h"
#include "header/driver/disk.h"
#include "header/driver/ext2.h" 
#include <stdbool.h>
#include "header/stdlib/string.h" 

void test_ext2_write(void) {
    framebuffer_write_string(9, 0, "test_ext2_write: Starting tests...", 0x0F, 0x00);
    int8_t result;
    char msg_buffer[TERMINAL_WIDTH + 1];

    struct EXT2DriverRequest file_request;
    char file_name[] = "testfile";
    char file_content[] = "lorem ipsum dolor sit amet";

    file_request.buf = (void*)file_content;
    file_request.name = file_name;
    file_request.name_len = strlen(file_name);
    file_request.parent_inode = EXT2_ROOT_INO; 
    file_request.buffer_size = strlen(file_content);
    file_request.is_directory = false;

    result = write(&file_request);
    if (result == 0) {
        sprintf(msg_buffer, "File '%s' created in root.", file_name);
        framebuffer_write_string(10, 0, msg_buffer, 0x0A, 0x00);
    } else {
        sprintf(msg_buffer, "Fail file '%s' in root. Err: %d", file_name, result);
        framebuffer_write_string(10, 0, msg_buffer, 0xCF, 0x00);
    }

    struct EXT2DriverRequest folder_request;
    char folder_name[] = "testfolder";
    
    folder_request.buf = NULL; 
    folder_request.name = folder_name;
    folder_request.name_len = strlen(folder_name);
    folder_request.parent_inode = EXT2_ROOT_INO; 
    folder_request.buffer_size = 0; 
    folder_request.is_directory = true; 

    result = write(&folder_request);
    if (result == 0) {
        sprintf(msg_buffer, "Folder '%s' created in root.", folder_name);
        framebuffer_write_string(11, 0, msg_buffer, 0x0A, 0x00);
    } else {
        sprintf(msg_buffer, "Fail folder '%s' in root. Err: %d", folder_name, result);
        framebuffer_write_string(11, 0, msg_buffer, 0xCF, 0x00);
    }

    framebuffer_write_string(12, 0, "test_ext2_write: Tests finished.", 0x0F, 0x00);
}

void test_ext2_write1(void) {
    framebuffer_write_string(13, 0, "test_ext2_write1: Starting...", 0x0F, 0x00);
    int8_t result;
    char msg_buffer[TERMINAL_WIDTH + 1];
    uint32_t testfolder1_inode_num = 0;

    struct EXT2DriverRequest folder_request;
    char folder_name[] = "testfolder1";
    
    folder_request.buf = NULL; 
    folder_request.name = folder_name;
    folder_request.name_len = strlen(folder_name);
    folder_request.parent_inode = EXT2_ROOT_INO; 
    folder_request.buffer_size = 0; 
    folder_request.is_directory = true; 

    result = write(&folder_request);
    if (result == 0) {
        sprintf(msg_buffer, "Folder '%s' created in root.", folder_name);
        framebuffer_write_string(14, 0, msg_buffer, 0x0A, 0x00);
        
        // Get inode of testfolder1
        struct EXT2Inode* folder_inode = get_inode_by_name_from_parent(EXT2_ROOT_INO, folder_name, strlen(folder_name));
        if (folder_inode) {
            // Need to find the actual inode number. get_inode returns a pointer to a static buffer.
            // We need to search for the entry in root to get its inode number.
            uint8_t root_dir_buffer[BLOCK_SIZE];
            struct EXT2DriverRequest root_read_req;
            root_read_req.buf = root_dir_buffer;
            root_read_req.name_len = 0;
            root_read_req.name = NULL;
            root_read_req.parent_inode = EXT2_ROOT_INO;
            root_read_req.buffer_size = BLOCK_SIZE;
            root_read_req.is_directory = true;

            if (read_directory(&root_read_req) == 0) {
                uint32_t offset = 0;
                while(offset < BLOCK_SIZE) {
                    struct EXT2DirectoryEntry* entry = get_directory_entry(root_dir_buffer, offset);
                    if(entry->inode == 0 && entry->rec_len == 0) break;
                    if(entry->rec_len == 0) break;
                    if(entry->inode != 0 && entry->name_len == strlen(folder_name) && 
                       memcmp(get_entry_name(entry), folder_name, strlen(folder_name)) == 0) {
                        testfolder1_inode_num = entry->inode;
                        break;
                    }
                    if (offset + entry->rec_len > BLOCK_SIZE) break;
                    offset += entry->rec_len;
                }
            }
            if (testfolder1_inode_num == 0) {
                 sprintf(msg_buffer, "Could not find inode for '%s'", folder_name);
                 framebuffer_write_string(15, 0, msg_buffer, 0xCF, 0x00);
            }
        } else {
            sprintf(msg_buffer, "get_inode_by_name_from_parent failed for '%s'", folder_name);
            framebuffer_write_string(15, 0, msg_buffer, 0xCF, 0x00);
        }
    } else {
        sprintf(msg_buffer, "Fail folder '%s' in root. Err: %d", folder_name, result);
        framebuffer_write_string(14, 0, msg_buffer, 0xCF, 0x00);
    }

    if (testfolder1_inode_num != 0) {
        struct EXT2DriverRequest file_request;
        char file_name[] = "testfile1";
        char file_content[] = "lorem ipsum dolor sit";

        file_request.buf = (void*)file_content;
        file_request.name = file_name;
        file_request.name_len = strlen(file_name);
        file_request.parent_inode = testfolder1_inode_num; // Parent is testfolder1
        file_request.buffer_size = strlen(file_content);
        file_request.is_directory = false;

        result = write(&file_request);
        if (result == 0) {
            sprintf(msg_buffer, "File '%s' created in '%s'.", file_name, folder_name);
            framebuffer_write_string(15, 0, msg_buffer, 0x0A, 0x00);
        } else {
            sprintf(msg_buffer, "Fail file '%s' in '%s'. Err: %d", file_name, folder_name, result);
            framebuffer_write_string(15, 0, msg_buffer, 0xCF, 0x00);
        }
    }

    framebuffer_write_string(16, 0, "test_ext2_write1: Finished.", 0x0F, 0x00);
}

void test_ext2_read_directory(void) {
    framebuffer_write_string(17, 0, "test_ext2_read_directory: Reading root...", 0x0F, 0x00);
    
    struct EXT2DriverRequest read_req;
    uint8_t dir_buffer[BLOCK_SIZE]; 
    char entry_display_buffer[TERMINAL_WIDTH + 1]; 

    read_req.buf = dir_buffer;
    read_req.name_len = 0; 
    read_req.name = NULL;  
    read_req.parent_inode = EXT2_ROOT_INO;
    read_req.buffer_size = BLOCK_SIZE;
    read_req.is_directory = true; 

    int8_t result = read_directory(&read_req);
    char msg_buffer[TERMINAL_WIDTH + 1];

    if (result == 0) {
        sprintf(msg_buffer, "Root dir read. Entries (max %d lines):", TERMINAL_HEIGHT - 20 -1); // Adjusted line count
        framebuffer_write_string(18, 0, msg_buffer, 0x0A, 0x00);
        uint32_t offset = 0;
        int line = 19;
        while (offset < BLOCK_SIZE && line < TERMINAL_HEIGHT -1) {
            struct EXT2DirectoryEntry *entry = get_directory_entry(dir_buffer, offset);

            if (entry->inode == 0 && entry->rec_len == 0) break; 
            if (entry->rec_len == 0) break; 

            if (entry->inode != 0) {
                char *name = get_entry_name(entry);
                uint8_t name_length_to_copy = entry->name_len;
                
                
                memcpy(entry_display_buffer, name, name_length_to_copy);
                entry_display_buffer[name_length_to_copy] = '\0'; 

                framebuffer_write_string(line++, 2, entry_display_buffer, 0x0F, 0x00);
            }
            
            if (offset + entry->rec_len > BLOCK_SIZE) break;
            offset += entry->rec_len;
        }
    } else {
        sprintf(msg_buffer, "Fail read root dir. Err: %d", result);
        framebuffer_write_string(18, 0, msg_buffer, 0xCF, 0x00);
    }
}


void test_ext2_read_file(void) {
    framebuffer_write_string(22, 0, "test_ext2_read_file: Reading 'testfolder1/testfile1'...", 0x0F, 0x00);
    
    struct EXT2DriverRequest read_file_req;
    char folder_to_find_name[] = "testfolder1";
    char file_to_read_name[] = "testfile1";
    uint8_t file_buffer[256]; 
    char msg_buffer[TERMINAL_WIDTH + 1];
    uint32_t testfolder1_inode_num_read = 0;

    // First, find inode of "testfolder1"
    uint8_t root_dir_buffer_for_find[BLOCK_SIZE];
    struct EXT2DriverRequest root_find_req;
    root_find_req.buf = root_dir_buffer_for_find;
    root_find_req.name_len = 0;
    root_find_req.name = NULL;
    root_find_req.parent_inode = EXT2_ROOT_INO;
    root_find_req.buffer_size = BLOCK_SIZE;
    root_find_req.is_directory = true;

    if (read_directory(&root_find_req) == 0) {
        uint32_t offset = 0;
        while(offset < BLOCK_SIZE) {
            struct EXT2DirectoryEntry* entry = get_directory_entry(root_dir_buffer_for_find, offset);
            if(entry->inode == 0 && entry->rec_len == 0) break;
            if(entry->rec_len == 0) break;
            if(entry->inode != 0 && entry->name_len == strlen(folder_to_find_name) && 
               memcmp(get_entry_name(entry), folder_to_find_name, strlen(folder_to_find_name)) == 0) {
                testfolder1_inode_num_read = entry->inode;
                break;
            }
            if (offset + entry->rec_len > BLOCK_SIZE) break;
            offset += entry->rec_len;
        }
    }

    if (testfolder1_inode_num_read == 0) {
        sprintf(msg_buffer, "Read test: Folder '%s' not found in root.", folder_to_find_name);
        framebuffer_write_string(23, 0, msg_buffer, 0xCF, 0x00);
        framebuffer_write_string(TERMINAL_HEIGHT -2, 0, "test_ext2_read_file: Finished (folder find fail).", 0x0F, 0x00);
        return;
    }
    sprintf(msg_buffer, "Read test: Found '%s' inode: %d", folder_to_find_name, testfolder1_inode_num_read);
    framebuffer_write_string(23, 0, msg_buffer, 0x0B, 0x00);


    read_file_req.name = file_to_read_name;
    read_file_req.name_len = strlen(file_to_read_name);
    read_file_req.parent_inode = testfolder1_inode_num_read; // Parent is testfolder1
    read_file_req.buf = file_buffer;
    read_file_req.buffer_size = sizeof(file_buffer) -1; 
    read_file_req.is_directory = false;

    int8_t result = read(read_file_req); 

    if (result == 0) {
        struct EXT2Inode* file_inode = get_inode_by_name_from_parent(testfolder1_inode_num_read, file_to_read_name, strlen(file_to_read_name));
        uint32_t bytes_actually_in_file = 0;
        if (file_inode) {
            bytes_actually_in_file = file_inode->i_size;
        }
        
        uint32_t bytes_to_display = read_file_req.buffer_size;
        if (bytes_actually_in_file < read_file_req.buffer_size) {
            bytes_to_display = bytes_actually_in_file;
        }
        file_buffer[bytes_to_display] = '\0'; 

        sprintf(msg_buffer, "Read '%s/%s' OK: %s",folder_to_find_name, file_to_read_name, (char*)file_buffer);
        framebuffer_write_string(10, 0, msg_buffer, 0x0A, 0x00);

    } else {
        sprintf(msg_buffer, "Fail read file '%s/%s'. Err: %d",folder_to_find_name, file_to_read_name, result);
        framebuffer_write_string(10, 0, msg_buffer, 0xCF, 0x00);
    }
     framebuffer_write_string(TERMINAL_HEIGHT -2, 0, "test_ext2_read_file: Finished.", 0x0F, 0x00);
}

void test_ext2_delete_file(void) {
    framebuffer_write_string(9, 0, "test_ext2_delete: Deleting 'testfile'...", 0x0F, 0x00);
    char msg_buffer[TERMINAL_WIDTH + 1];

    struct EXT2DriverRequest del_req;
    char file_to_delete[] = "testfile";

    del_req.name = file_to_delete;
    del_req.name_len = strlen(file_to_delete);
    del_req.parent_inode = EXT2_ROOT_INO;
    del_req.buf = NULL; // Tidak digunakan untuk delete
    del_req.buffer_size = 0; // Tidak digunakan untuk delete
    del_req.is_directory = false; // Menghapus file

    int8_t result = delete(del_req); // delete() menerima by value sesuai ext2.h

    if (result == 0) {
        sprintf(msg_buffer, "File '%s' deleted successfully from root.", file_to_delete);
        framebuffer_write_string(10, 0, msg_buffer, 0x0A, 0x00);
    } else {
        sprintf(msg_buffer, "Failed to delete '%s'. Error: %d", file_to_delete, result);
        framebuffer_write_string(10, 0, msg_buffer, 0xCF, 0x00);
    }
    framebuffer_write_string(TERMINAL_HEIGHT -1, 0, "test_ext2_delete: Finished.", 0x0F, 0x00);
}

void test_ext2_delete_folder(void) {
    framebuffer_write_string(9, 0, "test_ext2_delete: Deleting 'testfolder'...", 0x0F, 0x00);
    char msg_buffer[TERMINAL_WIDTH + 1];

    struct EXT2DriverRequest del_req;
    char folder_to_delete[] = "testfolder";

    del_req.name = folder_to_delete;
    del_req.name_len = strlen(folder_to_delete);
    del_req.parent_inode = EXT2_ROOT_INO;
    del_req.buf = NULL; // Tidak digunakan untuk delete
    del_req.buffer_size = 0; // Tidak digunakan untuk delete
    del_req.is_directory = true; // Menghapus Folder

    int8_t result = delete(del_req); // delete() menerima by value sesuai ext2.h

    if (result == 0) {
        sprintf(msg_buffer, "Folder '%s' deleted successfully from root.", folder_to_delete);
        framebuffer_write_string(10, 0, msg_buffer, 0x0A, 0x00);
    } else {
        sprintf(msg_buffer, "Failed to delete '%s'. Error: %d", folder_to_delete, result);
        framebuffer_write_string(10, 0, msg_buffer, 0xCF, 0x00);
    }
    framebuffer_write_string(TERMINAL_HEIGHT -1, 0, "test_ext2_delete: Finished.", 0x0F, 0x00);
}


void kernel_setup(void) {
    // Initialize system components
    load_gdt(&_gdt_gdtr);
    pic_remap();
    initialize_idt();
    activate_keyboard_interrupt();
    framebuffer_clear();
    framebuffer_set_cursor(0, 0);
    
    keyboard_state_activate();
    
    initialize_filesystem_ext2();
    framebuffer_write_string(8, 0, "Filesystem initialized.", 0x0F, 0x00);

    // test_ext2_write();
    // test_ext2_write1();
    // test_ext2_read_directory(); 
    // test_ext2_read_file(); 

    // test_ext2_delete_file();
    test_ext2_delete_folder();
    
    while (true);
}