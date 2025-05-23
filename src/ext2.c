#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "header/stdlib/string.h"
#include "header/driver/ext2.h"

// Prototipe fungsi
void write_superblock(void);
void write_bgdt(void);
uint32_t allocate_block(uint32_t prefered_bgd);
uint32_t deallocate_block(uint32_t *locations, uint32_t blocks);


static struct EXT2Superblock sb;
struct EXT2BlockGroupDescriptorTable bgdt;

#define SUPERBLOCK_BLOCK_LOCATION 1
#define BGDT_BLOCK_LOCATION       2


const uint8_t fs_signature[BLOCK_SIZE] = {
    'C', 'o', 'u', 'r', 's', 'e', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ',  ' ',
    'D', 'e', 's', 'i', 'g', 'n', 'e', 'd', ' ', 'b', 'y', ' ', ' ', ' ', ' ',  ' ',
    'L', 'a', 'b', ' ', 'S', 'i', 's', 't', 'e', 'r', ' ', 'I', 'T', 'B', ' ',  ' ',
    'M', 'a', 'd', 'e', ' ', 'w', 'i', 't', 'h', ' ', '<', '3', ' ', ' ', ' ',  ' ',
    '-', '-', '-', '-', '-', '-', '-', '-', '-', '-', '-', '2', '0', '2', '5', '\n',
    [BLOCK_SIZE-2] = 'O',
    [BLOCK_SIZE-1] = 'k',
};
// Helpers

/**
 * get the name of the entry
 * @param entry the directory entry (EXT2DirectoryEntry pointer)
 * @return the name of the entry (pointer within entry buffer)
 * Note: The name immediately follows the fixed EXT2DirectoryEntry struct.
 */
char *get_entry_name(void *entry) {
    struct EXT2DirectoryEntry *dir_entry = (struct EXT2DirectoryEntry *)entry;
    // Name is stored directly after the directory entry struct in memory
    return (char *)dir_entry + sizeof(struct EXT2DirectoryEntry);
}

/**
 * get the record length of the entry
 * Directory entries must be aligned to 4 bytes boundaries, 
 * and rec_len must be at least the size of the directory entry + name length.
 * @param name_len the length of the name of the entry
 * @return the aligned record length of the entry
 */
uint16_t get_entry_record_len(uint8_t name_len) {
    // Basic entry size without name
    uint16_t len = sizeof(struct EXT2DirectoryEntry) + name_len;
    // Align to next multiple of 4
    if (len % 4 != 0) {
        len += 4 - (len % 4);
    }
    return len;
}

/**
 * @brief get bgd index from inode, inode starts at 1
 * @param inode valid inode number (1 to INODES_PER_GROUP * GROUPS_COUNT)
 * @return block group descriptor index (0 to GROUPS_COUNT - 1)
 */
uint32_t inode_to_bgd(uint32_t inode) {
    // Inode numbering starts at 1, groups start at 0
    // Group index = (inode - 1) / INODES_PER_GROUP
    return (inode - 1) / INODES_PER_GROUP;
}


/**
 * @brief get inode local index in the corresponding block group descriptor
 * @param inode valid inode number (1 to INODES_PER_GROUP * GROUPS_COUNT)
 * @return local index (0-based) inside that group
 */
uint32_t inode_to_local(uint32_t inode) {
    // Local index inside group = (inode - 1) % INODES_PER_GROUP
    return (inode - 1) % INODES_PER_GROUP;
}


/**
 * @brief initialize a directory table with '.' and '..' entries
 * The first entry represents itself '.' pointing to 'inode'
 * The second entry represents its parent '..' pointing to 'parent_inode'
 * @param node pointer to inode struct (EXT2Inode) to initialize
 * @param inode inode number of the directory itself
 * @param parent_inode inode number of the parent directory (or itself if root)
 */
void init_directory_table(struct EXT2Inode *node, uint32_t inode, uint32_t parent_inode) {
    // Clear inode data first
    memset(node->i_block, 0, sizeof(node->i_block));
    node->i_mode = EXT2_S_IFDIR;
    node->i_size = BLOCK_SIZE; // Assuming one block for directory
    node->i_blocks = 2; // Number of 512-byte sectors (for 1KiB block = 2 sectors)
    
    // Allocate one block for directory entries (should be handled externally)
    // For this example, we assume the first block is allocated and assigned
    uint8_t block[BLOCK_SIZE];
    if (node->i_block[0] == 0) return;

    uint16_t rec_len_dot = get_entry_record_len(1);  // '.' length 1
    uint16_t rec_len_dotdot = BLOCK_SIZE - rec_len_dot; // rest of block for '..'

    // '.' entry
    struct EXT2DirectoryEntry *dot = (struct EXT2DirectoryEntry *)block;
    dot->inode = inode;
    dot->rec_len = rec_len_dot;
    dot->name_len = 1;
    dot->file_type = EXT2_FT_DIR;
    char *dot_name = get_entry_name(dot);
    dot_name[0] = '.';

    // '..' entry (immediately after '.')
    struct EXT2DirectoryEntry *dotdot = (struct EXT2DirectoryEntry *)(block + rec_len_dot);
    dotdot->inode = parent_inode;
    dotdot->rec_len = rec_len_dotdot;
    dotdot->name_len = 2;
    dotdot->file_type = EXT2_FT_DIR;
    char *dotdot_name = get_entry_name(dotdot);
    dotdot_name[0] = '.';
    dotdot_name[1] = '.';

    // Assign block pointer to inode's first data block (simulated here)
    // In actual FS, block number is stored in i_block[0]
    // For this example, we just store the block pointer in i_block[0] (as address)
    node->i_block[0] = (uint32_t)(uintptr_t)block; // Careful: casting pointer to uint32_t (platform dependent)
}

/**
 * @brief check whether filesystem signature is missing or not in boot sector
 *
 * @return true if memcmp(boot_sector, fs_signature) returning inequality
 */
bool is_empty_storage(void) {
    uint8_t *boot_sector = get_block(BOOT_SECTOR);
    return memcmp(boot_sector, fs_signature, BLOCK_SIZE) != 0;
}

struct EXT2Inode* get_inode(uint32_t inode) {
    if (inode == 0) return NULL; // inode 0 tidak valid

    // Hitung lokasi BGD dan indeks lokal inode
    uint32_t bgd_index = inode_to_bgd(inode);
    uint32_t local_index = inode_to_local(inode);

    // Validasi batas indeks
    if (bgd_index >= GROUPS_COUNT || local_index >= INODES_PER_GROUP) return NULL;

    // Ambil BGD terkait
    struct EXT2BlockGroupDescriptor* bgd = &bgdt.table[bgd_index];

    // Ambil tabel inode dari block yang ditunjuk oleh bg_inode_table
    struct EXT2InodeTable* inode_table = (struct EXT2InodeTable*) get_block(bgd->bg_inode_table);

    // Return pointer ke inode yang diminta
    return &inode_table->table[local_index];
}

/**
 * @brief create a new EXT2 filesystem. Will write fs_signature into boot sector,
 * initialize super block, bgd table, block and inode bitmap, and create root directory
 */
void create_ext2(void) {
    uint8_t *block0 = get_block(BOOT_SECTOR);
    memcpy(block0, fs_signature, BLOCK_SIZE);
    write_block(BOOT_SECTOR, block0);
    memset(&sb, 0, sizeof(struct EXT2Superblock));
    sb.s_inodes_count = INODES_PER_GROUP * GROUPS_COUNT;
    sb.s_blocks_count = DISK_SPACE / BLOCK_SIZE;

    sb.s_r_blocks_count = 0; 
    sb.s_free_blocks_count = sb.s_blocks_count - 10; 
    sb.s_free_inodes_count = sb.s_inodes_count - 1;  
    sb.s_first_data_block = 1;  
    sb.s_first_ino = 1;          
    sb.s_blocks_per_group = BLOCKS_PER_GROUP;
    sb.s_frags_per_group = 0;  
    sb.s_inodes_per_group = INODES_PER_GROUP;
    sb.s_magic = EXT2_SUPER_MAGIC;
    sb.s_prealloc_blocks = 0;
    sb.s_prealloc_dir_blocks = 0;
    uint8_t *block1 = get_block(1);
    memcpy(block1, &sb, sizeof(struct EXT2Superblock));
    write_block(1, block1);
    memset(&bgdt, 0, sizeof(struct EXT2BlockGroupDescriptorTable));
    uint32_t current_block = 3; 

    for (unsigned int i = 0; i < GROUPS_COUNT; i++) {
        bgdt.table[i].bg_block_bitmap = current_block++;
        bgdt.table[i].bg_inode_bitmap = current_block++;
        bgdt.table[i].bg_inode_table = current_block;
        current_block += INODES_TABLE_BLOCK_COUNT;
        bgdt.table[i].bg_free_blocks_count = BLOCKS_PER_GROUP - (1 + 1 + INODES_TABLE_BLOCK_COUNT);
        bgdt.table[i].bg_free_inodes_count = INODES_PER_GROUP - 1; // root inode dipakai
        bgdt.table[i].bg_used_dirs_count = 1; // root directory
    }

    uint8_t *block2 = get_block(2);
    memcpy(block2, &bgdt, sizeof(struct EXT2BlockGroupDescriptorTable));
    write_block(2, block2);
    uint8_t *inode_table_block = get_block(bgdt.table[0].bg_inode_table);
    memset(inode_table_block, 0, INODES_PER_GROUP * sizeof(struct EXT2Inode));
    struct EXT2InodeTable *inode_table = (struct EXT2InodeTable *)inode_table_block;
    init_directory_table(&inode_table->table[0], 1, 1); 
    write_block(bgdt.table[0].bg_inode_table, inode_table_block);
}

/**
 * @brief Initialize file system driver state, if is_empty_storage() then create_ext2()
 * Else, read and cache super block (located at block 1) and bgd table (located at block 2) into state
 */
void initialize_filesystem_ext2(void) {
    uint8_t *boot_sector = get_block(BOOT_SECTOR);
    
    // Debug: tampilkan 64 byte pertama boot sector  
    // int row = 5, col = 0;
    // for (int i = 0; i < 64; i++) {
    //     char c = boot_sector[i];
    //     if (c >= 32 && c <= 126) {
    //         framebuffer_write(row, col++, c, 0xF, 0);
    //     } else {
    //         framebuffer_write(row, col++, '.', 0xF, 0);
    //     }
    //     if (col >= 80) {
    //         row++;
    //         col = 0;
    //     }
    // }
    
    // Lanjutkan dengan logic asli
    if (is_empty_storage()) {
        create_ext2();
    } else {
        uint8_t *block1 = get_block(1);
        memcpy(&sb, block1, sizeof(struct EXT2Superblock));
        uint8_t *block2 = get_block(2);
        memcpy(&bgdt, block2, sizeof(struct EXT2BlockGroupDescriptorTable));
    }
}

/**
 * @brief check whether a directory table has children or not
 * @param inode inode number of a directory table
 * @return true if the directory is empty (only '.' and '..' entries present)
 */
bool is_directory_empty(uint32_t inode) {
    // In actual implementation, read the block(s) of the inode
    // For example, read the first data block (i_block[0]) of the inode
    // Check the first directory entry after '.' and '..'
    // Here, assume we have a function to get inode struct by inode number
    struct EXT2Inode *node = get_inode(inode);
    if (!node) return true; // treat error as empty

    // Get the first data block pointer
    uint8_t *block = (uint8_t *)(uintptr_t)node->i_block[0];
    if (!block) return true;

    uint32_t offset = 0;
    while (offset < BLOCK_SIZE) {
        struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)(block + offset);
        if (entry->inode != 0) {
            // Ignore '.' and '..' (names 1 and 2 chars)
            if (!(entry->name_len == 1 && get_entry_name(entry)[0] == '.') &&
                !(entry->name_len == 2 && strncmp(get_entry_name(entry), "..", 2) == 0)) {
                // Found an actual child entry
                return false;
            }
        }
        offset += entry->rec_len;
        if (entry->rec_len == 0) break; // safety check
    }
    return true;
}

// Main CRUD 

int8_t read(struct EXT2DriverRequest request) {
    if (!request.buf || request.buffer_size == 0) return -1;
    if (request.parent_inode == 0) return -1;

    // Cek filesystem signature
    uint8_t *sig = get_block(0);
    if (memcmp(sig, fs_signature, BLOCK_SIZE) != 0) return -1;

    uint32_t bgd_index = inode_to_bgd(request.parent_inode);
    uint32_t local_index = inode_to_local(request.parent_inode);

    if (bgd_index >= GROUPS_COUNT || local_index >= INODES_PER_GROUP) return 2;

    struct EXT2BlockGroupDescriptor *bgd = &bgdt.table[bgd_index];
    struct EXT2InodeTable *inode_table = (struct EXT2InodeTable *)get_block(bgd->bg_inode_table);
    struct EXT2Inode *inode = &inode_table->table[local_index];

    if ((inode->i_mode & EXT2_S_IFREG) == 0) return 1;

    uint32_t bytes_read = 0;
    for (int i = 0; i < 12 && bytes_read < request.buffer_size; ++i) {
        uint32_t block_index = inode->i_block[i];
        if (block_index == 0) break;

        void *block_data = get_block(block_index);
        uint32_t to_read = request.buffer_size - bytes_read;
        if (to_read > BLOCK_SIZE) to_read = BLOCK_SIZE;

        memcpy(request.buf + bytes_read, block_data, to_read);
        bytes_read += to_read;
    }

    return 0; // Berhasil walau data terbaca tidak penuh
}

struct EXT2DirectoryEntry* get_directory_entry(void *block_data, uint32_t offset) {
    // Periksa apakah offset masih dalam batas blok
    if (offset >= BLOCK_SIZE) {
        return NULL;
    }

    struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)((uint8_t *)block_data + offset);

    if (entry->rec_len == 0) { 
        return NULL; 
    }
    
    if (offset + sizeof(struct EXT2DirectoryEntry) > BLOCK_SIZE || offset + entry->rec_len > BLOCK_SIZE) {
        return NULL;
    }
    


    return entry;
}

int8_t read_directory(struct EXT2DriverRequest *prequest) {
    if (!prequest || !prequest->buf) return -1;
    if (prequest->parent_inode == 0) return -1;

    uint32_t bgd_index = inode_to_bgd(prequest->parent_inode);
    uint32_t local_index = inode_to_local(prequest->parent_inode);

    if (bgd_index >= GROUPS_COUNT || local_index >= INODES_PER_GROUP) return 2;

    struct EXT2BlockGroupDescriptor *bgd = &bgdt.table[bgd_index];
    struct EXT2InodeTable *inode_table = (struct EXT2InodeTable *)get_block(bgd->bg_inode_table);
    struct EXT2Inode *inode = &inode_table->table[local_index];

    if ((inode->i_mode & EXT2_S_IFDIR) == 0) return 1;

    uint32_t block_index = inode->i_block[0];
    void *block_data = get_block(block_index);
    uint32_t offset = 0;

    struct EXT2DirectoryEntry *entry;
    while ((entry = get_directory_entry(block_data, offset)) != NULL) {
        if (entry->inode != 0) {
            char *name = get_entry_name(entry);
            framebuffer_write_string(20, 0, name, 0xF, 0);
        }
        offset += entry->rec_len;
    }

    return 0;
}

/**
 * Implementation of write() and delete() functions for EXT2 filesystem
 */

/**
 * @brief EXT2 write, write a file or a folder to file system
 *
 * @param request All attribute will be used for write except is_dir, buffer_size == 0 then create a folder / directory. 
 * It is possible that exist file with name same as a folder
 * @return Error code: 0 success - 1 file/folder already exist - 2 invalid parent folder - -1 unknown
 */
int8_t write(struct EXT2DriverRequest *request) {
    if (!request || request->parent_inode == 0) return -1;

    // Check filesystem signature
    uint8_t *sig = get_block(0);
    if (memcmp(sig, fs_signature, BLOCK_SIZE) != 0) return -1;

    uint32_t bgd_index = inode_to_bgd(request->parent_inode);
    uint32_t local_index = inode_to_local(request->parent_inode);

    if (bgd_index >= GROUPS_COUNT || local_index >= INODES_PER_GROUP) return 2;

    struct EXT2BlockGroupDescriptor *bgd = &bgdt.table[bgd_index];
    struct EXT2InodeTable *inode_table = (struct EXT2InodeTable *)get_block(bgd->bg_inode_table);
    struct EXT2Inode *parent_inode = &inode_table->table[local_index];

    // Check if parent is a directory
    if ((parent_inode->i_mode & EXT2_S_IFDIR) == 0) return 2;

    // Find the directory entry for the file/folder
    uint32_t block_index = parent_inode->i_block[0];
    void *block_data = get_block(block_index);
    uint32_t offset = 0;
    struct EXT2DirectoryEntry *entry;
    uint32_t target_inode = 0;

    while ((entry = get_directory_entry(block_data, offset)) != NULL) {
        if (entry->inode != 0) {
            char *name = get_entry_name(entry);
            if (strcmp(name, request->name) == 0) {
                // File/folder with this name already exists
                if ((entry->file_type == EXT2_FT_DIR && request->buffer_size == 0) ||
                    (entry->file_type == EXT2_FT_REG_FILE && request->buffer_size > 0)) {
                    return 1; // File/folder already exists with same type
                }
                target_inode = entry->inode;
                break;
            }
        }
        offset += entry->rec_len;
    }

    // If target doesn't exist, create it
    if (target_inode == 0) {
        // Allocate new inode
        target_inode = allocate_node();
        if (target_inode == 0) return -1; // No free inodes

        // Create directory entry
        uint16_t rec_len = get_entry_record_len(request->name_len);
        
        // Find space for the new entry
        offset = 0;
        bool entry_added = false;
        while ((entry = get_directory_entry(block_data, offset)) != NULL) {
            uint16_t actual_size = get_entry_record_len(entry->name_len);
            
            if (entry->rec_len > actual_size) {
                // Found space to add the new entry
                uint16_t remaining_space = entry->rec_len - actual_size;
                if (remaining_space >= rec_len) {
                    // Adjust the current entry's length
                    entry->rec_len = actual_size;
                    
                    // Add the new entry after the current one
                    struct EXT2DirectoryEntry *new_entry_ptr = 
                        (struct EXT2DirectoryEntry *)((char *)entry + actual_size);
                    new_entry_ptr->inode = target_inode;
                    new_entry_ptr->rec_len = remaining_space;
                    new_entry_ptr->name_len = request->name_len;
                    new_entry_ptr->file_type = (request->buffer_size == 0) ? EXT2_FT_DIR : EXT2_FT_REG_FILE;
                    
                    // Copy the name
                    memcpy(get_entry_name(new_entry_ptr), request->name, request->name_len);
                    
                    entry_added = true;
                    break;
                }
            }
            offset += entry->rec_len;
        }

        if (!entry_added) {
            // Directory is full and we couldn't add a new entry
            deallocate_node(target_inode);
            return -1;
        }

        // Update the block with the new directory entry
        write_block(block_index, block_data);

        // Update parent directory's bg_used_dirs_count if creating a directory
        if (request->buffer_size == 0) {
            bgd->bg_used_dirs_count++;
            write_block(2, (const uint8_t *)&bgdt); // Write back BGD table
        }
    }

    // Get the target inode
    bgd_index = inode_to_bgd(target_inode);
    local_index = inode_to_local(target_inode);
    struct EXT2BlockGroupDescriptor *target_bgd = &bgdt.table[bgd_index];
    struct EXT2InodeTable *target_inode_table = (struct EXT2InodeTable *)get_block(target_bgd->bg_inode_table);
    struct EXT2Inode *inode = &target_inode_table->table[local_index];

    // Initialize or update the inode
    if (request->buffer_size == 0) {
        // Creating a directory
        memset(inode, 0, sizeof(struct EXT2Inode));
        inode->i_mode = EXT2_S_IFDIR | 0755; // directory with rwxr-xr-x permissions
        
        // Initialize directory table with . and .. entries
        init_directory_table(inode, target_inode, request->parent_inode);
    } else {
        // Creating or updating a file
        // Clean up existing blocks if any
        deallocate_blocks(inode->i_block, inode->i_blocks);
        
        // Reset inode
        memset(inode, 0, sizeof(struct EXT2Inode));
        inode->i_mode = EXT2_S_IFREG | 0644; // regular file with rw-r--r-- permissions
        inode->i_size = request->buffer_size;
        
        // Allocate and write blocks
        allocate_node_blocks(request->buf, inode, bgd_index);
    }
    
    // Sync inode back to disk
    sync_node(inode, target_inode);

    return 0; // Success
}

/**
 * @brief EXT2 delete, delete a file or empty directory in file system
 * @param request buf and buffer_size is unused, is_directory == true means delete folder (possible file with name same as folder)
 * @return Error code: 0 success - 1 not found - 2 folder is not empty - 3 parent folder invalid -1 unknown
 */
int8_t delete(struct EXT2DriverRequest request) {
    if (request.parent_inode == 0) return 3;
    
    // Check filesystem signature
    uint8_t *sig = get_block(0);
    if (memcmp(sig, fs_signature, BLOCK_SIZE) != 0) return -1;

    uint32_t bgd_index = inode_to_bgd(request.parent_inode);
    uint32_t local_index = inode_to_local(request.parent_inode);

    if (bgd_index >= GROUPS_COUNT || local_index >= INODES_PER_GROUP) return 3;

    struct EXT2BlockGroupDescriptor *bgd = &bgdt.table[bgd_index];
    struct EXT2InodeTable *inode_table = (struct EXT2InodeTable *)get_block(bgd->bg_inode_table);
    struct EXT2Inode *parent_inode = &inode_table->table[local_index];

    // Check if parent is a directory
    if ((parent_inode->i_mode & EXT2_S_IFDIR) == 0) return 3;

    // Find the directory entry for the file/folder
    uint32_t block_index = parent_inode->i_block[0];
    void *block_data = get_block(block_index);
    uint32_t offset = 0;
    struct EXT2DirectoryEntry *entry, *prev_entry = NULL;
    uint32_t target_inode = 0;

    while ((entry = get_directory_entry(block_data, offset)) != NULL) {
        if (entry->inode != 0) {
            char *name = get_entry_name(entry);
            if (strcmp(name, request.name) == 0) {
                // Check if we're looking for a directory or a file
                if ((request.is_directory && entry->file_type == EXT2_FT_DIR) ||
                    (!request.is_directory && entry->file_type == EXT2_FT_REG_FILE)) {
                    target_inode = entry->inode;
                    break;
                }
            }
        }
        prev_entry = entry;
        offset += entry->rec_len;
    }

    // If target doesn't exist, return error
    if (target_inode == 0) return 1;

    // Check if directory is empty (if applicable)
    if (request.is_directory) {
        if (!is_directory_empty(target_inode)) {
            return 2; // Directory not empty
        }
        
        // If directory is being deleted, decrement bg_used_dirs_count
        bgd->bg_used_dirs_count--;
        write_block(2, (const uint8_t *)&bgdt); // Write back BGD table
    }

    // Deallocate the node (this will also deallocate all its blocks)
    deallocate_node(target_inode);

    // Remove the directory entry
    // Strategy: either merge with previous entry or mark as unused
    if (prev_entry != NULL) {
        // Merge with previous entry
        prev_entry->rec_len += entry->rec_len;
    } else {
        // Mark as unused but preserve rec_len
        entry->inode = 0;
    }

    // Write back the directory block
    write_block(block_index, block_data);

    return 0; // Success
}

uint32_t allocate_node(void) {
    for (uint32_t group = 0; group < GROUPS_COUNT; group++) {
        struct EXT2BlockGroupDescriptor *bgd = &bgdt.table[group];
        struct BlockBuffer bitmap;
        read_blocks(&bitmap, bgd->bg_inode_bitmap, 1);

        for (uint32_t i = 0; i < INODES_PER_GROUP; i++) {
            uint32_t byte = i / 8;
            uint8_t bit = i % 8;
            if (!(bitmap.buf[byte] & (1 << bit))) {
                bitmap.buf[byte] |= (1 << bit);
                write_blocks(&bitmap, bgd->bg_inode_bitmap, 1);
                bgd->bg_free_inodes_count--;
                sb.s_free_inodes_count--;
                write_superblock();
                write_bgdt();
                return group * INODES_PER_GROUP + i + 1;
            }
        }
    }
    return 0;
}

void deallocate_node(uint32_t inode) {
    uint32_t index = inode - 1;
    uint32_t group = index / INODES_PER_GROUP;
    uint32_t local_index = index % INODES_PER_GROUP;

    struct EXT2BlockGroupDescriptor *bgd = &bgdt.table[group];
    struct BlockBuffer bitmap;
    read_blocks(&bitmap, bgd->bg_inode_bitmap, 1);

    uint32_t byte = local_index / 8;
    uint8_t bit = local_index % 8;
    bitmap.buf[byte] &= ~(1 << bit);
    write_blocks(&bitmap, bgd->bg_inode_bitmap, 1);

    bgd->bg_free_inodes_count++;
    sb.s_free_inodes_count++;
    write_superblock();
    write_bgdt();

    struct EXT2InodeTable inode_table;
    read_blocks(&inode_table, bgd->bg_inode_table, INODES_TABLE_BLOCK_COUNT);
    struct EXT2Inode *node = &inode_table.table[local_index];

    deallocate_blocks(node->i_block, node->i_blocks);
    memset(node, 0, sizeof(struct EXT2Inode));
    write_blocks(&inode_table, bgd->bg_inode_table, INODES_TABLE_BLOCK_COUNT);
}

void deallocate_blocks(void *loc, uint32_t blocks) {
    uint32_t *block_ptrs = (uint32_t *)loc;
    for (uint32_t i = 0; i < blocks; i++) {
        if (block_ptrs[i]) {
            deallocate_block(&block_ptrs[i], 1);
        }
    }
}

uint32_t deallocate_block(uint32_t *locations, uint32_t blocks) {
    for (uint32_t i = 0; i < blocks; i++) {
        uint32_t block = locations[i];
        if (block) {
            uint32_t group = block / BLOCKS_PER_GROUP;
            struct EXT2BlockGroupDescriptor *bgd = &bgdt.table[group];
            struct BlockBuffer block_bitmap;
            read_blocks(&block_bitmap, bgd->bg_block_bitmap, 1);

            uint32_t local_block = block % BLOCKS_PER_GROUP;
            uint32_t byte = local_block / 8;
            uint8_t bit = local_block % 8;
            block_bitmap.buf[byte] &= ~(1 << bit);
            write_blocks(&block_bitmap, bgd->bg_block_bitmap, 1);

            bgd->bg_free_blocks_count++;
            sb.s_free_blocks_count++;
        }
    }
    write_superblock();
    write_bgdt();
    return 0;
}

void allocate_node_blocks(void *ptr, struct EXT2Inode *node, uint32_t prefered_bgd) {
    uint32_t blocks_needed = node->i_blocks;
    uint32_t allocated = 0;

    for (uint32_t i = 0; i < 12 && allocated < blocks_needed; i++) {
        node->i_block[i] = allocate_block(prefered_bgd);
        write_block(node->i_block[i], (uint8_t*)ptr + allocated * BLOCK_SIZE);
        allocated++;
    }

    if (allocated < blocks_needed) {
        node->i_block[12] = allocate_block(prefered_bgd);
        uint32_t indirect_blocks[BLOCK_SIZE / sizeof(uint32_t)] = {0};
        for (uint32_t i = 0; i < BLOCK_SIZE / sizeof(uint32_t) && allocated < blocks_needed; i++) {
            indirect_blocks[i] = allocate_block(prefered_bgd);
            write_block(indirect_blocks[i], (uint8_t*)ptr + allocated * BLOCK_SIZE);
            allocated++;
        }
        write_block(node->i_block[12], (const uint8_t*)indirect_blocks); 
    }
}

void sync_node(struct EXT2Inode *node, uint32_t inode) {
    uint32_t index = inode - 1;
    uint32_t group = index / INODES_PER_GROUP;
    uint32_t local_index = index % INODES_PER_GROUP;

    struct EXT2BlockGroupDescriptor *bgd = &bgdt.table[group];
    struct EXT2InodeTable inode_table;
    read_blocks(&inode_table, bgd->bg_inode_table, INODES_TABLE_BLOCK_COUNT);
    inode_table.table[local_index] = *node;
    write_blocks(&inode_table, bgd->bg_inode_table, INODES_TABLE_BLOCK_COUNT);
}

void write_superblock(void) {
    // Asumsikan sizeof(sb) <= BLOCK_SIZE dan write_block menangani ini.
    // Jika sb lebih besar dari BLOCK_SIZE, Anda perlu menggunakan write_blocks
    // dan memecah sb menjadi beberapa blok.
    // Untuk kesederhanaan, kita gunakan write_block dengan cast ke uint8_t*.
    write_block(SUPERBLOCK_BLOCK_LOCATION, (const uint8_t*)&sb);
}

/**
 * @brief Menulis Block Group Descriptor Table (BGDT) ke disk.
 */
void write_bgdt(void) {
    // Sama seperti write_superblock, asumsikan ukuran bgdt sesuai.
    write_block(BGDT_BLOCK_LOCATION, (const uint8_t*)&bgdt);
}

/**
 * @brief Mengalokasikan sebuah blok data kosong dari filesystem.
 *
 * @param prefered_bgd Indeks block group descriptor yang diutamakan untuk alokasi.
 * @return Nomor blok absolut yang dialokasikan, atau 0 jika tidak ada blok bebas.
 */
uint32_t allocate_block(uint32_t prefered_bgd) {
    struct BlockBuffer bitmap_buffer; // Buffer untuk membaca bitmap

    // Coba grup yang diutamakan terlebih dahulu
    uint32_t groups_to_check[GROUPS_COUNT];
    groups_to_check[0] = prefered_bgd;
    uint32_t check_idx = 1;
    for (uint32_t i = 0; i < GROUPS_COUNT; i++) {
        if (i != prefered_bgd) {
             if (check_idx < GROUPS_COUNT) { 
                groups_to_check[check_idx++] = i;
             }
        }
    }

    for (uint32_t i = 0; i < GROUPS_COUNT; i++) {
        uint32_t current_group_idx = groups_to_check[i];
         if (current_group_idx >= GROUPS_COUNT) continue; 

        struct EXT2BlockGroupDescriptor *bgd = &bgdt.table[current_group_idx];

        if (bgd->bg_free_blocks_count > 0) {
            // Baca bitmap blok untuk grup ini
            // Argumen: buffer, alamat blok bitmap, jumlah blok (1 untuk bitmap)
            read_blocks(&bitmap_buffer, bgd->bg_block_bitmap, 1);

            // Cari bit 0 (blok kosong) di bitmap
            for (uint32_t bit_idx = 0; bit_idx < sb.s_blocks_per_group; bit_idx++) {
                uint32_t byte_in_bitmap = bit_idx / 8;
                uint8_t bit_in_byte = bit_idx % 8;
                
                if (byte_in_bitmap >= BLOCK_SIZE) break; 


                if (!(bitmap_buffer.buf[byte_in_bitmap] & (1 << bit_in_byte))) {
                    // Blok ditemukan, tandai sebagai terpakai (set bit ke 1)
                    bitmap_buffer.buf[byte_in_bitmap] |= (1 << bit_in_byte);

                    // Tulis kembali bitmap yang sudah dimodifikasi
                    write_blocks(&bitmap_buffer, bgd->bg_block_bitmap, 1);

                    // Update metadata
                    bgd->bg_free_blocks_count--;
                    sb.s_free_blocks_count--;

                    // Simpan perubahan ke superblock dan BGDT
                    write_superblock();
                    write_bgdt();

                    // Hitung nomor blok absolut
                    // sb.s_first_data_block adalah blok pertama yang dapat digunakan untuk data/metadata setelah boot/sb/bgdt
                    // Bit ke-`bit_idx` dalam bitmap grup `current_group_idx` merepresentasikan blok data ke-`bit_idx` *dalam grup tersebut*.
                    uint32_t absolute_block_number = (current_group_idx * sb.s_blocks_per_group) + sb.s_first_data_block + bit_idx;
                    return absolute_block_number;
                }
            }
        }
    }

    return 0; // Tidak ada blok bebas yang ditemukan
}