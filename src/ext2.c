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
