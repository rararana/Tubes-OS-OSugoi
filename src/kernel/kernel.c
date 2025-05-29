#include <stdint.h>
#include <stdbool.h>
#include "../gdt/gdt.h"
#include "../framebuffer/framebuffer.h"
#include "../kernel/kernel-entrypoint.h"
#include "../interrupt/interrupt.h"
#include "../interrupt/idt.h"
#include "../keyboard/keyboard.h"
#include "../filesystem/disk.h"
#include "../filesystem/ext2.h"
#include "../stdlib/string.h"
#include "../paging/paging.h"
#include "../process/process.h"
#include "../scheduler/scheduler.h"
#include "../definitions.h"

extern struct PageDirectory _paging_kernel_page_directory;
char msg_buffer[80];
int i = 1;

// Helper to print status — if you have some sort of debug logging, replace this
void log(const char* msg) {
    sprintf(msg_buffer, msg);
    framebuffer_write_string(i, 0, msg_buffer, 0x0F, 0x00);
    i++;
}


// void kernel_setup(void) {
//     // Initialize system components
//     load_gdt(&_gdt_gdtr);
//     pic_remap();
//     initialize_idt();

//     activate_keyboard_interrupt();
//     framebuffer_clear();
//     framebuffer_set_cursor(0, 0);
//     initialize_filesystem_ext2();
//     gdt_install_tss();
//     set_tss_register();

//     // log("System initialization complete");

//     // Allocate first 4 MiB virtual memory 
//     paging_allocate_user_page_frame(&_paging_kernel_page_directory, (uint8_t*) 0);

//     // Write shell into memory 
//     struct EXT2DriverRequest request = { 
//         .buf                   = (uint8_t*) 0, 
//         .name                  = "shell", 
//         .parent_inode          = 1, 
//         .buffer_size           = 0x100000, 
//         .name_len              = 5, 
//     }; 
//     read(request);

//     // Set TSS $esp pointer and jump into shell  
//     set_tss_kernel_current_stack(); 
//     process_create_user_process(request); 
//     paging_use_page_directory(_process_list[0].context.page_directory_virtual_addr); 
//     kernel_execute_user_program((uint8_t*) 0);      
       
//     while (true);
// }


void kernel_setup(void) {
    load_gdt(&_gdt_gdtr);
    pic_remap();
    initialize_idt();
    activate_keyboard_interrupt();
    framebuffer_clear();
    framebuffer_set_cursor(0, 0);
    initialize_filesystem_ext2();
    gdt_install_tss();
    set_tss_register();

    // Write shell into memory
    struct EXT2DriverRequest request = {
        .buf                   = (uint8_t*) 0,
        .name                  = "shell",
        .parent_inode          = 1,
        .buffer_size           = 0x100000,
        .name_len              = 5,
    };

    // Set TSS.esp0 for interprivilege interrupt
    set_tss_kernel_current_stack();
    process_create_user_process(request); 
    paging_use_page_directory(_process_list[0].context.page_directory_virtual_addr); 
    kernel_execute_user_program((uint8_t*) 0);    

    // Create init process and execute it
    process_create_user_process(request);
    scheduler_init();
    scheduler_switch_to_next_process();  
       
    while (true);
}





// TEST READ WRITE 
// test_ext2_write();
// test_ext2_write1();
// test_ext2_read_directory(); 
// test_ext2_read_file();

// TEST DELETE
//  test_ext2_delete_file();
//  test_ext2_delete_folder();

// TEST PAGING
// test_paging();

// TEST SYSCAL AND KONEKSI WITH KERNEL
// kernel_setup_debug();



// Alternative version with better error handling and debugging:
// void kernel_setup_debug(void) {
//     // Initialize system components
//     load_gdt(&_gdt_gdtr);
//     pic_remap();
//     initialize_idt();
//     activate_keyboard_interrupt();
//     framebuffer_clear();
//     framebuffer_set_cursor(0, 0);
//     initialize_filesystem_ext2();
//     gdt_install_tss();
//     set_tss_register();

//     log("System initialization complete");

//     // Allocate user memory
//     int alloc_result = paging_allocate_user_page_frame(&_paging_kernel_page_directory, (uint8_t*) 0);
//     if (alloc_result == 0) {
//         log("Failed to allocate user memory");
//         while(true);
//     }
//     log("User memory allocated at address 0");

//     // Verify memory is accessible by writing/reading a test value
//     volatile uint32_t *test_ptr = (volatile uint32_t*)0;
//     *test_ptr = 0xDEADBEEF;
//     if (*test_ptr != 0xDEADBEEF) {
//         log("Memory allocation verification failed");
//         while(true);
//     }
//     log("Memory allocation verified");

//     // Load shell program
//     struct EXT2DriverRequest request = { 
//         .buf                   = (uint8_t*) 0,
//         .name                  = "shell", 
//         .parent_inode          = 1, 
//         .buffer_size           = 0x100000, 
//         .name_len              = 5, 
//     }; 
    
//     int8_t res = read(request);
//     if (res == 0) {
//         log("Shell program loaded successfully");
        
//         // Optional: Verify shell was loaded by checking first few bytes
//         // uint32_t *shell_start = (uint32_t*)0;
//         log("Shell first 4 bytes: %x");
        
//     } else {
//         log("Shell loading failed with error code: %d");
//         while(true);
//     }

//     // Set up TSS and switch to user mode
//     set_tss_kernel_current_stack(); 
//     log("Switching to user mode...");
    
//     kernel_execute_user_program((uint8_t*) 0);
    
//     // Should never reach here
//     log("ERROR: Returned from user program");
//     while (true);
// }



// void test_paging() {
//     framebuffer_clear();
//     framebuffer_write_string(0,0, "start test paging", 0xF, 0);
//     void* test_virtual_addr = (void*)0x500000;  // Virtual address to test (e.g., 3 GiB)

//     log("Testing page allocation...");
//     i++;

//     bool alloc_success = paging_allocate_user_page_frame(&_paging_kernel_page_directory, test_virtual_addr);
//     if (alloc_success) {
//         log("Allocation success!");
//     } else {
//         log("Allocation failed!");
//     }
//     i++;

//     // Check if page directory entry is set
//     uint32_t pd_idx = ((uintptr_t)test_virtual_addr >> 22) & 0x3FF;
//     struct PageDirectoryEntry entry = _paging_kernel_page_directory.table[pd_idx];
//     if (entry.flag.present_bit && entry.flag.user_supervisor && entry.flag.use_pagesize_4_mb) {
//         log("Page directory entry valid!");
//     } else {
//         log("Page directory entry invalid or not set!");
//     }
//     i++;

//     log("Testing page deallocation...");
//     i++;

//     bool free_success = paging_free_user_page_frame(&_paging_kernel_page_directory, test_virtual_addr);
//     if (free_success) {
//         log("Deallocation success!");
//     } else {
//         log("Deallocation failed!");
//     }
//     i++;

//     // Check that entry is now cleared
//     entry = _paging_kernel_page_directory.table[pd_idx];
//     if (!entry.flag.present_bit) {
//         log("Page directory entry cleared successfully!");
//     } else {
//         log("Page directory entry not cleared!");
//     }
//     i++;
// }








// void test_ext2_write(void) {
//     framebuffer_write_string(9, 0, "test_ext2_write: Starting tests...", 0x0F, 0x00);
//     int8_t result;
//     char msg_buffer[80];

//     struct EXT2DriverRequest file_request;
//     char file_name[] = "testfile";
//     char file_content[] = "lorem ipsum dolor sit amet";

//     file_request.buf = (void*)file_content;
//     file_request.name = file_name;
//     file_request.name_len = strlen(file_name);
//     file_request.parent_inode = EXT2_ROOT_INO; 
//     file_request.buffer_size = strlen(file_content);
//     file_request.is_directory = false;

//     result = write(&file_request);
//     if (result == 0) {
//         sprintf(msg_buffer, "File '%s' created.", file_name);
//         framebuffer_write_string(10, 0, msg_buffer, 0x0A, 0x00);
//     } else {
//         sprintf(msg_buffer, "Fail file '%s'. Err: %d", file_name, result);
//         framebuffer_write_string(10, 0, msg_buffer, 0xCF, 0x00);
//     }

//     struct EXT2DriverRequest folder_request;
//     char folder_name[] = "testfolder";    
//     folder_request.buf = NULL; 
//     folder_request.name = folder_name;
//     folder_request.name_len = strlen(folder_name);
//     folder_request.parent_inode = EXT2_ROOT_INO; 
//     folder_request.buffer_size = 0; 
//     folder_request.is_directory = true; 

//     result = write(&folder_request);
//     if (result == 0) {
//         sprintf(msg_buffer, "Folder '%s' created.", folder_name);
//         framebuffer_write_string(11, 0, msg_buffer, 0x0A, 0x00);
//     } else {
//         sprintf(msg_buffer, "Fail folder '%s'. Err: %d", folder_name, result);
//         framebuffer_write_string(11, 0, msg_buffer, 0xCF, 0x00);
//     }

//     framebuffer_write_string(12, 0, "test_ext2_write: Tests finished.", 0x0F, 0x00);
// }

// void test_ext2_write1(void) {
//     framebuffer_write_string(13, 0, "test_ext2_write1: Starting...", 0x0F, 0x00);
//     int8_t result;
//     char msg_buffer[80];

//     struct EXT2DriverRequest file_request;
//     char file_name[] = "testfile1";
//     char file_content[] = "lorem ipsum dolor sit";

//     file_request.buf = (void*)file_content;
//     file_request.name = file_name;
//     file_request.name_len = strlen(file_name);
//     file_request.parent_inode = EXT2_ROOT_INO; 
//     file_request.buffer_size = strlen(file_content);
//     file_request.is_directory = false;

//     result = write(&file_request);
//     if (result == 0) {
//         sprintf(msg_buffer, "File '%s' created.", file_name);
//         framebuffer_write_string(14, 0, msg_buffer, 0x0A, 0x00);
//     } else {
//         sprintf(msg_buffer, "Fail file '%s'. Err: %d", file_name, result);
//         framebuffer_write_string(14, 0, msg_buffer, 0xCF, 0x00);
//     }

//     struct EXT2DriverRequest folder_request;
//     char folder_name[] = "testfolder1";
    
//     folder_request.buf = NULL; 
//     folder_request.name = folder_name;
//     folder_request.name_len = strlen(folder_name);
//     folder_request.parent_inode = EXT2_ROOT_INO; 
//     folder_request.buffer_size = 0; 
//     folder_request.is_directory = true; 

//     result = write(&folder_request);
//     if (result == 0) {
//         sprintf(msg_buffer, "Folder '%s' created.", folder_name);
//         framebuffer_write_string(15, 0, msg_buffer, 0x0A, 0x00);
//     } else {
//         sprintf(msg_buffer, "Fail folder '%s'. Err: %d", folder_name, result);
//         framebuffer_write_string(15, 0, msg_buffer, 0xCF, 0x00);
//     }

//     framebuffer_write_string(16, 0, "test_ext2_write1: Finished.", 0x0F, 0x00);
// }

// void test_ext2_read_directory(void) {
    
//     struct EXT2DriverRequest read_req;
//     uint8_t dir_buffer[BLOCK_SIZE]; // Buffer untuk menampung data direktori (512 bytes)
//     char entry_display_buffer[TERMINAL_WIDTH + 1]; // Buffer untuk menampilkan nama entri

//     read_req.buf = dir_buffer;
//     read_req.name_len = 0; // Untuk membaca direktori saat ini (parent_inode)
//     read_req.name = NULL;  // Tidak perlu nama spesifik jika membaca parent_inode
//     read_req.parent_inode = EXT2_ROOT_INO;
//     read_req.buffer_size = BLOCK_SIZE;
//     read_req.is_directory = true; // Tidak terlalu relevan untuk read_directory, tapi di-set

//     int8_t result = read_directory(&read_req);

//     if (result == 0) {
//         framebuffer_write_string(17, 0, "Root directory read success. Entries:", 0x0A, 0x00);
//         uint32_t offset = 0;
//         int line = 18;
//         while (offset < BLOCK_SIZE && line < TERMINAL_HEIGHT -1) {
//             struct EXT2DirectoryEntry *entry = get_directory_entry(dir_buffer, offset);

//             if (entry->inode == 0 && entry->rec_len == 0) break; 
//             if (entry->rec_len == 0) break; 

//             if (entry->inode != 0) {
//                 char *name = get_entry_name(entry);
//                 uint8_t name_length_to_copy = entry->name_len;
//                 if (name_length_to_copy > TERMINAL_WIDTH - 10) { // Sisakan ruang untuk tipe
//                     name_length_to_copy = TERMINAL_WIDTH - 10;
//                 }
                
//                 memcpy(entry_display_buffer, name, name_length_to_copy);
//                 entry_display_buffer[name_length_to_copy] = '\0'; 

//                 framebuffer_write_string(line++, 2, entry_display_buffer, 0x0F, 0x00);
//             }
            
//             if (offset + entry->rec_len > BLOCK_SIZE) break;
//             offset += entry->rec_len;
//         }
//     } else {
//         char err_msg_read_dir[] = "Failed to read root directory. Error: X";
//         if (result < 0) err_msg_read_dir[strlen(err_msg_read_dir)-1] = '0' - result;
//         else err_msg_read_dir[strlen(err_msg_read_dir)-1] = '0' + result;
//         framebuffer_write_string(18, 0, err_msg_read_dir, 0xCF, 0x00);
//     }
//     framebuffer_write_string(TERMINAL_HEIGHT -1, 0, "test_ext2_read_directory: Finished.", 0x0F, 0x00);
// }


// void test_ext2_read_file(void) {
//     framebuffer_write_string(17, 0, "test_ext2_read_file: Reading 'testfile1'...", 0x0F, 0x00);
    
//     struct EXT2DriverRequest read_file_req;
//     char file_to_read_name[] = "testfile1";
//     uint8_t file_buffer[256]; // Buffer untuk konten file
//     char msg_buffer[TERMINAL_WIDTH + 1];

//     read_file_req.name = file_to_read_name;
//     read_file_req.name_len = strlen(file_to_read_name);
//     read_file_req.parent_inode = EXT2_ROOT_INO;
//     read_file_req.buf = file_buffer;
//     read_file_req.buffer_size = sizeof(file_buffer) -1; // Sisakan ruang untuk null terminator
//     read_file_req.is_directory = false;

//     int8_t result = read(read_file_req); // read() menerima by value sesuai ext2.h

//     if (result == 0) {
//         // Cari ukuran file sebenarnya untuk null-terminate dengan benar
//         struct EXT2Inode* file_inode = get_inode_by_name_from_parent(EXT2_ROOT_INO, file_to_read_name, strlen(file_to_read_name));
//         uint32_t bytes_actually_in_file = 0;
//         if (file_inode) {
//             bytes_actually_in_file = file_inode->i_size;
//         }
        
//         uint32_t bytes_to_display = read_file_req.buffer_size;
//         if (bytes_actually_in_file < read_file_req.buffer_size) {
//             bytes_to_display = bytes_actually_in_file;
//         }
//         file_buffer[bytes_to_display] = '\0'; // Null-terminate

//         sprintf(msg_buffer, "Read '%s' OK: %s", file_to_read_name, (char*)file_buffer);
//         framebuffer_write_string(18, 0, msg_buffer, 0x0A, 0x00);

//     } else {
//         sprintf(msg_buffer, "Fail read file '%s'. Err: %d", file_to_read_name, result);
//         framebuffer_write_string(18, 0, msg_buffer, 0xCF, 0x00);
//     }
//      framebuffer_write_string(TERMINAL_HEIGHT -2, 0, "test_ext2_read_file: Finished.", 0x0F, 0x00);
// }

// void test_ext2_delete_file(void) {
//     framebuffer_write_string(9, 0, "test_ext2_delete: Deleting 'testfile'...", 0x0F, 0x00);
//     char msg_buffer[TERMINAL_WIDTH + 1];

//     struct EXT2DriverRequest del_req;
//     char file_to_delete[] = "testfile";

//     del_req.name = file_to_delete;
//     del_req.name_len = strlen(file_to_delete);
//     del_req.parent_inode = EXT2_ROOT_INO;
//     del_req.buf = NULL; // Tidak digunakan untuk delete
//     del_req.buffer_size = 0; // Tidak digunakan untuk delete
//     del_req.is_directory = false; // Menghapus file

//     int8_t result = delete(del_req); // delete() menerima by value sesuai ext2.h

//     if (result == 0) {
//         sprintf(msg_buffer, "File '%s' deleted successfully from root.", file_to_delete);
//         framebuffer_write_string(10, 0, msg_buffer, 0x0A, 0x00);
//     } else {
//         sprintf(msg_buffer, "Failed to delete '%s'. Error: %d", file_to_delete, result);
//         framebuffer_write_string(10, 0, msg_buffer, 0xCF, 0x00);
//     }
//     framebuffer_write_string(TERMINAL_HEIGHT -1, 0, "test_ext2_delete: Finished.", 0x0F, 0x00);
// }

// void test_ext2_delete_folder(void) {
//     framebuffer_write_string(9, 0, "test_ext2_delete: Deleting 'testfolder'...", 0x0F, 0x00);
//     char msg_buffer[TERMINAL_WIDTH + 1];

//     struct EXT2DriverRequest del_req;
//     char folder_to_delete[] = "testfolder";

//     del_req.name = folder_to_delete;
//     del_req.name_len = strlen(folder_to_delete);
//     del_req.parent_inode = EXT2_ROOT_INO;
//     del_req.buf = NULL; // Tidak digunakan untuk delete
//     del_req.buffer_size = 0; // Tidak digunakan untuk delete
//     del_req.is_directory = true; // Menghapus Folder

//     int8_t result = delete(del_req); // delete() menerima by value sesuai ext2.h

//     if (result == 0) {
//         sprintf(msg_buffer, "Folder '%s' deleted successfully from root.", folder_to_delete);
//         framebuffer_write_string(10, 0, msg_buffer, 0x0A, 0x00);
//     } else {
//         sprintf(msg_buffer, "Failed to delete '%s'. Error: %d", folder_to_delete, result);
//         framebuffer_write_string(10, 0, msg_buffer, 0xCF, 0x00);
//     }
//     framebuffer_write_string(TERMINAL_HEIGHT -1, 0, "test_ext2_delete: Finished.", 0x0F, 0x00);
// }

