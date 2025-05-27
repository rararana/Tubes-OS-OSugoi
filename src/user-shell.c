#include <stdint.h> 
#include <stdbool.h>
#include "header/driver/ext2.h" 
#include "header/cpu/interrupt.h"
#include "header/interrupt/user-shell.h"

#define BLOCK_COUNT 16 

/* DEFINE STRUCT TO BE USED */
CP cursor_position = {
    .row = 0,
    .col = 0
};

void syscall(uint32_t eax, uint32_t ebx, uint32_t ecx, uint32_t edx) { 
    __asm__ volatile("mov %0, %%ebx" : /* <Empty> */ : "r"(ebx)); 
    __asm__ volatile("mov %0, %%ecx" : /* <Empty> */ : "r"(ecx)); 
    __asm__ volatile("mov %0, %%edx" : /* <Empty> */ : "r"(edx)); 
    __asm__ volatile("mov %0, %%eax" : /* <Empty> */ : "r"(eax)); 
    // Note : gcc usually use %eax as intermediate register, 
    //        so it need to be the last one to mov 
    __asm__ volatile("int $0x30"); 
}

void print_user() {
    putsExtraAttribute p = {
        .count = 17,
        .text_color = 0xA
    };
    syscall(6, (uint32_t) "osugoii@OS-IF2230", (uint32_t) &p, (uint32_t) &cursor_position);
    p.count = 1;
    p.text_color = 0xF;
    syscall(6, (uint32_t) ":", (uint32_t) &p, (uint32_t) &cursor_position);
}

int main(void) { 
    // GET ROOT
    // struct BlockBuffer      bl[2] = {0};
    // struct EXT2DriverRequest request = { 
    //     .buf                   = &bl,
    //     .name                  = "shell", 
    //     .parent_inode          = 1, 
    //     .buffer_size           = BLOCK_SIZE * BLOCK_COUNT, 
    //     .name_len              = 5, 
    // }; 
    // int32_t retcode; 
    // syscall(0, (uint32_t) &request, (uint32_t) &retcode, 0); 
    // if (retcode == 0) syscall(6, (uint32_t) "owo\n", 4, 0xF); 
    char buf; 
    syscall(7, 0, 0, 0); 
    while (true) {
        print_user();
        syscall(4, (uint32_t) &buf, 0, 0); 
        syscall(5, (uint32_t) &buf, 0xF, 0); 
    } 
 
    return 0; 
}