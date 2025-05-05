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

static struct EXT2Superblock superblock;

void create_ext2() {
    memcpy((void*)BOOT_SECTOR, fs_signature, BLOCK_SIZE);
    superblock.s_inodes_count = 0;
    superblock.s_blocks_count = DISK_SPACE / BLOCK_SIZE;
    superblock.s_r_blocks_count = 0;
    superblock.s_free_blocks_count = superblock.s_blocks_count - 1; 
    superblock.s_free_inodes_count = 0; 
    superblock.s_first_data_block = 1;
    superblock.s_first_ino = 1; 
    superblock.s_blocks_per_group = BLOCKS_PER_GROUP;
    superblock.s_frags_per_group = 8; 
    superblock.s_inodes_per_group = INODES_PER_GROUP;
    superblock.s_magic = EXT2_SUPER_MAGIC;
    superblock.s_prealloc_blocks = 0;
    superblock.s_prealloc_dir_blocks = 0;
    memcpy((void*)1, &superblock, sizeof(struct EXT2Superblock));
    struct EXT2BlockGroupDescriptorTable bgdt;
    memset(&bgdt, 0, sizeof(bgdt)); 
    memcpy((void*)2, &bgdt, sizeof(struct EXT2BlockGroupDescriptorTable));
}

bool is_empty_storage() {
    uint8_t boot_sector[BLOCK_SIZE];
    memcpy(boot_sector, (void*)BOOT_SECTOR, BLOCK_SIZE); 
    return memcmp(boot_sector, fs_signature, BLOCK_SIZE) != 0;
}

void initialize_filesystem_ext2() {
    if (is_empty_storage()) {
        create_ext2();
    } else {
        memcpy(&superblock, (void*)1, sizeof(struct EXT2Superblock));
        struct EXT2BlockGroupDescriptorTable bgdt;
        memcpy(&bgdt, (void*)2, sizeof(struct EXT2BlockGroupDescriptorTable));
    }
}