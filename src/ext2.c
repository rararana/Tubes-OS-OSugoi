#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "header/stdlib/string.h"
#include "header/driver/ext2.h"

const uint8_t fs_signature[BLOCK_SIZE] = {
    'C', 'o', 'u', 'r', 's', 'e', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ',  ' ',
    'D', 'e', 's', 'i', 'g', 'n', 'e', 'd', ' ', 'b', 'y', ' ', ' ', ' ', ' ',  ' ',
    'L', 'a', 'b', ' ', 'S', 'i', 's', 't', 'e', 'r', ' ', 'I', 'T', 'B', ' ',  ' ',
    'M', 'a', 'd', 'e', ' ', 'w', 'i', 't', 'h', ' ', '<', '3', ' ', ' ', ' ',  ' ',
    '-', '-', '-', '-', '-', '-', '-', '-', '-', '-', '-', '2', '0', '2', '5', '\n',
    [BLOCK_SIZE-2] = 'O',
    [BLOCK_SIZE-1] = 'k',
};

struct EXT2BlockGroupDescriptorTable ext2_bgd_table;

int8_t read(struct EXT2DriverRequest request) {
    if (!request.buf || request.buffer_size == 0) return -1;
    if (request.parent_inode == 0) return -1;

    // Cek filesystem signature
    uint8_t *sig = get_block(0);
    if (memcmp(sig, fs_signature, BLOCK_SIZE) != 0) return -1;

    uint32_t bgd_index = inode_to_bgd(request.parent_inode);
    uint32_t local_index = inode_to_local(request.parent_inode);

    if (bgd_index >= GROUPS_COUNT || local_index >= INODES_PER_GROUP) return 2;

    struct EXT2BlockGroupDescriptor *bgd = &ext2_bgd_table.table[bgd_index];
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

int8_t read_directory(struct EXT2DriverRequest *prequest) {
    if (!prequest || !prequest->buf) return -1;
    if (prequest->parent_inode == 0) return -1;

    uint32_t bgd_index = inode_to_bgd(prequest->parent_inode);
    uint32_t local_index = inode_to_local(prequest->parent_inode);

    if (bgd_index >= GROUPS_COUNT || local_index >= INODES_PER_GROUP) return 2;

    struct EXT2BlockGroupDescriptor *bgd = &ext2_bgd_table.table[bgd_index];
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
            printf("%s: %s\n", entry->file_type == EXT2_FT_DIR ? "Directory" : "File", name);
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

    struct EXT2BlockGroupDescriptor *bgd = &ext2_bgd_table.table[bgd_index];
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
            write_block(2, &ext2_bgd_table); // Write back BGD table
        }
    }

    // Get the target inode
    bgd_index = inode_to_bgd(target_inode);
    local_index = inode_to_local(target_inode);
    struct EXT2BlockGroupDescriptor *target_bgd = &ext2_bgd_table.table[bgd_index];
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

    struct EXT2BlockGroupDescriptor *bgd = &ext2_bgd_table.table[bgd_index];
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
    uint32_t entry_offset = 0;

    while ((entry = get_directory_entry(block_data, offset)) != NULL) {
        if (entry->inode != 0) {
            char *name = get_entry_name(entry);
            if (strcmp(name, request.name) == 0) {
                // Check if we're looking for a directory or a file
                if ((request.is_directory && entry->file_type == EXT2_FT_DIR) ||
                    (!request.is_directory && entry->file_type == EXT2_FT_REG_FILE)) {
                    target_inode = entry->inode;
                    entry_offset = offset;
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
        write_block(2, &ext2_bgd_table); // Write back BGD table
    }

    // Deallocate the node (this will also deallocate all its blocks)
    deallocate_node(target_inode);

    // Remove the directory entry
    // Strategy: either merge with previous entry or mark as unused
    if (prev_entry != NULL && entry_offset + entry->rec_len == offset) {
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