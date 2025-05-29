// arch_types.h (atau nama lain yang sesuai, misal di src/core/types.h)
#ifndef _DEFINITIONS_H
#define _DEFINITIONS_H

#include <stdint.h>
#include <stdbool.h> // Jika diperlukan oleh struct di bawah
#include <stddef.h>  // Jika diperlukan oleh struct di bawah

// Definisi struct CPURegister (pindahkan dari interrupt.h)
struct CPURegister {
    struct {
        uint32_t edi;
        uint32_t esi;
    } __attribute__((packed)) index;
    struct {
        uint32_t ebp;
        uint32_t esp;
    } __attribute__((packed)) stack;
    struct {
        uint32_t ebx;
        uint32_t edx;
        uint32_t ecx;
        uint32_t eax;
    } __attribute__((packed)) general;
    struct {
        uint32_t gs;
        uint32_t fs;
        uint32_t es;
        uint32_t ds;
    } __attribute__((packed)) segment;
} __attribute__((packed));

// Anda juga akan membutuhkan definisi struct PageDirectory di sini
// atau pastikan paging.h hanya berisi definisi struct PageDirectory dan
// tipe dasar lainnya tanpa meng-include process.h atau interrupt.h secara sirkular.
// Untuk sekarang, asumsikan struct PageDirectory akan di-include dari paging.h
// yang sudah "bersih" dari dependensi sirkular.
// Jika belum, pindahkan definisi struct PageDirectory ke sini juga.

#define PIC1                 0x20
#define PIC2                 0xA0
#define PIC1_COMMAND         PIC1
#define PIC1_DATA            (PIC1 + 1)
#define PIC2_COMMAND         PIC2
#define PIC2_DATA            (PIC2 + 1)

// PIC Master
#define IRQ_TIMER        0
#define IRQ_KEYBOARD     1
#define IRQ_CASCADE      2
#define IRQ_COM2         3
#define IRQ_COM1         4
#define IRQ_LPT2         5
#define IRQ_FLOPPY_DISK  6
#define IRQ_LPT1_SPUR    7

// PIC interrupt offset
#define PIC1_OFFSET          0x20
#define PIC2_OFFSET          0x28

// PIC ACK & mask constant
#define PIC_ACK              0x20
#define PIC_DISABLE_ALL_MASK 0xFF

struct Context {
    // TODO: Add important field here
    struct CPURegister cpu;
    uint32_t eip;
    uint32_t cs;
    uint32_t eflags;
    uint32_t esp;
    uint32_t ss;
    struct PageDirectory *page_directory_virtual_addr;
};

#define MAX_PATH_LEN 256

#endif // ARCH_TYPES_H