#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
// #include <string.h> 
#include "ext2.h"  
#include "../stdlib/string.h"             
#include "../framebuffer/framebuffer.h"

static struct EXT2Superblock sb;
struct EXT2BlockGroupDescriptorTable bgdt;
static char internal_static_string_buffer[BLOCK_SIZE + 1];
static struct EXT2Inode static_inode_buffer; 
static uint8_t inode_read_block_buffer[BLOCK_SIZE]; 
static bool metadata_loaded = false;

const uint8_t boot_sector[BLOCK_SIZE] = {
    'C', 'o', 'u', 'r', 's', 'e', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ',  ' ',
    'D', 'e', 's', 'i', 'g', 'n', 'e', 'd', ' ', 'b', 'y', ' ', ' ', ' ', ' ',  ' ',
    'L', 'a', 'b', ' ', 'S', 'i', 's', 't', 'e', 'r', ' ', 'I', 'T', 'B', ' ',  ' ',
    'M', 'a', 'd', 'e', ' ', 'w', 'i', 't', 'h', ' ', '<', '3', ' ', ' ', ' ',  ' ',
    '-', '-', '-', '-', '-', '-', '-', '-', '-', '-', '-', '2', '0', '2', '5', '\n',
    [BLOCK_SIZE-2] = 'O',
    [BLOCK_SIZE-1] = 'k',
};

// static void write_blocks(uint32_t lba, const void* buffer) {
//     write_blocks(buffer, lba, 1);
// }

static void read_fs_block(uint32_t lba, void* buffer) {
    read_blocks(buffer, lba, 1);
}

static void set_bitmap_bit(uint8_t *bitmap, uint32_t bit_num_0_based) {
    bitmap[bit_num_0_based / 8] |= (1 << (bit_num_0_based % 8));
}

static void clear_bitmap_bit(uint8_t *bitmap, uint32_t bit_num_0_based) {
    bitmap[bit_num_0_based / 8] &= ~(1 << (bit_num_0_based % 8));
}

char *get_entry_name(void *entry) {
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
    uint16_t base_len = offsetof(struct EXT2DirectoryEntry, file_type) + sizeof(uint8_t);
    base_len += name_len;
    return (base_len + 3) & ~3;
}

uint32_t get_dir_first_child_offset(void *ptr) {
    uint8_t *block_data = (uint8_t *)ptr;
    uint32_t offset = 0;
    struct EXT2DirectoryEntry *entry;
    int entries_to_skip = 2; 

    while (offset < BLOCK_SIZE) {
        entry = get_directory_entry(block_data, offset);
        if (entry->inode == 0 && entry->rec_len == 0) return BLOCK_SIZE; 
        if (entry->rec_len == 0) return BLOCK_SIZE; 

        if (entry->inode != 0) {
            if (entries_to_skip > 0) {
                 char* current_name = get_entry_name(entry);
                if (entry->name_len == 1 && current_name[0] == '.') {
                    entries_to_skip--;
                } else if (entry->name_len == 2 && current_name[0] == '.' && current_name[1] == '.') {
                    entries_to_skip--;
                } else if (entries_to_skip == 0) { 
                     return offset;
                }
            } else { 
                return offset;
            }
        }
        if (offset + entry->rec_len > BLOCK_SIZE) return BLOCK_SIZE;
        offset += entry->rec_len;
    }
    return offset; 
}

uint32_t inode_to_bgd(uint32_t inode_num_1_based) {
    if (INODES_PER_GROUP == 0) return 0;
    return (inode_num_1_based - 1) / INODES_PER_GROUP;
}

uint32_t inode_to_local(uint32_t inode_num_1_based) {
    if (INODES_PER_GROUP == 0) return 0;
    return (inode_num_1_based - 1) % INODES_PER_GROUP;
}

void load_metadata(void) {
    if (!metadata_loaded) {
        uint8_t temp_buffer[BLOCK_SIZE]; 
        
        read_fs_block(SUPERBLOCK_LBA, temp_buffer);
        memcpy(&sb, temp_buffer, sizeof(struct EXT2Superblock));

        uint32_t bgdt_total_physical_blocks = (sizeof(struct EXT2BlockGroupDescriptorTable) + BLOCK_SIZE - 1) / BLOCK_SIZE;
        uint8_t* bgdt_ptr = (uint8_t*)&bgdt;
        for(uint32_t i = 0; i < bgdt_total_physical_blocks; ++i) {
            read_fs_block(BGDT_LBA + i, temp_buffer);
            uint32_t copy_size = sizeof(struct EXT2BlockGroupDescriptorTable) - (i * BLOCK_SIZE);
            if (copy_size > BLOCK_SIZE) {
                copy_size = BLOCK_SIZE;
            }
            memcpy(bgdt_ptr + (i * BLOCK_SIZE), temp_buffer, copy_size);
        }
        metadata_loaded = true;
    }
}

void write_superblock_to_disk(void) {
    uint8_t temp_buffer[BLOCK_SIZE];
    memset(temp_buffer, 0, BLOCK_SIZE);
    memcpy(temp_buffer, &sb, sizeof(struct EXT2Superblock));
    if (BLOCK_SIZE >= sizeof(struct EXT2Superblock) + 2) { 
         temp_buffer[BLOCK_SIZE - 2] = 'O';
         temp_buffer[BLOCK_SIZE - 1] = 'K';
    }
    write_blocks(temp_buffer, SUPERBLOCK_LBA, 1);
}

void write_bgdt_to_disk(void) {
    uint8_t temp_buffer[BLOCK_SIZE];
    uint32_t bgdt_total_physical_blocks = (sizeof(struct EXT2BlockGroupDescriptorTable) + BLOCK_SIZE - 1) / BLOCK_SIZE;
    uint8_t* bgdt_ptr = (uint8_t*)&bgdt;
    for(uint32_t i = 0; i < bgdt_total_physical_blocks; ++i) {
        memset(temp_buffer, 0, BLOCK_SIZE);
        uint32_t copy_size = sizeof(struct EXT2BlockGroupDescriptorTable) - (i * BLOCK_SIZE);
        if (copy_size > BLOCK_SIZE) {
            copy_size = BLOCK_SIZE;
        }
        memcpy(temp_buffer, bgdt_ptr + (i * BLOCK_SIZE), copy_size);
        write_blocks(temp_buffer, BGDT_LBA + i, 1);
    }
}

struct EXT2Inode* get_inode(uint32_t inode_num) {
    load_metadata(); 

    if (inode_num == 0 || inode_num > sb.s_inodes_count) {
        return NULL;
    }

    uint32_t group_idx = inode_to_bgd(inode_num);
    if (group_idx >= GROUPS_COUNT) {
        return NULL;
    }

    uint32_t local_inode_idx_0_based = inode_to_local(inode_num);
    uint32_t inode_table_start_lba = bgdt.table[group_idx].bg_inode_table;
    
    uint32_t inodes_per_physical_block_val = BLOCK_SIZE / INODE_SIZE; 
    if (inodes_per_physical_block_val == 0) {
        return NULL;
    }

    uint32_t block_offset_in_table = local_inode_idx_0_based / inodes_per_physical_block_val;
    uint32_t offset_in_block = (local_inode_idx_0_based % inodes_per_physical_block_val) * INODE_SIZE;
    uint32_t inode_block_lba = inode_table_start_lba + block_offset_in_table;

    if (block_offset_in_table >= INODES_TABLE_BLOCK_COUNT) { 
        return NULL;
    }

    read_fs_block(inode_block_lba, inode_read_block_buffer); 
    memcpy(&static_inode_buffer, inode_read_block_buffer + offset_in_block, INODE_SIZE);

    return &static_inode_buffer;
}

void sync_node(struct EXT2Inode *node_data, uint32_t inode_num) {
    load_metadata();

    if (inode_num == 0 || inode_num > sb.s_inodes_count || node_data == NULL) {
        return;
    }

    uint32_t group_idx = inode_to_bgd(inode_num);
    if (group_idx >= GROUPS_COUNT) {
        return;
    }

    uint32_t local_inode_idx_0_based = inode_to_local(inode_num);
    uint32_t inode_table_start_lba = bgdt.table[group_idx].bg_inode_table;

    uint32_t inodes_per_physical_block_val = BLOCK_SIZE / INODE_SIZE;
     if (inodes_per_physical_block_val == 0) {
        return;
    }

    uint32_t block_offset_in_table = local_inode_idx_0_based / inodes_per_physical_block_val;
    uint32_t offset_in_block = (local_inode_idx_0_based % inodes_per_physical_block_val) * INODE_SIZE;
    uint32_t inode_block_lba = inode_table_start_lba + block_offset_in_table;

    uint8_t temp_inode_table_block_buffer[BLOCK_SIZE];
    read_fs_block(inode_block_lba, temp_inode_table_block_buffer);
    memcpy(temp_inode_table_block_buffer + offset_in_block, node_data, INODE_SIZE);
    write_blocks(temp_inode_table_block_buffer, inode_block_lba, 1);
}

uint32_t allocate_block(uint32_t prefered_bgd_idx) {
    load_metadata();
    if (sb.s_magic != EXT2_SUPER_MAGIC || sb.s_free_blocks_count == 0) return 0;
    if (GROUPS_COUNT == 0) return 0;

    uint32_t bgdt_num_blocks_on_disk = (sizeof(struct EXT2BlockGroupDescriptorTable) + BLOCK_SIZE - 1) / BLOCK_SIZE;

    for (uint32_t group_offset = 0; group_offset < GROUPS_COUNT; group_offset++) {
        uint32_t current_group_idx = (prefered_bgd_idx + group_offset) % GROUPS_COUNT;
        struct EXT2BlockGroupDescriptor *current_bgd = &bgdt.table[current_group_idx];

        if (current_bgd->bg_free_blocks_count > 0) {
            uint8_t block_bitmap_buffer[BLOCK_SIZE];
            read_fs_block(current_bgd->bg_block_bitmap, block_bitmap_buffer);

            for (uint32_t bit_idx = 0; bit_idx < sb.s_blocks_per_group; bit_idx++) {
                uint32_t byte_idx = bit_idx / 8;
                uint8_t bit_mask = 1 << (bit_idx % 8);
                
                if (byte_idx >= BLOCK_SIZE) break;

                if (!(block_bitmap_buffer[byte_idx] & bit_mask)) {
                    uint32_t potential_lba = (current_group_idx * sb.s_blocks_per_group) + bit_idx;
                    
                    bool is_reserved = false;
                    if (potential_lba == BOOT_SECTOR) is_reserved = true;
                    if (potential_lba == SUPERBLOCK_LBA) is_reserved = true;
                    for (uint32_t k=0; k < bgdt_num_blocks_on_disk; ++k) {
                        if (potential_lba == (BGDT_LBA + k)) {
                            is_reserved = true;
                            break;
                        }
                    }
                    if (potential_lba == current_bgd->bg_block_bitmap) is_reserved = true;
                    if (potential_lba == current_bgd->bg_inode_bitmap) is_reserved = true;
                    for (uint32_t k=0; k < INODES_TABLE_BLOCK_COUNT; ++k) {
                        if (potential_lba == (current_bgd->bg_inode_table + k)) {
                            is_reserved = true;
                            break;
                        }
                    }
                    if (is_reserved) continue;


                    set_bitmap_bit(block_bitmap_buffer, bit_idx);
                    write_blocks(block_bitmap_buffer, current_bgd->bg_block_bitmap, 1);

                    current_bgd->bg_free_blocks_count--;
                    sb.s_free_blocks_count--;
                                        
                    return potential_lba;
                }
            }
        }
    }
    return 0; 
}

uint32_t allocate_node(void) {
    load_metadata();
    if (sb.s_magic != EXT2_SUPER_MAGIC || sb.s_free_inodes_count == 0) return 0;
    if (GROUPS_COUNT == 0) return 0;

    for (uint32_t group_idx = 0; group_idx < GROUPS_COUNT; group_idx++) {
        struct EXT2BlockGroupDescriptor *current_bgd = &bgdt.table[group_idx];
        if (current_bgd->bg_free_inodes_count == 0) continue;
        
        uint8_t inode_bitmap_buffer[BLOCK_SIZE];
        read_fs_block(current_bgd->bg_inode_bitmap, inode_bitmap_buffer);

        uint32_t start_local_idx = 0;

        for (uint32_t local_idx_0_based = start_local_idx; local_idx_0_based < INODES_PER_GROUP; local_idx_0_based++) {
            uint32_t byte_idx = local_idx_0_based / 8;
            uint8_t bit_mask = 1 << (local_idx_0_based % 8);

            if (byte_idx >= BLOCK_SIZE) break; 

            if (!(inode_bitmap_buffer[byte_idx] & bit_mask)) { 
                uint32_t global_inode_num = (group_idx * INODES_PER_GROUP) + local_idx_0_based + 1;
                if (global_inode_num < sb.s_first_ino && global_inode_num != EXT2_ROOT_INO) { 
                    continue;
                }

                set_bitmap_bit(inode_bitmap_buffer, local_idx_0_based);
                write_blocks(inode_bitmap_buffer, current_bgd->bg_inode_bitmap, 1); 

                current_bgd->bg_free_inodes_count--;
                sb.s_free_inodes_count--;
                
                return global_inode_num; 
            }
        }
    }
    return 0; 
}

static void deallocate_block_recursive_helper(uint32_t block_lba, int level) {
    if (block_lba == 0) return;

    uint8_t current_block_buffer[BLOCK_SIZE]; 
    if (level > 0) { 
        read_fs_block(block_lba, current_block_buffer);
        uint32_t *pointers = (uint32_t *)current_block_buffer;
        uint32_t pointers_per_physical_block = BLOCK_SIZE / sizeof(uint32_t);
        for (uint32_t i = 0; i < pointers_per_physical_block; i++) {
            if (pointers[i] != 0) {
                deallocate_block_recursive_helper(pointers[i], level - 1);
            }
        }
    }

    uint32_t group_idx = block_lba / sb.s_blocks_per_group; 
    uint32_t bit_idx_in_group = block_lba % sb.s_blocks_per_group;

    if (group_idx < GROUPS_COUNT) {
        struct EXT2BlockGroupDescriptor *current_bgd = &bgdt.table[group_idx];
        uint8_t block_bitmap_buffer[BLOCK_SIZE];
        read_fs_block(current_bgd->bg_block_bitmap, block_bitmap_buffer);

        if ((block_bitmap_buffer[bit_idx_in_group / 8] >> (bit_idx_in_group % 8)) & 1) { 
            clear_bitmap_bit(block_bitmap_buffer, bit_idx_in_group);
            write_blocks(block_bitmap_buffer, current_bgd->bg_block_bitmap, 1);

            current_bgd->bg_free_blocks_count++;
            sb.s_free_blocks_count++;
        }
    }
}

uint32_t deallocate_block(uint32_t *locations, uint32_t count) {
    load_metadata();
    if (sb.s_magic != EXT2_SUPER_MAGIC || locations == NULL || count == 0) return 0;
    
    uint32_t deallocated_count = 0;
    for (uint32_t i = 0; i < count; i++) {
        if (locations[i] != 0) {
            deallocate_block_recursive_helper(locations[i], 0); 
            deallocated_count++;
        }
    }
    return deallocated_count; 
}


void deallocate_node(uint32_t inode_num) {
    load_metadata();
    if (sb.s_magic != EXT2_SUPER_MAGIC) return;
    if (inode_num == 0 || inode_num == EXT2_ROOT_INO) return; 
    
    struct EXT2Inode *inode_obj_ptr = get_inode(inode_num);
    if (!inode_obj_ptr) return;

    struct EXT2Inode temp_inode; 
    memcpy(&temp_inode, inode_obj_ptr, sizeof(struct EXT2Inode));

    uint32_t group_idx = inode_to_bgd(inode_num);
    uint32_t local_idx_0_based = inode_to_local(inode_num);

    if (group_idx >= GROUPS_COUNT) return;

    struct EXT2BlockGroupDescriptor *current_bgd = &bgdt.table[group_idx];
    uint8_t inode_bitmap_buffer[BLOCK_SIZE];
    read_fs_block(current_bgd->bg_inode_bitmap, inode_bitmap_buffer);

    if (!((inode_bitmap_buffer[local_idx_0_based / 8] >> (local_idx_0_based % 8)) & 1) ) {
        return; 
    }

    clear_bitmap_bit(inode_bitmap_buffer, local_idx_0_based);
    write_blocks(inode_bitmap_buffer, current_bgd->bg_inode_bitmap, 1);

    current_bgd->bg_free_inodes_count++;
    sb.s_free_inodes_count++;
    
    if ((temp_inode.i_mode & EXT2_S_IFDIR) && current_bgd->bg_used_dirs_count > 0) {
        current_bgd->bg_used_dirs_count--;
    }

    for (int i = 0; i < 12; i++) {
        if (temp_inode.i_block[i] != 0) {
            deallocate_block_recursive_helper(temp_inode.i_block[i], 0); 
        }
    }
    if (temp_inode.i_block[12] != 0) { 
        deallocate_block_recursive_helper(temp_inode.i_block[12], 1);
    }
    if (temp_inode.i_block[13] != 0) { 
        deallocate_block_recursive_helper(temp_inode.i_block[13], 2);
    }
    if (temp_inode.i_block[14] != 0) { 
        deallocate_block_recursive_helper(temp_inode.i_block[14], 3);
    }
    
    memset(&temp_inode, 0, sizeof(struct EXT2Inode)); 
    sync_node(&temp_inode, inode_num); 

    write_superblock_to_disk(); 
    write_bgdt_to_disk();
}

void init_directory_table(struct EXT2Inode *node, uint32_t inode_num_param, uint32_t parent_inode_num_param) {
    if (node == NULL || node->i_block[0] == 0) {
        if(node) {
            node->i_size = 0;
            node->i_blocks = 0;
        }
        return; 
    }

    uint8_t dir_data_buffer[BLOCK_SIZE];
    memset(dir_data_buffer, 0, BLOCK_SIZE); 

    node->i_size = BLOCK_SIZE; 
    node->i_blocks = 1; 
    
    uint32_t current_offset = 0;

    struct EXT2DirectoryEntry *dot_entry = (struct EXT2DirectoryEntry *)(dir_data_buffer + current_offset);
    dot_entry->inode = inode_num_param;
    dot_entry->name_len = 1;
    dot_entry->file_type = EXT2_FT_DIR;
    memcpy(get_entry_name(dot_entry), ".", 1);
    dot_entry->rec_len = get_entry_record_len(dot_entry->name_len);
    current_offset += dot_entry->rec_len;

    struct EXT2DirectoryEntry *dot_dot_entry = (struct EXT2DirectoryEntry *)(dir_data_buffer + current_offset);
    dot_dot_entry->inode = parent_inode_num_param;
    dot_dot_entry->name_len = 2;
    dot_dot_entry->file_type = EXT2_FT_DIR;
    memcpy(get_entry_name(dot_dot_entry), "..", 2);
    dot_dot_entry->rec_len = BLOCK_SIZE - current_offset; 
    
    write_blocks(dir_data_buffer, node->i_block[0], 1); 
}

void allocate_node_blocks(void *ptr_data_to_write, struct EXT2Inode *node, uint32_t prefered_bgd_idx) {
    load_metadata();
    if (sb.s_magic != EXT2_SUPER_MAGIC || node == NULL) return;

    uint32_t file_size = node->i_size;
    if (file_size == 0) {
        node->i_blocks = 0;
        for(int i=0; i<15; ++i) node->i_block[i] = 0;
        return;
    }

    uint32_t blocks_needed = (file_size + BLOCK_SIZE - 1) / BLOCK_SIZE; 
    node->i_blocks = blocks_needed; 
    
    uint32_t allocated_blocks_count = 0;
    uint8_t *current_data_ptr = (uint8_t *)ptr_data_to_write;
    uint32_t remaining_bytes_to_write = file_size;
    uint8_t temp_write_buffer[BLOCK_SIZE];

    for (uint32_t i = 0; i < 12 && allocated_blocks_count < blocks_needed; i++) {
        uint32_t new_block_lba = allocate_block(prefered_bgd_idx);
        if (new_block_lba == 0) {
            for(uint32_t k=0; k < i; k++) { 
                if(node->i_block[k] != 0) deallocate_block_recursive_helper(node->i_block[k], 0);
                node->i_block[k] = 0; 
            }
            node->i_size = allocated_blocks_count * BLOCK_SIZE; 
            node->i_blocks = allocated_blocks_count; 
            return; 
        }
        node->i_block[i] = new_block_lba;
        
        uint32_t bytes_this_block = (remaining_bytes_to_write < BLOCK_SIZE) ? remaining_bytes_to_write : BLOCK_SIZE;
        memset(temp_write_buffer, 0, BLOCK_SIZE);
        if (current_data_ptr != NULL && bytes_this_block > 0) {
            memcpy(temp_write_buffer, current_data_ptr, bytes_this_block);
            current_data_ptr += bytes_this_block;
        }
        write_blocks(temp_write_buffer, new_block_lba, 1);
        
        remaining_bytes_to_write -= bytes_this_block;
        allocated_blocks_count++;
    }

    uint32_t pointers_per_block = BLOCK_SIZE / sizeof(uint32_t);

    if (allocated_blocks_count < blocks_needed && node->i_block[12] == 0) { 
        uint32_t indirect_lba = allocate_block(prefered_bgd_idx);
        if (indirect_lba == 0) { return; }
        node->i_block[12] = indirect_lba;
        
        uint32_t indirect_pointers_buffer[pointers_per_block];
        memset(indirect_pointers_buffer, 0, BLOCK_SIZE);
        
        for (uint32_t i = 0; i < pointers_per_block && allocated_blocks_count < blocks_needed; i++) {
            uint32_t data_lba = allocate_block(prefered_bgd_idx);
            if (data_lba == 0) { return; }
            indirect_pointers_buffer[i] = data_lba;

            uint32_t bytes_this_block = (remaining_bytes_to_write < BLOCK_SIZE) ? remaining_bytes_to_write : BLOCK_SIZE;
            memset(temp_write_buffer, 0, BLOCK_SIZE);
            if (current_data_ptr != NULL && bytes_this_block > 0) {
                memcpy(temp_write_buffer, current_data_ptr, bytes_this_block);
                current_data_ptr += bytes_this_block;
            }
            write_blocks(temp_write_buffer, data_lba, 1);
            remaining_bytes_to_write -= bytes_this_block;
            allocated_blocks_count++;
        }
        write_blocks(indirect_pointers_buffer, indirect_lba, 1);
    }

    if (allocated_blocks_count < blocks_needed && node->i_block[13] == 0) { 
        uint32_t d_indirect_lba = allocate_block(prefered_bgd_idx);
        if (d_indirect_lba == 0) return;
        node->i_block[13] = d_indirect_lba;

        uint32_t d_indirect_pointers_buffer[pointers_per_block];
        memset(d_indirect_pointers_buffer, 0, BLOCK_SIZE);

        for (uint32_t i = 0; i < pointers_per_block && allocated_blocks_count < blocks_needed; i++) {
            uint32_t s_indirect_lba = allocate_block(prefered_bgd_idx);
            if (s_indirect_lba == 0) return;
            d_indirect_pointers_buffer[i] = s_indirect_lba;
            
            uint32_t s_indirect_pointers_buffer[pointers_per_block];
            memset(s_indirect_pointers_buffer, 0, BLOCK_SIZE);

            for (uint32_t j = 0; j < pointers_per_block && allocated_blocks_count < blocks_needed; j++) {
                uint32_t data_lba = allocate_block(prefered_bgd_idx);
                if (data_lba == 0) return;
                s_indirect_pointers_buffer[j] = data_lba;

                uint32_t bytes_this_block = (remaining_bytes_to_write < BLOCK_SIZE) ? remaining_bytes_to_write : BLOCK_SIZE;
                memset(temp_write_buffer, 0, BLOCK_SIZE);
                if (current_data_ptr != NULL && bytes_this_block > 0) {
                    memcpy(temp_write_buffer, current_data_ptr, bytes_this_block);
                    current_data_ptr += bytes_this_block;
                }
                write_blocks(temp_write_buffer, data_lba, 1);
                remaining_bytes_to_write -= bytes_this_block;
                allocated_blocks_count++;
            }
            write_blocks(s_indirect_pointers_buffer, s_indirect_lba, 1);
        }
        write_blocks(d_indirect_pointers_buffer, d_indirect_lba, 1);
    }
    
    if (allocated_blocks_count < blocks_needed) { 
        node->i_size = allocated_blocks_count * BLOCK_SIZE; 
        node->i_blocks = allocated_blocks_count;
    }
}


void create_ext2(void) {
    // framebuffer_write_string(0, 0, "create_ext2 (512B Blk): Start", 0x0F, 0x00);
    write_blocks(boot_sector, BOOT_SECTOR, 1);
    // framebuffer_write_string(1, 0, "Signature written (LBA 0).", 0x0A, 0x00);

    memset(&sb, 0, sizeof(struct EXT2Superblock));
    memset(&bgdt, 0, sizeof(struct EXT2BlockGroupDescriptorTable));

    sb.s_inodes_count = INODES_PER_GROUP * GROUPS_COUNT;
    sb.s_blocks_count = DISK_SPACE / BLOCK_SIZE;
    sb.s_r_blocks_count = 0;
    sb.s_first_data_block = SUPERBLOCK_LBA;
    sb.s_blocks_per_group = BLOCKS_PER_GROUP;
    sb.s_frags_per_group = BLOCKS_PER_GROUP;
    sb.s_inodes_per_group = INODES_PER_GROUP;
    sb.s_magic = EXT2_SUPER_MAGIC;
    sb.s_first_ino = EXT2_ROOT_INO;
    sb.s_prealloc_blocks = 0;
    sb.s_prealloc_dir_blocks = 0;

    uint32_t bgdt_total_physical_blocks = (sizeof(struct EXT2BlockGroupDescriptorTable) + BLOCK_SIZE - 1) / BLOCK_SIZE;
    uint32_t lba_after_bgdt = BGDT_LBA + bgdt_total_physical_blocks;
    uint32_t cumulative_lba_for_group_structs = lba_after_bgdt;

    uint32_t total_sb_free_blocks_init = 0;
    uint32_t total_sb_free_inodes_init = 0;

    for (uint32_t i = 0; i < GROUPS_COUNT; ++i) {
        bgdt.table[i].bg_block_bitmap = cumulative_lba_for_group_structs;
        cumulative_lba_for_group_structs += 1;
        bgdt.table[i].bg_inode_bitmap = cumulative_lba_for_group_structs;
        cumulative_lba_for_group_structs += 1;
        bgdt.table[i].bg_inode_table = cumulative_lba_for_group_structs;
        cumulative_lba_for_group_structs += INODES_TABLE_BLOCK_COUNT;

        uint32_t blocks_used_for_group_metadata = 1 + 1 + INODES_TABLE_BLOCK_COUNT;
        uint32_t inodes_used_in_this_group = 0;

        if (i == inode_to_bgd(EXT2_ROOT_INO)) {
            blocks_used_for_group_metadata += 1;
            inodes_used_in_this_group += 1;
            bgdt.table[i].bg_used_dirs_count = 1;
        } else {
            bgdt.table[i].bg_used_dirs_count = 0;
        }
        
        bgdt.table[i].bg_free_blocks_count = BLOCKS_PER_GROUP - blocks_used_for_group_metadata;
        bgdt.table[i].bg_free_inodes_count = INODES_PER_GROUP - inodes_used_in_this_group;
        
        total_sb_free_blocks_init += bgdt.table[i].bg_free_blocks_count;
        total_sb_free_inodes_init += bgdt.table[i].bg_free_inodes_count;
    }
    
    sb.s_free_blocks_count = total_sb_free_blocks_init;
    sb.s_free_inodes_count = total_sb_free_inodes_init;
    
    metadata_loaded = true; 

    write_superblock_to_disk(); 
    // framebuffer_write_string(2, 0, "Superblock written.", 0x0A, 0x00);

    write_bgdt_to_disk(); 
    // framebuffer_write_string(3, 0, "BGDT written.", 0x0A, 0x00);

    uint8_t local_bitmap_buffer[BLOCK_SIZE];

    for (uint32_t i = 0; i < GROUPS_COUNT; ++i) {
        memset(local_bitmap_buffer, 0, BLOCK_SIZE);
        
        if (i == 0) { // Khusus untuk grup 0, tandai blok global
            if (BOOT_SECTOR < BLOCKS_PER_GROUP) 
                set_bitmap_bit(local_bitmap_buffer, BOOT_SECTOR % BLOCKS_PER_GROUP);
            if (SUPERBLOCK_LBA < BLOCKS_PER_GROUP)
                set_bitmap_bit(local_bitmap_buffer, SUPERBLOCK_LBA % BLOCKS_PER_GROUP);
            for (uint32_t k = 0; k < bgdt_total_physical_blocks; ++k) {
                if ((BGDT_LBA + k) < BLOCKS_PER_GROUP) {
                     set_bitmap_bit(local_bitmap_buffer, (BGDT_LBA + k) % BLOCKS_PER_GROUP);
                }
            }
        }

        set_bitmap_bit(local_bitmap_buffer, (bgdt.table[i].bg_block_bitmap % BLOCKS_PER_GROUP));
        set_bitmap_bit(local_bitmap_buffer, (bgdt.table[i].bg_inode_bitmap % BLOCKS_PER_GROUP));
        for (uint32_t j = 0; j < INODES_TABLE_BLOCK_COUNT; ++j) {
            set_bitmap_bit(local_bitmap_buffer, ((bgdt.table[i].bg_inode_table + j) % BLOCKS_PER_GROUP));
        }
        if (i == inode_to_bgd(EXT2_ROOT_INO)) {
             uint32_t root_dir_data_lba = bgdt.table[i].bg_inode_table + INODES_TABLE_BLOCK_COUNT;
             set_bitmap_bit(local_bitmap_buffer, (root_dir_data_lba % BLOCKS_PER_GROUP));
        }
        write_blocks(local_bitmap_buffer, bgdt.table[i].bg_block_bitmap, 1);

        memset(local_bitmap_buffer, 0, BLOCK_SIZE);
        // Untuk EXT2_ROOT_INO = 1, dan sb.s_first_ino = 1, hanya root yang perlu ditandai
        if (i == inode_to_bgd(EXT2_ROOT_INO)) {
            for (uint32_t r_ino = 1; r_ino < EXT2_ROOT_INO; ++r_ino) {
                 if (inode_to_bgd(r_ino) == i) {
                    set_bitmap_bit(local_bitmap_buffer, inode_to_local(r_ino));
                 }
            }
            set_bitmap_bit(local_bitmap_buffer, inode_to_local(EXT2_ROOT_INO));
        }
        write_blocks(local_bitmap_buffer, bgdt.table[i].bg_inode_bitmap, 1);
    }
    // framebuffer_write_string(4, 0, "Bitmaps written.", 0x0A, 0x00);

    struct EXT2Inode root_inode_obj;
    memset(&root_inode_obj, 0, sizeof(struct EXT2Inode));
    root_inode_obj.i_mode = EXT2_S_IFDIR | ROOT_DIR_PERMISSIONS_OCTAL;
    
    uint32_t root_bgd_idx = inode_to_bgd(EXT2_ROOT_INO);
    uint32_t root_inode_table_start_lba = bgdt.table[root_bgd_idx].bg_inode_table;
    uint32_t root_dir_data_lba = root_inode_table_start_lba + INODES_TABLE_BLOCK_COUNT;
    root_inode_obj.i_block[0] = root_dir_data_lba;
    
    init_directory_table(&root_inode_obj, EXT2_ROOT_INO, EXT2_ROOT_INO); 
    
    sync_node(&root_inode_obj, EXT2_ROOT_INO);
    // framebuffer_write_string(5, 0, "Root inode written.", 0x0A, 0x00);
    
    // framebuffer_write_string(6, 0, "create_ext2: Filesystem initialized.", 0x0F, 0x00);
}

char* convert_block_to_static_string(const uint8_t *inp_str) {
    if (!inp_str) {
        internal_static_string_buffer[0] = '\0';
        return internal_static_string_buffer;
    }
    uint32_t i;
    for (i = 0; i < BLOCK_SIZE; i++) { 
        uint8_t byte_val = inp_str[i];
        if (byte_val >= 32 && byte_val <= 126) { 
            internal_static_string_buffer[i] = (char)byte_val;
        } else {
            internal_static_string_buffer[i] = '.'; 
        }
    }
    internal_static_string_buffer[BLOCK_SIZE] = '\0'; 
    return internal_static_string_buffer;
}

bool is_empty_storage(void) {
    uint8_t boot_sector_rcv[BLOCK_SIZE]; 
    read_blocks(boot_sector_rcv, BOOT_SECTOR, 1); 
    return memcmp(boot_sector_rcv, boot_sector, strlen(FILESYSTEM_SIGNATURE)) != 0;
}

bool is_directory_empty(uint32_t inode_param) {
    struct EXT2Inode *node = get_inode(inode_param);
    if (!node || !(node->i_mode & EXT2_S_IFDIR)) return true; 
    if (node->i_block[0] == 0) return true; 

    uint8_t block_content_buffer[BLOCK_SIZE]; 
    read_fs_block(node->i_block[0], block_content_buffer); 

    uint32_t offset = 0;
    while (offset < BLOCK_SIZE) { 
        struct EXT2DirectoryEntry *entry = get_directory_entry(block_content_buffer, offset); 
        if (!entry || entry->rec_len == 0) break; 
        if (entry->inode == 0 && entry->rec_len == 0) break;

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

void initialize_filesystem_ext2(void) {
    if (is_empty_storage()) {
        create_ext2(); 
    } else {
        load_metadata(); 
    }
}

int8_t write(struct EXT2DriverRequest *request) {
    load_metadata();
    // framebuffer_write_string(10, 0, "write: Entered", 0x0F, 0);

    if (!request || !request->name || request->name_len == 0) {
        return -1; 
    }

    struct EXT2Inode parent_inode_obj_actual; 
    struct EXT2Inode *p_parent_inode_from_disk = get_inode(request->parent_inode);
    if (!p_parent_inode_from_disk) {
        return 2; 
    }
    memcpy(&parent_inode_obj_actual, p_parent_inode_from_disk, sizeof(struct EXT2Inode));


    if (!(parent_inode_obj_actual.i_mode & EXT2_S_IFDIR)) {
        return 2; 
    }

    uint8_t dir_block_buffer_check[BLOCK_SIZE];
    for (int i = 0; i < 12 && parent_inode_obj_actual.i_block[i] != 0; ++i) {
        read_fs_block(parent_inode_obj_actual.i_block[i], dir_block_buffer_check);
        uint32_t offset = 0;
        struct EXT2DirectoryEntry *entry;
        while (offset < BLOCK_SIZE) { 
            entry = get_directory_entry(dir_block_buffer_check, offset);
            if (entry->inode == 0 && entry->rec_len == 0) break; 
            if (entry->rec_len == 0) break; 

            if (entry->inode != 0 && entry->name_len == request->name_len) {
                if (memcmp(get_entry_name(entry), request->name, request->name_len) == 0) {
                    return 1; 
                }
            }
            if (offset + entry->rec_len > BLOCK_SIZE) break;
            offset += entry->rec_len;
        }
    }

    uint32_t new_inode_num = allocate_node();
    if (new_inode_num == 0) {
        return -1; 
    }

    struct EXT2Inode new_inode_obj; 
    memset(&new_inode_obj, 0, sizeof(struct EXT2Inode));
    
    uint8_t new_entry_file_type;
    uint32_t prefered_bgd_for_new_node = inode_to_bgd(new_inode_num);

    if (request->buffer_size == 0) { 
        new_inode_obj.i_mode = EXT2_S_IFDIR | DEFAULT_DIR_PERMISSIONS;
        new_entry_file_type = EXT2_FT_DIR;
        
        uint32_t new_dir_data_block_lba = allocate_block(prefered_bgd_for_new_node);
        if (new_dir_data_block_lba == 0) {
            deallocate_node(new_inode_num); 
            return -1;
        }
        new_inode_obj.i_block[0] = new_dir_data_block_lba;
        init_directory_table(&new_inode_obj, new_inode_num, request->parent_inode); 
    } else { 
        new_inode_obj.i_mode = EXT2_S_IFREG | DEFAULT_FILE_PERMISSIONS;
        new_inode_obj.i_size = request->buffer_size;
        new_entry_file_type = EXT2_FT_REG_FILE;

        allocate_node_blocks(request->buf, &new_inode_obj, prefered_bgd_for_new_node);
        if (new_inode_obj.i_blocks == 0 && request->buffer_size > 0) { 
             deallocate_node(new_inode_num);
             return -1; 
        }
    }
    
    sync_node(&new_inode_obj, new_inode_num); 

    if (ext2_add_directory_entry(&parent_inode_obj_actual, 
                                 request->name, request->name_len, 
                                 new_inode_num, new_entry_file_type) != 0) {
        deallocate_node(new_inode_num); 
        return -1; 
    }
    
    sync_node(&parent_inode_obj_actual, request->parent_inode);

    if (new_entry_file_type == EXT2_FT_DIR) {
        bgdt.table[prefered_bgd_for_new_node].bg_used_dirs_count++;
    }
    
    write_superblock_to_disk();
    write_bgdt_to_disk();

    return 0; 
}

int8_t ext2_add_directory_entry(struct EXT2Inode* parent_inode_obj, 
                                      const char* name, uint8_t name_len, 
                                      uint32_t entry_inode_num, uint8_t file_type) {
    uint8_t dir_block_buffer[BLOCK_SIZE];
    uint16_t needed_len = get_entry_record_len(name_len);

    for (int i = 0; i < 12 && parent_inode_obj->i_block[i] != 0; ++i) {
        read_fs_block(parent_inode_obj->i_block[i], dir_block_buffer);
        uint32_t current_offset = 0;

        while (current_offset < BLOCK_SIZE) {
            struct EXT2DirectoryEntry *entry = get_directory_entry(dir_block_buffer, current_offset);

            if (entry->rec_len == 0) { break;  }
            
            uint16_t actual_len_of_current_entry = 0;
            if(entry->inode != 0) { 
                actual_len_of_current_entry = get_entry_record_len(entry->name_len);
            }


            if (entry->inode == 0 ) { 
                if (entry->rec_len >= needed_len) { // Cukup ruang di slot kosong ini
                    entry->inode = entry_inode_num;
                    entry->name_len = name_len;
                    entry->file_type = file_type;
                    memcpy(get_entry_name(entry), name, name_len);
                    write_blocks(dir_block_buffer, parent_inode_obj->i_block[i], 1);
                    return 0;
                }
            } else { // Entri terpakai, coba pecah jika ada ruang
                 if (entry->rec_len >= actual_len_of_current_entry + needed_len) {
                    uint16_t old_rec_len = entry->rec_len;
                    entry->rec_len = actual_len_of_current_entry;
                    
                    struct EXT2DirectoryEntry *new_entry = get_directory_entry(dir_block_buffer, current_offset + actual_len_of_current_entry);
                    new_entry->inode = entry_inode_num;
                    new_entry->name_len = name_len;
                    new_entry->file_type = file_type;
                    memcpy(get_entry_name(new_entry), name, name_len);
                    new_entry->rec_len = old_rec_len - actual_len_of_current_entry;
                    
                    write_blocks(dir_block_buffer, parent_inode_obj->i_block[i], 1);
                    return 0;
                }
            }
            if (current_offset + entry->rec_len > BLOCK_SIZE) break;
            if (entry->rec_len < get_entry_record_len(0)) break; // rec_len terlalu kecil
            current_offset += entry->rec_len;
        }
    }
    return -1; 
}

int8_t read_directory(struct EXT2DriverRequest *request){
    load_metadata();
    if (!request || !request->buf || request->buffer_size < BLOCK_SIZE) {
        return -1; 
    }

    struct EXT2Inode *dir_inode = get_inode(request->parent_inode);
    if (!dir_inode) {
        return 3; 
    }

    if (!(dir_inode->i_mode & EXT2_S_IFDIR)) {
        return 3; 
    }
    
    uint32_t target_inode_num = 0;
    bool target_is_dir_type = false;

    // If name is "." or "..", or if name is empty (read current dir specified by parent_inode)
    if ( (request->name_len == 1 && request->name[0] == '.') || 
         (request->name_len == 0 && request->parent_inode != 0) ) {
        target_inode_num = request->parent_inode;
        struct EXT2Inode *current_dir_inode = get_inode(target_inode_num);
        if (!current_dir_inode) return 2; // Not found
        if (!(current_dir_inode->i_mode & EXT2_S_IFDIR)) return 1; // Not a folder
        target_is_dir_type = true;
    } else if (request->name_len == 2 && request->name[0] == '.' && request->name[1] == '.') {
        if (request->parent_inode == EXT2_ROOT_INO) {
            target_inode_num = EXT2_ROOT_INO;
        } else {
            uint8_t parent_dir_block_buffer[BLOCK_SIZE];
            bool found_dot_dot = false;
            for(int i=0; i < 12 && dir_inode->i_block[i] != 0 && !found_dot_dot; ++i) {
                read_fs_block(dir_inode->i_block[i], parent_dir_block_buffer);
                uint32_t offset = 0;
                while(offset < BLOCK_SIZE) {
                    struct EXT2DirectoryEntry *entry = get_directory_entry(parent_dir_block_buffer, offset);
                    if(entry->inode == 0 && entry->rec_len == 0) break;
                    if(entry->rec_len == 0) break;
                    if(entry->name_len == 2 && get_entry_name(entry)[0] == '.' && get_entry_name(entry)[1] == '.'){
                        target_inode_num = entry->inode;
                        found_dot_dot = true;
                        break;
                    }
                    offset += entry->rec_len;
                }
            }
            if(!found_dot_dot) return 2; // ".." not found
        }
        struct EXT2Inode *actual_parent_inode = get_inode(target_inode_num);
        if (!actual_parent_inode) return 2; // Not found
        if (!(actual_parent_inode->i_mode & EXT2_S_IFDIR)) return 1; // Not a folder
        target_is_dir_type = true;

    } else { // Find specific entry by name
        uint8_t search_dir_block_buffer[BLOCK_SIZE];
        bool found = false;
        for (int i = 0; i < 12 && dir_inode->i_block[i] != 0 && !found; ++i) {
            read_fs_block(dir_inode->i_block[i], search_dir_block_buffer);
            uint32_t offset = 0;
            while (offset < BLOCK_SIZE) {
                struct EXT2DirectoryEntry *entry = get_directory_entry(search_dir_block_buffer, offset);
                if (entry->inode == 0 && entry->rec_len == 0) break;
                if (entry->rec_len == 0) break;

                if (entry->inode != 0 && entry->name_len == request->name_len) {
                    if (memcmp(get_entry_name(entry), request->name, request->name_len) == 0) {
                        target_inode_num = entry->inode;
                        if (entry->file_type == EXT2_FT_DIR) target_is_dir_type = true;
                        found = true;
                        break;
                    }
                }
                offset += entry->rec_len;
            }
        }
        if (!found) return 2; // Folder/entry not found
        if (!target_is_dir_type) return 1; // Found, but it's not a folder
    }

    if (target_inode_num == 0) return 2; 

    struct EXT2Inode *target_dir_inode = get_inode(target_inode_num);
    if (!target_dir_inode) return 2; // Target directory inode not found
    if (!(target_dir_inode->i_mode & EXT2_S_IFDIR)) return 1; // Target is not a folder

    if (target_dir_inode->i_block[0] == 0) { // Directory has no data blocks (empty except . and .. which should be in a block)
        memset(request->buf, 0, BLOCK_SIZE); 
        return 0; 
    }

    read_fs_block(target_dir_inode->i_block[0], request->buf);
    return 0; // Success
}

int8_t read(struct EXT2DriverRequest request){
    load_metadata();
    // framebuffer_write_string(25, 0, "read: Entered", 0x0F, 0);

    if (!request.name || request.name_len == 0 ) { //REMOVE || !request.buf
        return -1; 
    }
    
    struct EXT2Inode *parent_inode = get_inode(request.parent_inode);
    if (!parent_inode) {
        return 4; 
    }
    if (!(parent_inode->i_mode & EXT2_S_IFDIR)) {
        return 4; 
    }

    uint32_t file_inode_num = 0;
    uint8_t dir_block_buffer[BLOCK_SIZE];

    for (int i = 0; i < 12 && parent_inode->i_block[i] != 0; ++i) {
        read_fs_block(parent_inode->i_block[i], dir_block_buffer);
        uint32_t offset = 0;
        while (offset < BLOCK_SIZE) {
            struct EXT2DirectoryEntry *entry = get_directory_entry(dir_block_buffer, offset);
            if (entry->inode == 0 && entry->rec_len == 0) break;
            if (entry->rec_len == 0) break;

            if (entry->inode != 0 && entry->name_len == request.name_len) {
                if (memcmp(get_entry_name(entry), request.name, request.name_len) == 0) {
                    file_inode_num = entry->inode;
                    goto found_entry_for_read; 
                }
            }
            if (offset + entry->rec_len > BLOCK_SIZE) break;
            offset += entry->rec_len;
        }
    }

found_entry_for_read:
    if (file_inode_num == 0) {
        return 3; 
    }

    struct EXT2Inode *file_inode = get_inode(file_inode_num);
    if (!file_inode) {
        return 3; 
    }

    if (!(file_inode->i_mode & EXT2_S_IFREG)) {
        return 1; 
    }
    
    if (request.buffer_size == 0 && file_inode->i_size > 0) {
        return 2; 
    }


    uint32_t bytes_to_read_from_file = file_inode->i_size;
    uint32_t actual_bytes_to_copy_to_buffer = request.buffer_size;

    if (actual_bytes_to_copy_to_buffer > bytes_to_read_from_file) {
        actual_bytes_to_copy_to_buffer = bytes_to_read_from_file;
    }
    
    if (actual_bytes_to_copy_to_buffer == 0 && file_inode->i_size == 0) { 
        if(request.buf && request.buffer_size > 0) ((char*)request.buf)[0] = '\0'; 
        return 0; 
    }
    if (actual_bytes_to_copy_to_buffer == 0 && file_inode->i_size > 0){ // Buffer size is 0, but file has content
        return 2; 
    }


    uint8_t *out_buf_ptr = (uint8_t *)request.buf;
    uint32_t bytes_read_total = 0;
    uint8_t temp_data_block_buffer[BLOCK_SIZE];

    for (int i = 0; i < 12 && bytes_read_total < actual_bytes_to_copy_to_buffer; ++i) {
        if (file_inode->i_block[i] == 0) break; 
        read_fs_block(file_inode->i_block[i], temp_data_block_buffer);
        
        uint32_t bytes_from_this_block = BLOCK_SIZE;
        if (bytes_read_total + bytes_from_this_block > actual_bytes_to_copy_to_buffer) {
            bytes_from_this_block = actual_bytes_to_copy_to_buffer - bytes_read_total;
        }
        
        memcpy(out_buf_ptr + bytes_read_total, temp_data_block_buffer, bytes_from_this_block);
        bytes_read_total += bytes_from_this_block;
    }

    uint32_t pointers_per_block = BLOCK_SIZE / sizeof(uint32_t);
    if (bytes_read_total < actual_bytes_to_copy_to_buffer && file_inode->i_block[12] != 0) {
        uint32_t indirect_block_lba = file_inode->i_block[12];
        uint32_t indirect_pointers[pointers_per_block];
        read_fs_block(indirect_block_lba, indirect_pointers);

        for (uint32_t i = 0; i < pointers_per_block && bytes_read_total < actual_bytes_to_copy_to_buffer; ++i) {
            if (indirect_pointers[i] == 0) break;
            read_fs_block(indirect_pointers[i], temp_data_block_buffer);

            uint32_t bytes_from_this_block = BLOCK_SIZE;
            if (bytes_read_total + bytes_from_this_block > actual_bytes_to_copy_to_buffer) {
                bytes_from_this_block = actual_bytes_to_copy_to_buffer - bytes_read_total;
            }

            memcpy(out_buf_ptr + bytes_read_total, temp_data_block_buffer, bytes_from_this_block);
            bytes_read_total += bytes_from_this_block;
        }
    }
    
    if (bytes_read_total < actual_bytes_to_copy_to_buffer && file_inode->i_block[13] != 0) {
        uint32_t d_indirect_lba = file_inode->i_block[13];
        uint32_t d_indirect_pointers[pointers_per_block];
        read_fs_block(d_indirect_lba, d_indirect_pointers);

        for (uint32_t i = 0; i < pointers_per_block && bytes_read_total < actual_bytes_to_copy_to_buffer; ++i) {
            if (d_indirect_pointers[i] == 0) break;
            uint32_t s_indirect_lba = d_indirect_pointers[i];
            uint32_t s_indirect_pointers[pointers_per_block];
            read_fs_block(s_indirect_lba, s_indirect_pointers);

            for (uint32_t j = 0; j < pointers_per_block && bytes_read_total < actual_bytes_to_copy_to_buffer; ++j) {
                if (s_indirect_pointers[j] == 0) break;
                read_fs_block(s_indirect_pointers[j], temp_data_block_buffer);

                uint32_t bytes_from_this_block = BLOCK_SIZE;
                if (bytes_read_total + bytes_from_this_block > actual_bytes_to_copy_to_buffer) {
                    bytes_from_this_block = actual_bytes_to_copy_to_buffer - bytes_read_total;
                }
                memcpy(out_buf_ptr + bytes_read_total, temp_data_block_buffer, bytes_from_this_block);
                bytes_read_total += bytes_from_this_block;
            }
        }
    }
    return 0; 
}

int8_t delete(struct EXT2DriverRequest request) { 
    load_metadata();
    // framebuffer_write_string(26, 0, "delete: Entered", 0x0F, 0x00);

    if (!request.name || request.name_len == 0) {
        return -1; 
    }

    struct EXT2Inode *parent_inode_obj = get_inode(request.parent_inode);
    if (!parent_inode_obj) {
        return 3; 
    }
    if (!(parent_inode_obj->i_mode & EXT2_S_IFDIR)) {
        return 3; 
    }
    
    uint8_t dir_block_buffer[BLOCK_SIZE];
    uint32_t target_inode_num = 0;
    uint32_t entry_block_lba = 0;
    uint32_t entry_offset_in_block = 0;
    bool entry_found = false;


    for (int i = 0; i < 12 && parent_inode_obj->i_block[i] != 0 && !entry_found; ++i) {
        read_fs_block(parent_inode_obj->i_block[i], dir_block_buffer);
        uint32_t current_offset = 0;

        while (current_offset < BLOCK_SIZE) {
            struct EXT2DirectoryEntry *entry = get_directory_entry(dir_block_buffer, current_offset);
            if (entry->inode == 0 && entry->rec_len == 0) break;
            if (entry->rec_len == 0) break;

            if (entry->inode != 0 && entry->name_len == request.name_len) {
                if (memcmp(get_entry_name(entry), request.name, request.name_len) == 0) {
                    target_inode_num = entry->inode;
                    entry_block_lba = parent_inode_obj->i_block[i];
                    entry_offset_in_block = current_offset;
                    entry_found = true;
                    // prev_entry_ptr is now correctly identified as 'prev_entry_candidate' before this entry
                    goto found_entry_for_delete_func_delete; 
                }
            }
            if (current_offset + entry->rec_len > BLOCK_SIZE) break;
            current_offset += entry->rec_len;
        }
    }

found_entry_for_delete_func_delete:
    if (!entry_found || target_inode_num == 0) {
        return 1; 
    }

    struct EXT2Inode *target_inode = get_inode(target_inode_num);
    if (!target_inode) {
        return 1; 
    }

    if (request.is_directory) {
        if (!(target_inode->i_mode & EXT2_S_IFDIR)) {
            return -1; 
        }
        if (!is_directory_empty(target_inode_num)) {
            return 2; 
        }
    } else { 
        if (!(target_inode->i_mode & EXT2_S_IFREG)) {
             return -1; 
        }
    }
    
    read_fs_block(entry_block_lba, dir_block_buffer);
    struct EXT2DirectoryEntry *entry_to_delete = get_directory_entry(dir_block_buffer, entry_offset_in_block);
    
    struct EXT2DirectoryEntry *actual_prev_entry = NULL;
    if (entry_offset_in_block > 0) {
        uint32_t scan_offset = 0;
        while(scan_offset < entry_offset_in_block) {
            struct EXT2DirectoryEntry *current_scan_entry = get_directory_entry(dir_block_buffer, scan_offset);
            if (current_scan_entry->rec_len == 0 || scan_offset + current_scan_entry->rec_len > BLOCK_SIZE) break; 
            if (scan_offset + current_scan_entry->rec_len == entry_offset_in_block) {
                actual_prev_entry = current_scan_entry;
                break;
            }
            scan_offset += current_scan_entry->rec_len;
        }
    }


    if (actual_prev_entry != NULL && actual_prev_entry->inode != 0) { 
        actual_prev_entry->rec_len += entry_to_delete->rec_len;
        memset(entry_to_delete, 0, get_entry_record_len(entry_to_delete->name_len) < entry_to_delete->rec_len ? get_entry_record_len(entry_to_delete->name_len) : entry_to_delete->rec_len);

    } else { 
         entry_to_delete->inode = 0; 
    }
    write_blocks(dir_block_buffer, entry_block_lba, 1);

    deallocate_node(target_inode_num); 

    write_superblock_to_disk(); 
    write_bgdt_to_disk();       

    return 0; 
}



// Helper function to get inode by name (simplified for testing)
struct EXT2Inode* get_inode_by_name_from_parent(uint32_t parent_inode_num, const char* name, uint8_t name_len) {
    struct EXT2Inode* parent_inode = get_inode(parent_inode_num);
    if (!parent_inode || !(parent_inode->i_mode & EXT2_S_IFDIR)) {
        return NULL;
    }

    uint8_t dir_block_buffer[BLOCK_SIZE];
    for (int i = 0; i < 12 && parent_inode->i_block[i] != 0; ++i) {
        read_fs_block(parent_inode->i_block[i], dir_block_buffer);
        uint32_t offset = 0;
        while (offset < BLOCK_SIZE) {
            struct EXT2DirectoryEntry* entry = get_directory_entry(dir_block_buffer, offset);
            if (entry->inode == 0 && entry->rec_len == 0) break;
            if (entry->rec_len == 0) break;

            if (entry->inode != 0 && entry->name_len == name_len) {
                if (memcmp(get_entry_name(entry), name, name_len) == 0) {
                    return get_inode(entry->inode);
                }
            }
            if (offset + entry->rec_len > BLOCK_SIZE) break;
            offset += entry->rec_len;
        }
    }
    return NULL;
}

static int8_t ext2_find_entry_details(struct EXT2Inode* parent_inode_obj, const char* entry_name, uint8_t entry_name_len, 
                                      uint32_t* found_entry_inode_num, uint8_t* found_entry_file_type, 
                                      uint32_t* block_lba_containing_entry, uint32_t* offset_in_block_of_entry,
                                      uint16_t* entry_rec_len_val) {
    load_metadata();
    if (!parent_inode_obj || !(parent_inode_obj->i_mode & EXT2_S_IFDIR) || !entry_name || entry_name_len == 0) {
        return -1;
    }

    uint8_t dir_block_buffer[BLOCK_SIZE];
    for (int i = 0; i < 12 && parent_inode_obj->i_block[i] != 0; ++i) {
        read_fs_block(parent_inode_obj->i_block[i], dir_block_buffer);
        uint32_t current_offset = 0;
        while (current_offset < BLOCK_SIZE) {
            struct EXT2DirectoryEntry *entry = get_directory_entry(dir_block_buffer, current_offset);
            if (entry->rec_len == 0) break;
            if (entry->inode == 0 && entry->rec_len == 0 && current_offset == 0 && i > 0) break; 
            if (entry->inode == 0 && entry->rec_len == 0 && current_offset > 0 ) break; 
            if (entry->inode == 0 && entry->rec_len != 0) { /* Skip unused entry */ }
            else if (entry->name_len == entry_name_len) {
                if (memcmp(get_entry_name(entry), entry_name, entry_name_len) == 0) {
                    if (found_entry_inode_num) *found_entry_inode_num = entry->inode;
                    if (found_entry_file_type) *found_entry_file_type = entry->file_type;
                    if (block_lba_containing_entry) *block_lba_containing_entry = parent_inode_obj->i_block[i];
                    if (offset_in_block_of_entry) *offset_in_block_of_entry = current_offset;
                    if (entry_rec_len_val) *entry_rec_len_val = entry->rec_len;
                    return 0; 
                }
            }
            if (current_offset + entry->rec_len > BLOCK_SIZE || entry->rec_len < get_entry_record_len(0)) break;
            current_offset += entry->rec_len;
        }
    }
    return 1; 
}

static int8_t ext2_unlink_directory_entry(uint32_t parent_inode_num_param, struct EXT2Inode* parent_inode_obj_param, 
                                          const char* entry_name_param, uint8_t entry_name_len_param) {
    load_metadata();
    uint32_t target_entry_inode_num; 
    uint8_t target_entry_file_type; 
    uint32_t block_lba_val;
    uint32_t offset_in_block_val;
    uint16_t original_rec_len_val;

    if (ext2_find_entry_details(parent_inode_obj_param, entry_name_param, entry_name_len_param, 
                                &target_entry_inode_num, &target_entry_file_type, 
                                &block_lba_val, &offset_in_block_val, &original_rec_len_val) != 0) {
        return 1; 
    }

    if (block_lba_val == 0) return 1;

    uint8_t dir_block_buffer[BLOCK_SIZE];
    read_fs_block(block_lba_val, dir_block_buffer);

    struct EXT2DirectoryEntry *entry_to_remove = get_directory_entry(dir_block_buffer, offset_in_block_val);
    
    struct EXT2DirectoryEntry *previous_entry = NULL;
    if (offset_in_block_val > 0) {
        uint32_t scan_offset = 0;
        while(scan_offset < offset_in_block_val) {
            struct EXT2DirectoryEntry *current_scan = get_directory_entry(dir_block_buffer, scan_offset);
            if (current_scan->rec_len == 0 || scan_offset + current_scan->rec_len > BLOCK_SIZE) break; 
            if (scan_offset + current_scan->rec_len == offset_in_block_val) {
                previous_entry = current_scan;
                break;
            }
            if (current_scan->rec_len < get_entry_record_len(0)) break;
            scan_offset += current_scan->rec_len;
        }
    }

    if (previous_entry != NULL && previous_entry->inode != 0) { 
        previous_entry->rec_len += entry_to_remove->rec_len;
        memset(entry_to_remove, 0, original_rec_len_val); 
    } else {
        entry_to_remove->inode = 0; 
        
    }
    write_blocks(dir_block_buffer, block_lba_val, 1);
    
    struct EXT2Inode temp_target_inode_check;
    struct EXT2Inode* target_inode_check_ptr = get_inode(target_entry_inode_num);
    if(target_inode_check_ptr){
        memcpy(&temp_target_inode_check, target_inode_check_ptr, sizeof(struct EXT2Inode));
        if(temp_target_inode_check.i_mode & EXT2_S_IFDIR){
             uint32_t group_idx = inode_to_bgd(parent_inode_num_param);
             if(group_idx < GROUPS_COUNT && bgdt.table[group_idx].bg_used_dirs_count > 0){
                 bgdt.table[group_idx].bg_used_dirs_count--;
             }
        }
    }
    
    return 0; 
}


static int8_t ext2_modify_target_directory_dot_dot_entry(uint32_t target_dir_inode_num, uint32_t new_parent_dir_inode_num) {
    load_metadata();
    struct EXT2Inode target_dir_inode_obj_buffer;
    struct EXT2Inode* target_dir_inode_obj = get_inode(target_dir_inode_num);

    if (!target_dir_inode_obj || !(target_dir_inode_obj->i_mode & EXT2_S_IFDIR) || target_dir_inode_obj->i_block[0] == 0) {
        return -1; 
    }
    memcpy(&target_dir_inode_obj_buffer, target_dir_inode_obj, sizeof(struct EXT2Inode));
    target_dir_inode_obj = &target_dir_inode_obj_buffer;

    uint8_t dir_data_block_buf[BLOCK_SIZE];
    read_fs_block(target_dir_inode_obj->i_block[0], dir_data_block_buf);

    uint32_t current_offset = 0;
    bool dot_dot_was_updated = false;
    while (current_offset < BLOCK_SIZE) {
        struct EXT2DirectoryEntry *current_entry = get_directory_entry(dir_data_block_buf, current_offset);
        if (current_entry->rec_len == 0) break;
        if (current_entry->inode == 0 && current_entry->rec_len == 0 && current_offset == 0) break; 
        if (current_entry->inode == 0 && current_entry->rec_len == 0 && current_offset > 0) break; 


        if (current_entry->inode != 0 && current_entry->name_len == 2) {
            char* entry_name_ptr = get_entry_name(current_entry);
            if (entry_name_ptr[0] == '.' && entry_name_ptr[1] == '.') {
                current_entry->inode = new_parent_dir_inode_num;
                write_blocks(dir_data_block_buf, target_dir_inode_obj->i_block[0], 1);
                dot_dot_was_updated = true;
                break;
            }
        }
        if (current_offset + current_entry->rec_len > BLOCK_SIZE || current_entry->rec_len < get_entry_record_len(0)) break;
        current_offset += current_entry->rec_len;
    }
    return dot_dot_was_updated ? 0 : -1;
}

int8_t ext2_rename_or_move(uint32_t old_parent_inode_num, const char* old_name, uint8_t old_name_len, 
                           uint32_t new_parent_inode_num, const char* new_name, uint8_t new_name_len) {
    load_metadata();

    if (!old_name || old_name_len == 0 || !new_name || new_name_len == 0 ||
        old_parent_inode_num == 0 || new_parent_inode_num == 0) {
        return -1; 
    }
    
    if (old_parent_inode_num == new_parent_inode_num && old_name_len == new_name_len && memcmp(old_name, new_name, old_name_len) == 0) {
        return 0; 
    }

    struct EXT2Inode old_parent_inode_obj_local, new_parent_inode_obj_local;
    struct EXT2Inode *old_parent_inode_ptr = get_inode(old_parent_inode_num);
    if (!old_parent_inode_ptr || !(old_parent_inode_ptr->i_mode & EXT2_S_IFDIR)) return 3;
    memcpy(&old_parent_inode_obj_local, old_parent_inode_ptr, sizeof(struct EXT2Inode));

    struct EXT2Inode *new_parent_inode_ptr;
    if (old_parent_inode_num == new_parent_inode_num) {
        new_parent_inode_ptr = &old_parent_inode_obj_local; 
    } else {
        new_parent_inode_ptr = get_inode(new_parent_inode_num);
        if (!new_parent_inode_ptr || !(new_parent_inode_ptr->i_mode & EXT2_S_IFDIR)) return 3;
        memcpy(&new_parent_inode_obj_local, new_parent_inode_ptr, sizeof(struct EXT2Inode));
        new_parent_inode_ptr = &new_parent_inode_obj_local;
    }

    uint32_t source_entry_inode_num = 0;
    uint8_t source_entry_file_type = EXT2_FT_UNKNOWN;
    if (ext2_find_entry_details(&old_parent_inode_obj_local, old_name, old_name_len, &source_entry_inode_num, &source_entry_file_type, NULL, NULL, NULL) != 0) {
        return 1; 
    }
    if (source_entry_inode_num == 0) return 1;

    if (source_entry_file_type == EXT2_FT_DIR) {
        if (source_entry_inode_num == new_parent_inode_num) return 4; 
        uint32_t temp_parent_check_inode = new_parent_inode_num;
        while(temp_parent_check_inode != EXT2_ROOT_INO && temp_parent_check_inode != 0) {
            if (temp_parent_check_inode == source_entry_inode_num) return 4; 
            
            struct EXT2Inode temp_inode_obj_for_dotdot;
            struct EXT2Inode* temp_inode_for_dotdot_ptr = get_inode(temp_parent_check_inode);
            if(!temp_inode_for_dotdot_ptr || !(temp_inode_for_dotdot_ptr->i_mode & EXT2_S_IFDIR) || temp_inode_for_dotdot_ptr->i_block[0] == 0) break;
            memcpy(&temp_inode_obj_for_dotdot, temp_inode_for_dotdot_ptr, sizeof(struct EXT2Inode));

            uint8_t temp_dir_block[BLOCK_SIZE];
            read_fs_block(temp_inode_obj_for_dotdot.i_block[0], temp_dir_block);
            uint32_t temp_offset = 0;
            bool found_dot_dot_parent = false;
            while(temp_offset < BLOCK_SIZE){
                struct EXT2DirectoryEntry* e = get_directory_entry(temp_dir_block, temp_offset);
                if(e->rec_len == 0) break;
                if(e->inode != 0 && e->name_len == 2 && get_entry_name(e)[0] == '.' && get_entry_name(e)[1] == '.'){
                    temp_parent_check_inode = e->inode;
                    found_dot_dot_parent = true;
                    break;
                }
                if (temp_offset + e->rec_len > BLOCK_SIZE || e->rec_len < get_entry_record_len(0)) break;
                temp_offset += e->rec_len;
            }
            if(!found_dot_dot_parent) break; 
        }
    }
     
    uint32_t existing_target_check_inode_num = 0;
    if (ext2_find_entry_details(new_parent_inode_ptr, new_name, new_name_len, &existing_target_check_inode_num, NULL, NULL, NULL, NULL) == 0) {
        if (existing_target_check_inode_num != 0) {
            return 2; 
        }
    }
    
    if (ext2_add_directory_entry(new_parent_inode_ptr, new_name, new_name_len, source_entry_inode_num, source_entry_file_type) != 0) {
        return -1; 
    }
    sync_node(new_parent_inode_ptr, new_parent_inode_num);
    if (source_entry_file_type == EXT2_FT_DIR && old_parent_inode_num != new_parent_inode_num) {
        uint32_t new_parent_bgd_idx = inode_to_bgd(new_parent_inode_num);
        if(new_parent_bgd_idx < GROUPS_COUNT) {
            bgdt.table[new_parent_bgd_idx].bg_used_dirs_count++;
        }
    }


    if (ext2_unlink_directory_entry(old_parent_inode_num, &old_parent_inode_obj_local, old_name, old_name_len) != 0) {
        ext2_unlink_directory_entry(new_parent_inode_num, new_parent_inode_ptr, new_name, new_name_len); 
        sync_node(new_parent_inode_ptr, new_parent_inode_num); 
        if (source_entry_file_type == EXT2_FT_DIR && old_parent_inode_num != new_parent_inode_num) {
             uint32_t new_parent_bgd_idx = inode_to_bgd(new_parent_inode_num);
             if(new_parent_bgd_idx < GROUPS_COUNT && bgdt.table[new_parent_bgd_idx].bg_used_dirs_count > 0) {
                 bgdt.table[new_parent_bgd_idx].bg_used_dirs_count--;
             }
        }
        return -1; 
    }
    sync_node(&old_parent_inode_obj_local, old_parent_inode_num);
    
    if (source_entry_file_type == EXT2_FT_DIR && old_parent_inode_num != new_parent_inode_num) {
        if (ext2_modify_target_directory_dot_dot_entry(source_entry_inode_num, new_parent_inode_num) != 0) {
        }
    }

    write_superblock_to_disk();
    write_bgdt_to_disk();
    return 0;
}