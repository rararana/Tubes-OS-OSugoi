#include "header/cpu/gdt.h"
#include "header/cpu/interrupt.h"

/**
 * global_descriptor_table, predefined GDT.
 * Initial SegmentDescriptor already set properly according to Intel Manual & OSDev.
 * Table entry : [{Null Descriptor}, {Kernel Code}, {Kernel Data (variable, etc)}, ...].
 */
struct GlobalDescriptorTable global_descriptor_table = {
    .table = {
        // 1. Null Descriptor (Required)
        {
            .segment_low = 0,
            .base_low = 0,
            .base_mid = 0,
            .type_bit = 0,
            .non_system = 0,
            .dpl = 0,
            .present = 0,
            .segment_limit_high = 0,
            .available = 0,
            .long_mode = 0,
            .db = 0,
            .granularity = 0,
            .base_high = 0
        },
        // 2. Kernel Code Segment Descriptor
        {
            .segment_low = 0xFFFF,     // Limit (Low 16 bits)
            .base_low = 0x0000,        // Base (Low 16 bits)
            .base_mid = 0x00,          // Base (Mid 8 bits)
            .type_bit = 0b1010,        // Execute/Read Code Segment
            .non_system = 1,           // 1 = Code/Data Segment
            .dpl = 0,                  // Kernel Privilege Level (Ring 0)
            .present = 1,              // Segment is present
            .segment_limit_high = 0xF, // Limit (High 4 bits)
            .available = 0,            // Not used
            .long_mode = 0,            // Not 64-bit mode (use IA-32)
            .db = 1,                   // 1 = 32-bit protected mode
            .granularity = 1,          // 1 = 4KB granularity
            .base_high = 0x00          // Base (High 8 bits)
        },
        // 3. Kernel Data Segment Descriptor
        {
            .segment_low = 0xFFFF,     // Limit (Low 16 bits)
            .base_low = 0x0000,        // Base (Low 16 bits)
            .base_mid = 0x00,          // Base (Mid 8 bits)
            .type_bit = 0b0010,        // Read/Write Data Segment
            .non_system = 1,           // 1 = Code/Data Segment
            .dpl = 0,                  // Kernel Privilege Level (Ring 0)
            .present = 1,              // Segment is present
            .segment_limit_high = 0xF, // Limit (High 4 bits)
            .available = 0,            // Not used
            .long_mode = 0,            // Not 64-bit mode (use IA-32)
            .db = 1,                   // 1 = 32-bit protected mode
            .granularity = 1,          // 1 = 4KB granularity
            .base_high = 0x00          // Base (High 8 bits)
        },
        // 4. User Code Segment Descriptor (Ring 3)
        {
            .segment_low = 0xFFFF,
            .base_low = 0x0000,
            .base_mid = 0x00,
            .type_bit = 0b1010, // Execute/Read Code Segment
            .non_system = 1,
            .dpl = 3,           // Ring 3 privilege
            .present = 1,
            .segment_limit_high = 0xF,
            .available = 0,
            .long_mode = 0,
            .db = 1,
            .granularity = 1,
            .base_high = 0x00
        },
        // 5. User Data Segment Descriptor (Ring 3)
        {
            .segment_low = 0xFFFF,
            .base_low = 0x0000,
            .base_mid = 0x00,
            .type_bit = 0b0010, // Read/Write Data Segment
            .non_system = 1,
            .dpl = 3,
            .present = 1,
            .segment_limit_high = 0xF,
            .available = 0,
            .long_mode = 0,
            .db = 1,
            .granularity = 1,
            .base_high = 0x00
        },
        // 6. TSS Descriptor (system segment)
        {
            .segment_low = sizeof(struct TSSEntry) & 0xFFFF,
            .base_low = 0,        // akan di-set nanti di gdt_install_tss()
            .base_mid = 0,
            .type_bit = 0x9,      // 32-bit TSS (available)
            .non_system = 0,      // system segment
            .dpl = 0,
            .present = 1,
            .segment_limit_high = (sizeof(struct TSSEntry) >> 16) & 0xF,
            .available = 0,
            .long_mode = 0,
            .db = 0,
            .granularity = 0,
            .base_high = 0
        },
        // Remaining entries zeroed
        {0}
    }
};

/**
 * _gdt_gdtr, predefined system GDTR. 
 * GDT pointed by this variable is already set to point global_descriptor_table above.
 * From: https://wiki.osdev.org/Global_Descriptor_Table, GDTR.size is GDT size minus 1.
 */
struct GDTR _gdt_gdtr = {
    // TODO : Implement, this GDTR will point to global_descriptor_table. 
    .size = sizeof(global_descriptor_table) - 1,  // GDT size (bytes) - 1
    .address = &global_descriptor_table          // Address of the GDT
};

void gdt_install_tss(void) {
    uint32_t base = (uint32_t) &_interrupt_tss_entry;
    global_descriptor_table.table[5].base_high = (base >> 24) & 0xFF;
    global_descriptor_table.table[5].base_mid  = (base >> 16) & 0xFF;
    global_descriptor_table.table[5].base_low  = base & 0xFFFF;
}