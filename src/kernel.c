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

// Buffer for read operations
char read_buffer[256];
char write_message[] = " hello back to sister";

void test_ext2_filesystem(void) {
    int row = 1, col = 0;
    
    // Initialize the filesystem
    initialize_filesystem_ext2();
    
    // Test read_directory function
    struct EXT2DriverRequest dir_request;
    dir_request.buf = read_buffer;
    dir_request.name = NULL;
    dir_request.name_len = 0;
    dir_request.parent_inode = 2;  // Root inode is typically 2 in EXT2
    dir_request.buffer_size = sizeof(read_buffer);
    dir_request.is_directory = true;
    
    // Write "DIR:" at start
    framebuffer_write(row, col++, 'D', 0xF, 0);
    framebuffer_write(row, col++, 'I', 0xF, 0);
    framebuffer_write(row, col++, 'R', 0xF, 0);
    framebuffer_write(row, col++, ':', 0xF, 0);
    framebuffer_write(row, col++, ' ', 0xF, 0);
    
    int8_t dir_result = read_directory(&dir_request);
    
    // Display result code
    framebuffer_write(row, col++, '0' + dir_result, 0xF, 0);
    framebuffer_write(row, col++, ' ', 0xF, 0);
    
    if (dir_result == 0) {
        // Display raw directory data
        for (uint32_t i = 0; i < 60 && i < dir_request.buffer_size; i++) {
            char c = read_buffer[i];
            if (c >= 32 && c <= 126) {
                framebuffer_write(row, col++, c, 0xF, 0);
            } else {
                framebuffer_write(row, col++, '.', 0xF, 0);
            }
            if (col >= 80) {
                row++;
                col = 0;
            }
        }
    }
    
    // Move to next line
    row++;
    col = 0;
    
    // Test read function (read the file named "laur")
    framebuffer_write(row, col++, 'R', 0xF, 0);
    framebuffer_write(row, col++, 'E', 0xF, 0);
    framebuffer_write(row, col++, 'A', 0xF, 0);
    framebuffer_write(row, col++, 'D', 0xF, 0);
    framebuffer_write(row, col++, ':', 0xF, 0);
    framebuffer_write(row, col++, ' ', 0xF, 0);
    
    struct EXT2DriverRequest read_request;
    read_request.buf = read_buffer;
    read_request.name = "folder1";
    read_request.name_len = 4;
    read_request.parent_inode = 2;
    read_request.buffer_size = 10;
    read_request.is_directory = false;
    
    int8_t read_result = read(read_request);
    
    // Display result code
    framebuffer_write(row, col++, '0' + read_result, 0xF, 0);
    framebuffer_write(row, col++, ' ', 0xF, 0);
    
    if (read_result == 0) {
        // Display first 10 characters
        for (uint32_t i = 0; i < 10; i++) {
            char c = read_buffer[i];
            if (c >= 32 && c <= 126) {
                framebuffer_write(row, col++, c, 0xF, 0);
            } else {
                framebuffer_write(row, col++, '.', 0xF, 0);
            }
        }
    }
    
    // Move to next line
    row++;
    col = 0;
    
    // Test write function
    framebuffer_write(row, col++, 'W', 0xF, 0);
    framebuffer_write(row, col++, 'R', 0xF, 0);
    framebuffer_write(row, col++, 'I', 0xF, 0);
    framebuffer_write(row, col++, 'T', 0xF, 0);
    framebuffer_write(row, col++, 'E', 0xF, 0);
    framebuffer_write(row, col++, ':', 0xF, 0);
    framebuffer_write(row, col++, ' ', 0xF, 0);
    
    // struct EXT2DriverRequest write_request;
    // write_request.buf = write_message;
    // write_request.name = "hello_file";
    // write_request.name_len = 10;
    // write_request.parent_inode = 2;
    // write_request.buffer_size = 21; // Length of write_message
    // write_request.is_directory = false;
    
    // int8_t write_result = write(&write_request);
    
    // // Display result code
    // framebuffer_write(row, col++, '0' + write_result, 0xF, 0);
    // framebuffer_write(row, col++, ' ', 0xF, 0);
    
    // Move to next line
    row++;
    col = 0;
    
    // Verify write by reading back
    framebuffer_write(row, col++, 'V', 0xF, 0);
    framebuffer_write(row, col++, 'E', 0xF, 0);
    framebuffer_write(row, col++, 'R', 0xF, 0);
    framebuffer_write(row, col++, 'I', 0xF, 0);
    framebuffer_write(row, col++, 'F', 0xF, 0);
    framebuffer_write(row, col++, 'Y', 0xF, 0);
    framebuffer_write(row, col++, ':', 0xF, 0);
    framebuffer_write(row, col++, ' ', 0xF, 0);
    
    struct EXT2DriverRequest verify_request;
    verify_request.buf = read_buffer;
    verify_request.name = "hello_file";
    verify_request.name_len = 10;
    verify_request.parent_inode = 2;
    verify_request.buffer_size = 21;
    verify_request.is_directory = false;
    
    int8_t verify_result = read(verify_request);
    
    // Display result code
    framebuffer_write(row, col++, '0' + verify_result, 0xF, 0);
    framebuffer_write(row, col++, ' ', 0xF, 0);
    
    if (verify_result == 0) {
        // Display the content we read back
        for (uint32_t i = 0; i < 21; i++) {
            char c = read_buffer[i];
            if (c >= 32 && c <= 126) {
                framebuffer_write(row, col++, c, 0xF, 0);
            } else {
                framebuffer_write(row, col++, '.', 0xF, 0);
            }
            if (col >= 80) {
                row++;
                col = 0;
            }
        }
    }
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
    
    // Test EXT2 filesystem functions
    test_ext2_filesystem();
    
    // Infinite loop to keep the kernel running
    while (true);
}