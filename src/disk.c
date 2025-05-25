#include "header/driver/disk.h"
#include "header/cpu/portio.h"

// ATA Status Register bits
#define ATA_STATUS_ERR  0x01  // Error occurred
#define ATA_STATUS_DRQ  0x08  // Drive has data ready or is ready to accept data
#define ATA_STATUS_SRV  0x10  // Overlapped mode service request
#define ATA_STATUS_DF   0x20  // Drive fault error
#define ATA_STATUS_RDY  0x40  // Drive is ready
#define ATA_STATUS_BSY  0x80  // Drive is busy

static struct BlockBuffer block_cache;
static uint32_t cached_block_number = 0xFFFFFFFF; // Invalid block number initially

// Maximum timeout loop iterations
#define ATA_TIMEOUT     1000000

static int ATA_busy_wait() {
    uint32_t timeout = ATA_TIMEOUT;
    while ((in(0x1F7) & ATA_STATUS_BSY) && timeout > 0) {
        timeout--;
    }
    return timeout > 0; // Returns 1 if successful, 0 if timed out
}

static int ATA_DRQ_wait() {
    uint32_t timeout = ATA_TIMEOUT;
    while (!(in(0x1F7) & ATA_STATUS_DRQ) && timeout > 0) {
        timeout--;
    }
    return timeout > 0; // Returns 1 if successful, 0 if timed out
}

// Small delay after drive selection
static void ATA_io_wait() {
    // Reading the alternate status register provides a small delay
    for (int i = 0; i < 4; i++) {
        in(0x3F6);
    }
}

void read_blocks(void *ptr, uint32_t logical_block_address, uint8_t block_count) {
    if (!ATA_busy_wait()) return;
    
    // Select drive and set LBA mode
    out(0x1F6, 0xE0 | ((logical_block_address >> 24) & 0x0F));
    ATA_io_wait();
    
    // Send parameters
    out(0x1F2, block_count);
    out(0x1F3, (uint8_t) logical_block_address);
    out(0x1F4, (uint8_t) (logical_block_address >> 8));
    out(0x1F5, (uint8_t) (logical_block_address >> 16));
    
    // Send READ command
    out(0x1F7, 0x20);

    uint16_t *target = (uint16_t*) ptr;
    for (uint32_t i = 0; i < block_count; i++) {
        if (!ATA_busy_wait() || !ATA_DRQ_wait()) return;
        
        // Read data
        for (uint32_t j = 0; j < HALF_BLOCK_SIZE; j++) {
            target[j] = in16(0x1F0);
        }
        target += HALF_BLOCK_SIZE;
    }
}

void write_blocks(const void *ptr, uint32_t logical_block_address, uint8_t block_count) {
    if (!ATA_busy_wait()) return;
    
    // Select drive and set LBA mode
    out(0x1F6, 0xE0 | ((logical_block_address >> 24) & 0x0F));
    ATA_io_wait();
    
    // Send parameters
    out(0x1F2, block_count);
    out(0x1F3, (uint8_t) logical_block_address);
    out(0x1F4, (uint8_t) (logical_block_address >> 8));
    out(0x1F5, (uint8_t) (logical_block_address >> 16));
    
    // Send WRITE command
    out(0x1F7, 0x30);

    const uint16_t *source = (const uint16_t*) ptr;
    for (uint32_t i = 0; i < block_count; i++) {
        if (!ATA_busy_wait() || !ATA_DRQ_wait()) return;
        
        // Write data
        for (uint32_t j = 0; j < HALF_BLOCK_SIZE; j++) {
            out16(0x1F0, source[HALF_BLOCK_SIZE*i + j]);
        }
    }
    
    // Flush cache to ensure data is written to disk
    if (!ATA_busy_wait()) return;
    out(0x1F7, 0xE7);  // FLUSH CACHE command
    ATA_busy_wait();   // Wait for completion
}

uint8_t* get_block(uint32_t block_number) {
    // Check if requested block is already cached
    if (cached_block_number != block_number) {
        // Cache miss - read new block
        read_blocks(&block_cache, block_number, 1);
        cached_block_number = block_number;
    }
    
    return block_cache.buf;
}

void write_block(uint32_t block_number, const uint8_t* data) {
    // Copy data to block buffer
    for (int i = 0; i < BLOCK_SIZE; i++) {
        block_cache.buf[i] = data[i];
    }
    
    // Write to disk
    write_blocks(&block_cache, block_number, 1);
    
    // Update cache info
    cached_block_number = block_number;
}