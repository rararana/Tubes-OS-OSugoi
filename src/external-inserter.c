#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>

#include "filesystem/ext2.h"
#include "filesystem/disk.h"
#include "stdlib/string.h"

// Constants
#define IMAGE_SIZE (4*1024*1024)  // 4 MB
#define MAX_FILENAME_LEN 255
#define FALSE false
#define TRUE true

// Global variables
uint8_t *image_storage;
uint8_t *file_buffer;
uint8_t *read_buffer;  // Added missing declaration

char readme_content[512] = 
    "osugoi team - if2130\n"
    "13523007 - ranashahira reztaputri\n"
    "13523016 - clarissa nethania tambunan\n"
    "13523043 - najwa kahani fatima\n"
    "13523050 - mayla yaffa ludmilla\n"
    "13523058 - noumisyifa nabila nareswari\n";


void read_blocks(void *ptr, uint32_t logical_block_address, uint8_t block_count) {
    if (ptr == NULL || image_storage == NULL) {
        fprintf(stderr, "Error: NULL pointer in read_blocks\n");
        return;
    }
    
    for (int i = 0; i < block_count; i++) {
        memcpy(
            (uint8_t*) ptr + BLOCK_SIZE * i,
            image_storage + BLOCK_SIZE * (logical_block_address + i),
            BLOCK_SIZE
        );
    }
}

void write_blocks(const void *ptr, uint32_t logical_block_address, uint8_t block_count) {
    if (ptr == NULL || image_storage == NULL) {
        fprintf(stderr, "Error: NULL pointer in write_blocks\n");
        return;
    }
    
    for (int i = 0; i < block_count; i++) {
        memcpy(
            image_storage + BLOCK_SIZE * (logical_block_address + i),
            (uint8_t*) ptr + BLOCK_SIZE * i,
            BLOCK_SIZE
        );
    }
}

int main(int argc, char *argv[]) {
    if (argc < 4) {
        fprintf(stderr, "Usage: %s <file_to_insert> <parent_inode> <storage_image>\n", argv[0]);
        fprintf(stderr, "  file_to_insert: Path to file to insert into filesystem\n");
        fprintf(stderr, "  parent_inode:   Parent directory inode number\n");
        fprintf(stderr, "  storage_image:  Path to EXT2 filesystem image\n");
        exit(EXIT_FAILURE);
    }

    // Allocate memory buffers
    image_storage = malloc(IMAGE_SIZE);
    file_buffer = malloc(IMAGE_SIZE);
    read_buffer = malloc(IMAGE_SIZE);  // Allocate read buffer
    
    if (!image_storage || !file_buffer || !read_buffer) {
        fprintf(stderr, "Error: Failed to allocate memory\n");
        exit(EXIT_FAILURE);
    }

    // Initialize buffers to zero
    memset(image_storage, 0, IMAGE_SIZE);
    memset(file_buffer, 0, IMAGE_SIZE);
    memset(read_buffer, 0, IMAGE_SIZE);

    // Read storage image into memory
    FILE *fptr = fopen(argv[3], "rb");  // Use binary mode
    if (fptr == NULL) {
        fprintf(stderr, "Error: Cannot open storage image '%s'\n", argv[3]);
        free(image_storage);
        free(file_buffer);
        free(read_buffer);
        exit(EXIT_FAILURE);
    }
    
    size_t bytes_read = fread(image_storage, 1, IMAGE_SIZE, fptr);
    fclose(fptr);
    printf("Read %zu bytes from storage image\n", bytes_read);

    // Read target file
    FILE *fptr_target = fopen(argv[1], "rb");  // Use binary mode
    size_t filesize = 0;
    
    if (fptr_target == NULL) {
        printf("Warning: Cannot open target file '%s', creating empty file\n", argv[1]);
        filesize = BLOCK_SIZE;
    } else {
        // Get file size first
        fseek(fptr_target, 0, SEEK_END);
        filesize = ftell(fptr_target);
        fseek(fptr_target, 0, SEEK_SET);  // Reset to beginning
        
        if (filesize > IMAGE_SIZE) {
            fprintf(stderr, "Error: File too large (%zu bytes, max %d bytes)\n", 
                    filesize, IMAGE_SIZE);
            fclose(fptr_target);
            free(image_storage);
            free(file_buffer);
            free(read_buffer);
            exit(EXIT_FAILURE);
        }
        
        size_t read_bytes = fread(file_buffer, 1, filesize, fptr_target);
        fclose(fptr_target);
        
        if (read_bytes != filesize) {
            fprintf(stderr, "Warning: Only read %zu of %zu bytes\n", read_bytes, filesize);
            filesize = read_bytes;
        }
    }

    printf("Target file: %s\n", argv[1]);
    printf("File size: %zu bytes\n", filesize);

    // Initialize EXT2 filesystem
    initialize_filesystem_ext2();

    // Extract filename from path
    char *filename = argv[1];
    // if (filename) {
    //     filename++;  // Skip the '/'
    // } else {
    //     filename = argv[1];  // No path separator found
    // }
    
    size_t filename_len = strlen(filename);
    if (filename_len > MAX_FILENAME_LEN) {
        fprintf(stderr, "Error: Filename too long (%zu chars, max %d)\n", 
                filename_len, MAX_FILENAME_LEN);
        free(image_storage);
        free(file_buffer);
        free(read_buffer);
        exit(EXIT_FAILURE);
    }

    printf("Extracted filename: %s\n", filename);
    printf("Filename length: %zu\n", filename_len);

    // Prepare EXT2 request structure
    struct EXT2DriverRequest request;
    memset(&request, 0, sizeof(request));  // Initialize structure
    
    request.buf = file_buffer;
    request.buffer_size = filesize;
    request.name = filename;
    request.name_len = filename_len;
    request.is_directory = FALSE;
    
    // Parse parent inode number
    if (sscanf(argv[2], "%u", &request.parent_inode) != 1) {
        fprintf(stderr, "Error: Invalid parent inode number '%s'\n", argv[2]);
        free(image_storage);
        free(file_buffer);
        free(read_buffer);
        exit(EXIT_FAILURE);
    }

    // Test read operation first
    struct EXT2DriverRequest reqread = request;
    reqread.buf = read_buffer;
    reqread.buffer_size = IMAGE_SIZE;
    
    printf("Testing read operation...\n");
    int retcode = read(reqread);  // Assuming read() function exists
    if (retcode == 0) {
        printf("File exists, comparing content...\n");
        bool same = TRUE;
        for (uint32_t i = 0; i < filesize && i < reqread.buffer_size; i++) {
            if (read_buffer[i] != file_buffer[i]) {
                printf("Content differs at byte %u\n", i);
                same = FALSE;
                break;
            }
        }
        printf("Content comparison: %s\n", same ? "identical" : "different");
    } else {
        printf("File does not exist or read failed (code: %d)\n", retcode);
    }

    if (!strcmp(filename, "readme")) {
        request.buf = (void*) readme_content;
    }

    // Attempt write operation
    printf("Attempting write operation...\n");
    retcode = write(&request);  // Assuming write() function exists
    
    // Handle file already exists case
    if (retcode == 1) {  // Assuming is_replace is defined (remove ISREPLACE)
        printf("File exists, attempting to replace...\n");
        retcode = delete(request);  // Assuming delete() function exists
        if (retcode == 0) {
            retcode = write(&request);
        } else {
            printf("Failed to delete existing file (code: %d)\n", retcode);
        }
    }

    // Report results
    switch (retcode) {
        case 0:
            printf("Write operation successful\n");
            break;
        case 1:
            printf("Error: File/folder already exists\n");
            break;
        case 2:
            printf("Error: Invalid parent inode number\n");
            break;
        default:
            printf("Error: Unknown error (code: %d)\n", retcode);
            break;
    }

    // Write modified image back to storage
    if (retcode == 0) {
        printf("Saving changes to storage image...\n");
        fptr = fopen(argv[3], "wb");  // Use binary mode
        if (fptr == NULL) {
            fprintf(stderr, "Error: Cannot write to storage image '%s'\n", argv[3]);
        } else {
            size_t written = fwrite(image_storage, 1, IMAGE_SIZE, fptr);
            fclose(fptr);
            printf("Wrote %zu bytes to storage image\n", written);
        }
    }

    // Cleanup
    free(image_storage);
    free(file_buffer);
    free(read_buffer);

    return (retcode == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}