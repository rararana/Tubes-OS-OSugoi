#ifndef _SYSCALLCOMMAND_H
#define _SYSCALLCOMMAND_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

typedef struct {
    int32_t row;
    int32_t col;
} CursorPosition;

typedef struct {
    uint32_t count;
    uint32_t text_color;
} PutsAttribute;

/**
 * write to screen (puts) function.
 * 
 * `eax: 5`
 * 
 * @var eax6
 * @param ebx `buffer`      pointer to char buffer
 * @param ecx `text_color`  text color
 * @return uint8_t      return code
 */
int8_t syscall_putchar(char* buffer, uint32_t text_color, CursorPosition* cursor_position);

/**
 * write to screen (puts) function.
 * 
 * `eax: 6`
 * 
 * @var eax6
 * @param ebx `buffer`      pointer to buffer
 * @param ecx `count`       char count
 * @param edx `text_color`  text color
 * @return uint8_t      return code
 */
int8_t syscall_puts(char* buffer, PutsAttribute* p, CursorPosition* cursor_position);

#endif