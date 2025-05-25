#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "header/stdlib/string.h"
#include "header/driver/ext2.h"

static struct EXT2Superblock sb;

struct EXT2BlockGroupDescriptorTable bgdt;

// static char internal_static_string_buffer[BLOCK_SIZE + 1];

const uint8_t boot_sector[BLOCK_SIZE] = {
 'C', 'o', 'u', 'r', 's', 'e', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ',' ',
 'D', 'e', 's', 'i', 'g', 'n', 'e', 'd', ' ', 'b', 'y', ' ', ' ', ' ', ' ',' ',
 'L', 'a', 'b', ' ', 'S', 'i', 's', 't', 'e', 'r', ' ', 'I', 'T', 'B', ' ',' ',
 'M', 'a', 'd', 'e', ' ', 'w', 'i', 't', 'h', ' ', '<', '3', ' ', ' ', ' ',' ',
 '-', '-', '-', '-', '-', '-', '-', '-', '-', '-', '-', '2', '0', '2', '5', '\n',
 [BLOCK_SIZE-2] = 'O',
 [BLOCK_SIZE-1] = 'k',

};

static void write_logical_block(uint32_t logical_lba, const void* buffer) {
 uint32_t physical_lba_start = logical_lba * PHYSICAL_BLOCKS_PER_LOGICAL_BLOCK;
 write_blocks(buffer, physical_lba_start, PHYSICAL_BLOCKS_PER_LOGICAL_BLOCK);

}

static void read_logical_block(uint32_t logical_lba, void* buffer) {
 uint32_t physical_lba_start = logical_lba * PHYSICAL_BLOCKS_PER_LOGICAL_BLOCK;
 read_blocks(buffer, physical_lba_start, PHYSICAL_BLOCKS_PER_LOGICAL_BLOCK);

}

static void set_bitmap_bit(uint8_t *bitmap, uint32_t bit_num) {
 bitmap[bit_num / 8] |= (1 << (bit_num % 8));

}



void create_ext2(void) {
 framebuffer_write_string(0, 0, "create_ext2 (def S_LOG_BS): Start", 0x0F, 0x00);
 write_blocks(boot_sector, BOOT_SECTOR, 1);
 framebuffer_write_string(1, 0, "Signature written (phys LBA 0).", 0x0A, 0x00);


 uint8_t logical_block_buffer[BLOCK_SIZE_BYTES];


 struct EXT2Superblock sb;
 memset(&sb, 0, sizeof(struct EXT2Superblock));


 uint32_t calculated_logical_blocks_total = DISK_SPACE / BLOCK_SIZE_BYTES;
 uint32_t calculated_logical_blocks_per_group = calculated_logical_blocks_total / GROUPS_COUNT;
 uint32_t inodes_table_logical_block_count = (INODES_TABLE_BLOCK_COUNT * BLOCK_SIZE) / BLOCK_SIZE_BYTES;
 if (((INODES_TABLE_BLOCK_COUNT * BLOCK_SIZE) % BLOCK_SIZE_BYTES) != 0) {
   inodes_table_logical_block_count++;
 }


 sb.s_inodes_count = INODES_PER_GROUP * GROUPS_COUNT;
 sb.s_blocks_count = calculated_logical_blocks_total;
 sb.s_r_blocks_count = 0;
 sb.s_first_data_block = SUPERBLOCK_LBA;
 sb.s_blocks_per_group = calculated_logical_blocks_per_group;
 sb.s_frags_per_group = calculated_logical_blocks_per_group;
 sb.s_inodes_per_group = INODES_PER_GROUP;
 sb.s_magic = EXT2_SUPER_MAGIC;
 sb.s_first_ino = EXT2_ROOT_INO;
 sb.s_prealloc_blocks = 0;
 sb.s_prealloc_dir_blocks = 0;


 struct EXT2BlockGroupDescriptorTable bgdt;
 memset(&bgdt, 0, sizeof(struct EXT2BlockGroupDescriptorTable));


 uint32_t bgdt_total_logical_blocks = (sizeof(struct EXT2BlockGroupDescriptorTable) + BLOCK_SIZE_BYTES - 1) / BLOCK_SIZE_BYTES;
 uint32_t logical_lba_after_bgdt = BGDT_LBA + bgdt_total_logical_blocks;
 uint32_t cumulative_logical_lba_for_group_structs = logical_lba_after_bgdt;


 uint32_t total_sb_free_blocks = 0;
 uint32_t total_sb_free_inodes = 0;


 for (uint32_t i = 0; i < GROUPS_COUNT; ++i) {
   bgdt.table[i].bg_block_bitmap = cumulative_logical_lba_for_group_structs;
   cumulative_logical_lba_for_group_structs += 1;
   bgdt.table[i].bg_inode_bitmap = cumulative_logical_lba_for_group_structs;
   cumulative_logical_lba_for_group_structs += 1;
   bgdt.table[i].bg_inode_table = cumulative_logical_lba_for_group_structs;
   cumulative_logical_lba_for_group_structs += inodes_table_logical_block_count;


   uint32_t logical_blocks_used_for_group_metadata = 1 + 1 + inodes_table_logical_block_count;
   uint32_t inodes_used_in_this_group = 0;


   if (i == inode_to_bgd(EXT2_ROOT_INO)) {
    logical_blocks_used_for_group_metadata += 1;
    inodes_used_in_this_group += 1;
    bgdt.table[i].bg_used_dirs_count = 1;
   } else {
    bgdt.table[i].bg_used_dirs_count = 0;
   }
  
   bgdt.table[i].bg_free_blocks_count = calculated_logical_blocks_per_group - logical_blocks_used_for_group_metadata;
   bgdt.table[i].bg_free_inodes_count = INODES_PER_GROUP - inodes_used_in_this_group;
  
   total_sb_free_blocks += bgdt.table[i].bg_free_blocks_count;
   total_sb_free_inodes += bgdt.table[i].bg_free_inodes_count;
 }

 sb.s_free_blocks_count = total_sb_free_blocks - SUPERBLOCK_LBA - bgdt_total_logical_blocks;
 sb.s_free_inodes_count = total_sb_free_inodes;


 memset(logical_block_buffer, 0, BLOCK_SIZE_BYTES);
 memcpy(logical_block_buffer, &sb, sizeof(struct EXT2Superblock));

 logical_block_buffer[BLOCK_SIZE_BYTES - 2] = 'O';
 logical_block_buffer[BLOCK_SIZE_BYTES - 1] = 'K';

 write_logical_block(SUPERBLOCK_LBA, logical_block_buffer);
 framebuffer_write_string(2, 0, "Superblock written with OK marker.", 0x0A, 0x00);


 for(uint32_t i = 0; i < bgdt_total_logical_blocks; ++i) {
   memset(logical_block_buffer, 0, BLOCK_SIZE_BYTES);
   uint32_t copy_size = sizeof(struct EXT2BlockGroupDescriptorTable) - (i * BLOCK_SIZE_BYTES);
   if (copy_size > BLOCK_SIZE_BYTES) {
    copy_size = BLOCK_SIZE_BYTES;
   }
   memcpy(logical_block_buffer, (uint8_t*)&bgdt + (i * BLOCK_SIZE_BYTES), copy_size);
   write_logical_block(BGDT_LBA + i, logical_block_buffer);
 }
 framebuffer_write_string(3, 0, "BGDT written.", 0x0A, 0x00);


 uint8_t local_bitmap_logical_block_buffer[BLOCK_SIZE_BYTES];


 for (uint32_t i = 0; i < GROUPS_COUNT; ++i) {
   memset(local_bitmap_logical_block_buffer, 0, BLOCK_SIZE_BYTES);
  
   set_bitmap_bit(local_bitmap_logical_block_buffer, (bgdt.table[i].bg_block_bitmap % calculated_logical_blocks_per_group));
   set_bitmap_bit(local_bitmap_logical_block_buffer, (bgdt.table[i].bg_inode_bitmap % calculated_logical_blocks_per_group));
   for (uint32_t j = 0; j < inodes_table_logical_block_count; ++j) {
    set_bitmap_bit(local_bitmap_logical_block_buffer, ((bgdt.table[i].bg_inode_table + j) % calculated_logical_blocks_per_group));
   }
   if (i == inode_to_bgd(EXT2_ROOT_INO)) {
    uint32_t root_dir_data_logical_lba = bgdt.table[i].bg_inode_table + inodes_table_logical_block_count;
    set_bitmap_bit(local_bitmap_logical_block_buffer, (root_dir_data_logical_lba % calculated_logical_blocks_per_group));
   }
   write_logical_block(bgdt.table[i].bg_block_bitmap, local_bitmap_logical_block_buffer);


   memset(local_bitmap_logical_block_buffer, 0, BLOCK_SIZE_BYTES);
   if (i == inode_to_bgd(EXT2_ROOT_INO)) {
    set_bitmap_bit(local_bitmap_logical_block_buffer, inode_to_local(EXT2_ROOT_INO));
   }
   write_logical_block(bgdt.table[i].bg_inode_bitmap, local_bitmap_logical_block_buffer);
 }
 framebuffer_write_string(4, 0, "Bitmaps written.", 0x0A, 0x00);


 struct EXT2Inode root_inode_obj;
 memset(&root_inode_obj, 0, sizeof(struct EXT2Inode));
 root_inode_obj.i_mode = EXT2_S_IFDIR | ROOT_DIR_PERMISSIONS_OCTAL;
 root_inode_obj.i_size = BLOCK_SIZE_BYTES;
 root_inode_obj.i_blocks = BLOCK_SIZE_BYTES / 512;

 uint32_t root_bgd_idx = inode_to_bgd(EXT2_ROOT_INO);
 uint32_t root_inode_table_start_logical_lba = bgdt.table[root_bgd_idx].bg_inode_table;
 uint32_t root_dir_data_logical_lba = root_inode_table_start_logical_lba + inodes_table_logical_block_count;
 root_inode_obj.i_block[0] = root_dir_data_logical_lba;


 uint32_t root_inode_local_idx = inode_to_local(EXT2_ROOT_INO);
 uint32_t root_inode_logical_block_offset_in_table = (root_inode_local_idx * INODE_SIZE) / BLOCK_SIZE_BYTES;
 uint32_t root_inode_offset_in_logical_block = (root_inode_local_idx * INODE_SIZE) % BLOCK_SIZE_BYTES;

 memset(logical_block_buffer, 0, BLOCK_SIZE_BYTES);
 read_logical_block(root_inode_table_start_logical_lba + root_inode_logical_block_offset_in_table, logical_block_buffer);
 memcpy(logical_block_buffer + root_inode_offset_in_logical_block, &root_inode_obj, INODE_SIZE);
 write_logical_block(root_inode_table_start_logical_lba + root_inode_logical_block_offset_in_table, logical_block_buffer);
 framebuffer_write_string(5, 0, "Root inode written.", 0x0A, 0x00);


 memset(logical_block_buffer, 0, BLOCK_SIZE_BYTES);
 uint32_t current_dir_entry_offset = 0;


 struct EXT2DirectoryEntry *dot_entry = (struct EXT2DirectoryEntry*)(logical_block_buffer + current_dir_entry_offset);
 dot_entry->inode = EXT2_ROOT_INO;
 dot_entry->name_len = 1;
 dot_entry->file_type = EXT2_FT_DIR;
 memcpy((uint8_t*)dot_entry + offsetof(struct EXT2DirectoryEntry, file_type) + sizeof(uint8_t), ".", 1);
 dot_entry->rec_len = get_entry_record_len(dot_entry->name_len);
 current_dir_entry_offset += dot_entry->rec_len;


 struct EXT2DirectoryEntry *dot_dot_entry = (struct EXT2DirectoryEntry*)(logical_block_buffer + current_dir_entry_offset);
 dot_dot_entry->inode = EXT2_ROOT_INO;
 dot_dot_entry->name_len = 2;
 dot_dot_entry->file_type = EXT2_FT_DIR;
 memcpy((uint8_t*)dot_dot_entry + offsetof(struct EXT2DirectoryEntry, file_type) + sizeof(uint8_t), "..", 2);
 dot_dot_entry->rec_len = BLOCK_SIZE_BYTES - current_dir_entry_offset;

 write_logical_block(root_dir_data_logical_lba, logical_block_buffer);
 framebuffer_write_string(6, 0, "Root dir data written.", 0x0A, 0x00);

 framebuffer_write_string(7, 0, "create_ext2: Filesystem initialized.", 0x0F, 0x00);

}
// Helpers

// These functions would typically be in ext2.c and declared in ext2.h

char *get_entry_name(void *entry) {
    // The name starts immediately after the file_type field in EXT2DirectoryEntry
    return (char *)((uint8_t *)entry + offsetof(struct EXT2DirectoryEntry, file_type) + sizeof(uint8_t));
}

struct EXT2DirectoryEntry *get_directory_entry(void *ptr, uint32_t offset) {
    return (struct EXT2DirectoryEntry *)((uint8_t *)ptr + offset);
}

struct EXT2DirectoryEntry *get_next_directory_entry(struct EXT2DirectoryEntry *entry) {
    if (entry == NULL || entry->rec_len == 0) {
        return NULL;
    }
    return (struct EXT2DirectoryEntry *)((uint8_t *)entry + entry->rec_len);
}

uint16_t get_entry_record_len(uint8_t name_len) {
    // Minimum size of the fixed part of the structure up to and including file_type
    uint16_t base_len = offsetof(struct EXT2DirectoryEntry, file_type) + sizeof(uint8_t);
    // Add length of the name
    base_len += name_len;
    // Align to 4-byte boundary
    return (base_len + 3) & ~3;
}

uint32_t get_dir_first_child_offset(void *ptr) {
    uint8_t *block_data = (uint8_t *)ptr;
    uint32_t offset = 0;
    struct EXT2DirectoryEntry *entry;
    int entries_passed = 0;

    // Skip "." and ".."
    while (offset < BLOCK_SIZE_BYTES && entries_passed < 2) {
        entry = get_directory_entry(block_data, offset);
        if (entry->inode == 0 && entry->rec_len == 0) return BLOCK_SIZE_BYTES; // End of block
        if (entry->rec_len == 0) return BLOCK_SIZE_BYTES; // Should not happen for valid entries

        if (entry->inode != 0) { // Consider only valid entries
            if (entry->name_len == 1 && get_entry_name(entry)[0] == '.') {
                entries_passed++;
            } else if (entry->name_len == 2 && get_entry_name(entry)[0] == '.' && get_entry_name(entry)[1] == '.') {
                entries_passed++;
            } else if (entries_passed >= 2) { // Found the first child after "." and ".."
                return offset;
            }
        }
        offset += entry->rec_len;
    }
    // If only "." and ".." exist, or block ends before a third entry
    return offset; // This will be BLOCK_SIZE_BYTES or the offset after ".."
}

uint32_t inode_to_bgd(uint32_t inode) {
    return (inode - 1) / INODES_PER_GROUP;
}


uint32_t inode_to_local(uint32_t inode) {
    return (inode - 1) % INODES_PER_GROUP;
}


bool is_empty_storage(void) {
    uint8_t *boot_sector = get_block(BOOT_SECTOR);
    if (!boot_sector) return true; 
    return memcmp(boot_sector, boot_sector, BLOCK_SIZE) != 0;
}

struct EXT2Inode* get_inode(uint32_t inode_param) {
    if (inode_param == 0) return NULL;

    uint32_t bgd_index = inode_to_bgd(inode_param);
    uint32_t local_index = inode_to_local(inode_param);

    if (bgd_index >= GROUPS_COUNT) return NULL; 

    struct EXT2BlockGroupDescriptor* bgd = &bgdt.table[bgd_index];
    if (bgd->bg_inode_table == 0 && GROUPS_COUNT > 0) { // Tambahan check GROUPS_COUNT > 0 jika bgdt belum valid
        // Jika bgdt belum valid (misalnya dari init_ext2_memory_defaults), bg_inode_table bisa 0.
        // Ini akan ditangani jika get_block gagal.
    }


    uint32_t inode_table_block_offset = (local_index * sizeof(struct EXT2Inode)) / BLOCK_SIZE;
    uint32_t offset_in_inode_table_block = (local_index * sizeof(struct EXT2Inode)) % BLOCK_SIZE;
    
    // Jika bgd->bg_inode_table masih 0 (karena bgdt dari init default), get_block akan gagal jika block 0 tidak boleh diakses
    // Ini mengasumsikan bgdt global sudah diisi (dari disk atau dari init default).
    if (bgd->bg_inode_table == 0 && GROUPS_COUNT > 0) return NULL; // Jika pointer tabel inode invalid

    uint8_t* inode_table_block_ptr = get_block(bgd->bg_inode_table + inode_table_block_offset);
    if (!inode_table_block_ptr) return NULL; 
    
    return (struct EXT2Inode*)(inode_table_block_ptr + offset_in_inode_table_block);
}


bool is_directory_empty(uint32_t inode_param) {
    struct EXT2Inode *node = get_inode(inode_param);
    if (!node) return true;
    if (node->i_block[0] == 0) return true; 
    uint8_t *block_content = get_block(node->i_block[0]); 
    if (!block_content) return true; 

    uint32_t offset = 0;
    while (offset < BLOCK_SIZE) { 
        struct EXT2DirectoryEntry *entry = get_directory_entry(block_content, offset); 
        if (!entry || entry->rec_len == 0) break; 

        if (entry->inode != 0) {
            char *name = get_entry_name(entry);
            if (!(entry->name_len == 1 && name[0] == '.') &&
                !(entry->name_len == 2 && name[0] == '.' && name[1] == '.')) { 
                return false; 
            }
        }
        if (offset + entry->rec_len > BLOCK_SIZE ) break; 
        offset += entry->rec_len;
    }
    return true;
}


uint32_t allocate_node(void) {
    if (sb.s_magic != EXT2_SUPER_MAGIC) return 0; // Cek FS valid dulu
    for (uint32_t group = 0; group < GROUPS_COUNT; group++) {
        struct EXT2BlockGroupDescriptor *bgd = &bgdt.table[group];
        if (bgd->bg_free_inodes_count == 0) continue;
        
        uint8_t *bitmap_data = get_block(bgd->bg_inode_bitmap); 
        if(!bitmap_data) continue; 

        for (uint32_t i = 0; i < INODES_PER_GROUP; i++) {
            uint32_t byte_idx = i / 8;
            uint8_t bit_mask = 1 << (i % 8);
            if (byte_idx >= BLOCK_SIZE) break; 

            if (!(bitmap_data[byte_idx] & bit_mask)) { 
                bitmap_data[byte_idx] |= bit_mask; 
                write_block(bgd->bg_inode_bitmap, bitmap_data); 

                bgd->bg_free_inodes_count--;
                sb.s_free_inodes_count--;
                write_superblock_to_disk();
                write_bgdt_to_disk();
                return (group * INODES_PER_GROUP) + i + 1; 
            }
        }
    }
    return 0; 
}

void deallocate_node(uint32_t inode_param) {
    if (sb.s_magic != EXT2_SUPER_MAGIC) return; // Cek FS valid dulu
    if (inode_param == 0 || inode_param == 2) return; 
    
    uint32_t group = inode_to_bgd(inode_param);
    uint32_t local_index = inode_to_local(inode_param);

    if (group >= GROUPS_COUNT) return;

    struct EXT2BlockGroupDescriptor *bgd = &bgdt.table[group];
    uint8_t *bitmap_data = get_block(bgd->bg_inode_bitmap);
    if(!bitmap_data) return;

    uint32_t byte_idx = local_index / 8;
    uint8_t bit_mask = 1 << (local_index % 8);

    if (!(bitmap_data[byte_idx] & bit_mask)) return; 

    bitmap_data[byte_idx] &= ~bit_mask; 
    write_block(bgd->bg_inode_bitmap, bitmap_data);

    bgd->bg_free_inodes_count++;
    sb.s_free_inodes_count++;
    
    struct EXT2Inode *node_to_clear = get_inode(inode_param);
    if (node_to_clear) {
        if ((node_to_clear->i_mode & EXT2_S_IFDIR) && bgd->bg_used_dirs_count > 0) {
             bgd->bg_used_dirs_count--;
        }
        for (int i = 0; i < 12; i++) {
            if (node_to_clear->i_block[i] != 0) {
                uint32_t temp_block_val = node_to_clear->i_block[i];
                deallocate_block(&temp_block_val, 1); 
                node_to_clear->i_block[i] = 0;
            }
        }
        memset(node_to_clear, 0, sizeof(struct EXT2Inode)); 
        sync_node(node_to_clear, inode_param); 
    }
    write_superblock_to_disk(); 
    write_bgdt_to_disk();
}

void deallocate_blocks(void *loc, uint32_t blocks_count) { 
    if (sb.s_magic != EXT2_SUPER_MAGIC) return; // Cek FS valid dulu
    uint32_t *block_ptrs = (uint32_t *)loc; 
    uint32_t num_direct_blocks_to_check = blocks_count < 12 ? blocks_count : 12;
    for (uint32_t i = 0; i < num_direct_blocks_to_check; i++) {
        if (block_ptrs[i] != 0) { 
            deallocate_block(&block_ptrs[i], 1); 
        }
    }
}

uint32_t deallocate_block(uint32_t *locations, uint32_t blocks_param) {
    if (sb.s_magic != EXT2_SUPER_MAGIC) return 0; // Cek FS valid dulu
    bool changed = false;
    for (uint32_t i = 0; i < blocks_param; i++) {
        uint32_t block_to_dealloc = locations[i];
        if (block_to_dealloc == 0) continue;
        
        if (block_to_dealloc < sb.s_first_data_block) continue; 
                                                        
        uint32_t block_relative_to_first_data = block_to_dealloc - sb.s_first_data_block;
        uint32_t group = block_relative_to_first_data / sb.s_blocks_per_group;
        uint32_t local_block_idx_in_group_bitmap = block_relative_to_first_data % sb.s_blocks_per_group;


        if (group >= GROUPS_COUNT) continue;
        
        struct EXT2BlockGroupDescriptor *bgd_ptr = &bgdt.table[group];
        uint8_t *block_bitmap_data = get_block(bgd_ptr->bg_block_bitmap);
        if(!block_bitmap_data) continue;

        uint32_t byte_in_bitmap = local_block_idx_in_group_bitmap / 8;
        uint8_t bit_in_byte = local_block_idx_in_group_bitmap % 8;
        
        if (byte_in_bitmap < BLOCK_SIZE) { 
            if (block_bitmap_data[byte_in_bitmap] & (1 << bit_in_byte)) { 
                block_bitmap_data[byte_in_bitmap] &= ~(1 << bit_in_byte);
                write_block(bgd_ptr->bg_block_bitmap, block_bitmap_data);
                bgd_ptr->bg_free_blocks_count++;
                sb.s_free_blocks_count++;
                changed = true;
            }
        }
        locations[i] = 0; 
    }
    if(changed) {
        write_superblock_to_disk();
        write_bgdt_to_disk();
    }
    return 0;
}

void allocate_node_blocks(void *ptr, struct EXT2Inode *node, uint32_t prefered_bgd_idx) {
    if (sb.s_magic != EXT2_SUPER_MAGIC) return; // Cek FS valid dulu
    uint32_t file_size = node->i_size;
    if (file_size == 0) {
        node->i_blocks = 0;
        return;
    }
    uint32_t blocks_needed = (file_size + BLOCK_SIZE - 1) / BLOCK_SIZE;
    if (blocks_needed > 12) blocks_needed = 12; 

    node->i_blocks = blocks_needed; 
    
    uint32_t allocated_count = 0;
    uint8_t *data_ptr = (uint8_t *)ptr;

    for (uint32_t i = 0; i < 12 && allocated_count < blocks_needed; i++) {
        node->i_block[i] = allocate_block(prefered_bgd_idx);
        if (node->i_block[i] == 0) { 
             for(uint32_t k=0; k < i; k++) { 
                 uint32_t temp_b_val = node->i_block[k]; 
                 if(temp_b_val != 0) deallocate_block(&temp_b_val, 1);
                 node->i_block[k] = 0; 
             }
             node->i_size = allocated_count * BLOCK_SIZE; 
             node->i_blocks = allocated_count; 
             return; 
        }
        
        uint32_t bytes_to_write_this_block = BLOCK_SIZE;
        if (allocated_count == blocks_needed - 1 && (file_size % BLOCK_SIZE != 0)) {
            bytes_to_write_this_block = file_size % BLOCK_SIZE;
        }
        
        uint8_t *block_buffer_for_write = get_block(node->i_block[i]); 
        if(!block_buffer_for_write) { 
            uint32_t temp_b_val_curr = node->i_block[i]; 
            deallocate_block(&temp_b_val_curr,1); 
            node->i_block[i]=0; 
             for(uint32_t k=0; k < i; k++) { 
                 uint32_t temp_b_val_prev = node->i_block[k]; 
                 if(temp_b_val_prev != 0) deallocate_block(&temp_b_val_prev, 1);
                 node->i_block[k] = 0; 
             }
            node->i_size = allocated_count * BLOCK_SIZE;
            node->i_blocks = allocated_count;
            return;
        }

        if (data_ptr != NULL) { 
             memcpy(block_buffer_for_write, data_ptr + (allocated_count * BLOCK_SIZE), bytes_to_write_this_block);
        } else { 
             memset(block_buffer_for_write, 0, bytes_to_write_this_block);
        }

        if (bytes_to_write_this_block < BLOCK_SIZE) { 
            memset(block_buffer_for_write + bytes_to_write_this_block, 0, BLOCK_SIZE - bytes_to_write_this_block);
        }
        write_block(node->i_block[i], block_buffer_for_write); 
        allocated_count++;
    }
     if (allocated_count < blocks_needed ) { 
        node->i_size = allocated_count * BLOCK_SIZE; 
        node->i_blocks = allocated_count;
    }
}


void sync_node(struct EXT2Inode *node_buffer, uint32_t inode_num_param) {
    if (sb.s_magic != EXT2_SUPER_MAGIC) return; // Cek FS valid dulu
    if (inode_num_param == 0) return;
    uint32_t group = inode_to_bgd(inode_num_param);
    uint32_t local_index_in_table = inode_to_local(inode_num_param);

    if (group >= GROUPS_COUNT) return;

    struct EXT2BlockGroupDescriptor *bgd = &bgdt.table[group];
    if (bgd->bg_inode_table == 0) return; 

    uint32_t inode_byte_offset_in_group_table = local_index_in_table * sizeof(struct EXT2Inode);
    uint32_t block_offset_within_inode_table_blocks = inode_byte_offset_in_group_table / BLOCK_SIZE;
    uint32_t inode_offset_within_that_block = inode_byte_offset_in_group_table % BLOCK_SIZE;
    
    uint32_t actual_disk_block_for_inode = bgd->bg_inode_table + block_offset_within_inode_table_blocks;
    
    uint8_t *inode_table_disk_block_buffer = get_block(actual_disk_block_for_inode);
    if (!inode_table_disk_block_buffer) return; 

    memcpy(inode_table_disk_block_buffer + inode_offset_within_that_block, node_buffer, sizeof(struct EXT2Inode));
    
    write_block(actual_disk_block_for_inode, inode_table_disk_block_buffer);
}

void write_superblock_to_disk(void) { // Nama baru
    write_block(SUPERBLOCK_BLOCK_LOCATION, (const uint8_t*)&sb);
}

void write_bgdt_to_disk(void) { // Nama baru
    write_block(BGDT_BLOCK_LOCATION, (const uint8_t*)&bgdt);
}

uint32_t allocate_block(uint32_t prefered_bgd_idx) {
    if (sb.s_magic != EXT2_SUPER_MAGIC) return 0; // Cek FS valid dulu
    uint32_t groups_to_search[GROUPS_COUNT ? GROUPS_COUNT : 1];
    uint32_t num_groups_to_search = 0;

    if (GROUPS_COUNT > 0) {
        prefered_bgd_idx %= GROUPS_COUNT; 
        groups_to_search[num_groups_to_search++] = prefered_bgd_idx;
        for (uint32_t i = 0; i < GROUPS_COUNT; i++) {
            if (i != prefered_bgd_idx) {
                 if (num_groups_to_search < GROUPS_COUNT) { 
                    groups_to_search[num_groups_to_search++] = i;
                 } else break;
            }
        }
    } else { 
        return 0;
    }

    for (uint32_t i = 0; i < num_groups_to_search; i++) {
        uint32_t current_group_idx = groups_to_search[i];
        struct EXT2BlockGroupDescriptor *bgd = &bgdt.table[current_group_idx];

        if (bgd->bg_free_blocks_count > 0) {
            uint8_t *block_bitmap_data = get_block(bgd->bg_block_bitmap);
            if(!block_bitmap_data) continue;

            for (uint32_t bit_idx_in_group_bitmap = 0; bit_idx_in_group_bitmap < sb.s_blocks_per_group; bit_idx_in_group_bitmap++) {
                uint32_t byte_in_bitmap_arr = bit_idx_in_group_bitmap / 8;
                uint8_t bit_mask_in_byte = 1 << (bit_idx_in_group_bitmap % 8);
                
                if (byte_in_bitmap_arr >= BLOCK_SIZE) break; 

                if (!(block_bitmap_data[byte_in_bitmap_arr] & bit_mask_in_byte)) {
                    block_bitmap_data[byte_in_bitmap_arr] |= bit_mask_in_byte; 
                    write_block(bgd->bg_block_bitmap, block_bitmap_data);

                    bgd->bg_free_blocks_count--;
                    sb.s_free_blocks_count--;
                    write_superblock_to_disk();
                    write_bgdt_to_disk();
                    
                    return (current_group_idx * sb.s_blocks_per_group) + sb.s_first_data_block + bit_idx_in_group_bitmap;
                }
            }
        }
    }
    return 0; 
}