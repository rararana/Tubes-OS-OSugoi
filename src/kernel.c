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
// char read_buffer[256];
// char write_message[] = " hello back to sister";

void test_ext2_write(void) {
    framebuffer_write_string(10, 0, "test_ext2_write: Starting tests...", 0x0F, 0x00);
    int8_t result;

    // 2. Membuat file "testfile" dengan konten di root directory
    struct EXT2DriverRequest file_request;
    char file_name[] = "testfile";
    char file_content[] = "lorem ipsum dolor sit amet";

    file_request.buf = (void*)file_content;
    file_request.name = file_name;
    file_request.name_len = strlen(file_name);
    file_request.parent_inode = EXT2_ROOT_INO; // Parent adalah root directory
    file_request.buffer_size = strlen(file_content);
    file_request.is_directory = false;

    result = write(&file_request);
    if (result == 0) {
        framebuffer_write_string(12, 0, "File 'testfile' created successfully.", 0x0A, 0x00);
    } else {
        char err_msg_file[] = "Failed to create file 'testfile'. Error: X";
        if (result < 0) err_msg_file[strlen(err_msg_file)-1] = '0' - result;
        else err_msg_file[strlen(err_msg_file)-1] = '0' + result;
        framebuffer_write_string(12, 0, err_msg_file, 0xCF, 0x00);
    }

    // 1. Membuat folder "testfolder" di root directory
    struct EXT2DriverRequest folder_request;
    char folder_name[] = "testfolder";
    
    folder_request.buf = NULL; // Tidak ada buffer data untuk membuat direktori
    folder_request.name = folder_name;
    folder_request.name_len = strlen(folder_name);
    folder_request.parent_inode = EXT2_ROOT_INO; // Parent adalah root directory
    folder_request.buffer_size = 0; // buffer_size = 0 menandakan membuat direktori
    folder_request.is_directory = true; // Meskipun ext2.h Anda menyebutkan is_directory tidak dipakai write,
                                        // buffer_size = 0 adalah penentu utama

    result = write(&folder_request);
    if (result == 0) {
        framebuffer_write_string(11, 0, "Folder 'testfolder' created successfully.", 0x0A, 0x00);
    } else {
        char err_msg_folder[] = "Failed to create folder 'testfolder'. Error: X";
        // Konversi error code sederhana ke char untuk display
        if (result < 0) err_msg_folder[strlen(err_msg_folder)-1] = '0' - result; // Handle negatif
        else err_msg_folder[strlen(err_msg_folder)-1] = '0' + result;
        framebuffer_write_string(11, 0, err_msg_folder, 0xCF, 0x00);
    }


    framebuffer_write_string(13, 0, "test_ext2_write: Tests finished.", 0x0F, 0x00);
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
    // test_ext2_filesystem();

    initialize_filesystem_ext2();
    test_ext2_write();
    
    // Infinite loop to keep the kernel running
    while (true);
}