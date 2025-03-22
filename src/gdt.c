#include "header/cpu/gdt.h"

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
        }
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
