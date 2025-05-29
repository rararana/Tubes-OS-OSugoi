#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include "string.h"

void* memset(void *s, int c, size_t n) {
    uint8_t *buf = (uint8_t*) s;
    for (size_t i = 0; i < n; i++)
        buf[i] = (uint8_t) c;
    return s;
}

void* memcpy(void* restrict dest, const void* restrict src, size_t n) {
    uint8_t *dstbuf       = (uint8_t*) dest;
    const uint8_t *srcbuf = (const uint8_t*) src;
    for (size_t i = 0; i < n; i++)
        dstbuf[i] = srcbuf[i];
    return dstbuf;
}

int memcmp(const void *s1, const void *s2, size_t n) {
    const uint8_t *buf1 = (const uint8_t*) s1;
    const uint8_t *buf2 = (const uint8_t*) s2;
    for (size_t i = 0; i < n; i++) {
        if (buf1[i] < buf2[i])
            return -1;
        else if (buf1[i] > buf2[i])
            return 1;
    }

    return 0;
}

void *memmove(void *dest, const void *src, size_t n) {
    uint8_t *dstbuf       = (uint8_t*) dest;
    const uint8_t *srcbuf = (const uint8_t*) src;
    if (dstbuf < srcbuf) {
        for (size_t i = 0; i < n; i++)
            dstbuf[i]   = srcbuf[i];
    } else {
        for (size_t i = n; i != 0; i--)
            dstbuf[i-1] = srcbuf[i-1];
    }

    return dest;
}

char *strncpy(char *dest, const char *src, size_t n) {
    size_t i;

    for (i = 0; i < n && src[i] != '\0'; i++) {
        dest[i] = src[i];
    }
    for ( ; i < n; i++) {
        dest[i] = '\0';
    }

    return dest;
}

size_t strlen(const char *str) {
    const char *s;
    for (s = str; *s; ++s);
    return (s - str);
}

// Fungsi pembantu untuk mengkonversi integer ke string (itoa sederhana)
// str: buffer untuk menyimpan string hasil konversi
// value: integer yang akan dikonversi
// base: basis bilangan (misalnya 10 untuk desimal, 16 untuk heksadesimal)
// (Implementasi itoa ini hanya untuk basis 10 dan menangani negatif)
char* itoa_simple(int value, char* str, int base) {
    char* ptr = str;
    char* ptr1 = str;
    char tmp_char;
    int tmp_value;

    if (base < 2 || base > 36) { // Basis yang tidak didukung
        *str = '\0';
        return str;
    }

    if (value == 0) {
        *ptr++ = '0';
        *ptr = '\0';
        return str;
    }

    bool is_negative = false;
    if (value < 0 && base == 10) {
        is_negative = true;
        value = -value;
    }

    do {
        tmp_value = value;
        value /= base;
        *ptr++ = "zyxwvutsrqponmlkjihgfedcba9876543210123456789abcdefghijklmnopqrstuvwxyz"[15 + (tmp_value - value * base)];
    } while (value);

    if (is_negative) {
        *ptr++ = '-';
    }

    *ptr-- = '\0'; // Null terminator

    // Balikkan string
    while (ptr1 < ptr) {
        tmp_char = *ptr;
        *ptr-- = *ptr1;
        *ptr1++ = tmp_char;
    }
    return str;
}

/**
 * @brief Writes formatted data to a string.
 *
 * @param str    Pointer to a buffer where the resulting C-string is stored.
 * The buffer should be large enough to contain the resulting string.
 * @param format C string that contains the text to be written to the buffer.
 * It can optionally contain embedded format specifiers.
 * @param ...    (ellipsis) Depending on the format string, the function may expect
 * a sequence of additional arguments, each containing a value to be
 * formatted and inserted in the resulting string.
 * @return int   On success, the total number of characters written excluding
 * the null-character appended at the end of the string.
 * On failure, a negative number is returned. (Implementasi ini mengembalikan panjang)
 *
 * @note Implementasi sederhana ini hanya mendukung:
 * %s - string
 * %d - integer desimal
 * %% - karakter '%'
 */
int sprintf(char *str, const char *format, ...) {
    va_list args;
    va_start(args, format);

    char *str_ptr = str;
    const char *fmt_ptr = format;
    char temp_buf[12]; // Buffer sementara untuk konversi integer

    while (*fmt_ptr) {
        if (*fmt_ptr == '%') {
            fmt_ptr++; // Lewati '%'
            switch (*fmt_ptr) {
                case 's': {
                    char *s_arg = va_arg(args, char *);
                    if (s_arg == NULL) {
                        s_arg = "(null)";
                    }
                    while (*s_arg) {
                        *str_ptr++ = *s_arg++;
                    }
                    break;
                }
                case 'd': {
                    int i_arg = va_arg(args, int);
                    itoa_simple(i_arg, temp_buf, 10);
                    char *t = temp_buf;
                    while (*t) {
                        *str_ptr++ = *t++;
                    }
                    break;
                }
                case '%': {
                    *str_ptr++ = '%';
                    break;
                }
                default:
                    // Karakter format tidak didukung, salin saja
                    *str_ptr++ = '%';
                    *str_ptr++ = *fmt_ptr;
                    break;
            }
        } else {
            *str_ptr++ = *fmt_ptr;
        }
        fmt_ptr++;
    }

    *str_ptr = '\0'; // Null terminator
    va_end(args);

    return (int)(str_ptr - str); // Mengembalikan jumlah karakter yang ditulis (tidak termasuk null)
}

char *strcpy(char *dest, const char *src) {
    char *original_dest = dest;

    while ((*dest++ = *src++) != '\0') {
    }

    return original_dest;
}

int strcmp(const char *s1, const char *s2) {
    while (*s1 != '\0' && *s2 != '\0' && *s1 == *s2) {
        s1++; // Pindah ke karakter berikutnya di s1
        s2++; // Pindah ke karakter berikutnya di s2
    }

    return *(const unsigned char *)s1 - *(const unsigned char *)s2;
}

// Find last occurrence of character in string
char *strrchr(const char *str, int c) {
    char *last_occurrence = NULL;
    char ch = (char)c;
    
    if (str == NULL) {
        return NULL;
    }
    
    // Iterate through the entire string
    while (*str != '\0') {
        if (*str == ch) {
            last_occurrence = (char *)str;
        }
        str++;
    }
    
    // Check if we're looking for the null terminator
    if (ch == '\0') {
        return (char *)str;
    }
    
    return last_occurrence;
}

// Static variable to maintain state between strtok calls
static char *strtok_next = NULL;

// Tokenize string with delimiter
char *strtok(char *str, const char *delim) {
    char *token_start;
    char *current;
    
    if (str == NULL && delim == NULL) {
        return NULL;
    }
    
    // If str is provided, start fresh; otherwise continue from last position
    if (str != NULL) {
        strtok_next = str;
    } else {
        str = strtok_next;
    }
    
    // If no string to process, return NULL
    if (str == NULL || *str == '\0') {
        return NULL;
    }
    
    // Skip leading delimiters
    current = str;
    while (*current != '\0' && is_delimiter(*current, delim)) {
        current++;
    }
    
    // If we've reached end of string, no more tokens
    if (*current == '\0') {
        strtok_next = NULL;
        return NULL;
    }
    
    // Mark start of token
    token_start = current;
    
    // Find end of token (next delimiter or end of string)
    while (*current != '\0' && !is_delimiter(*current, delim)) {
        current++;
    }
    
    // If we found a delimiter, replace it with null terminator
    if (*current != '\0') {
        *current = '\0';
        strtok_next = current + 1;
    } else {
        // Reached end of string
        strtok_next = NULL;
    }
    
    return token_start;
}

// Helper function to check if character is in delimiter string
bool is_delimiter(char c, const char *delim) {
    if (delim == NULL) {
        return false;
    }
    
    while (*delim != '\0') {
        if (c == *delim) {
            return true;
        }
        delim++;
    }
    return false;
}

// Compare first n characters of two strings
int strncmp(const char *str1, const char *str2, size_t n) {
    if (str1 == NULL || str2 == NULL) {
        return (str1 == str2) ? 0 : (str1 == NULL ? -1 : 1);
    }
    
    for (size_t i = 0; i < n; i++) {
        if (str1[i] != str2[i]) {
            return (unsigned char)str1[i] - (unsigned char)str2[i];
        }
        if (str1[i] == '\0') {
            // Both strings ended at the same position within n characters
            return 0;
        }
    }
    
    // First n characters are identical
    return 0;
}
// (if you prefer not to modify the original string)
char *strtok_safe(char *str, const char *delim, char **saveptr) {
    char *token_start;
    char *current;
    
    if (delim == NULL) {
        return NULL;
    }
    
    // If str is provided, start fresh; otherwise continue from saveptr
    if (str != NULL) {
        current = str;
    } else {
        current = *saveptr;
    }
    
    // If no string to process, return NULL
    if (current == NULL || *current == '\0') {
        return NULL;
    }
    
    // Skip leading delimiters
    while (*current != '\0' && is_delimiter(*current, delim)) {
        current++;
    }
    
    // If we've reached end of string, no more tokens
    if (*current == '\0') {
        *saveptr = NULL;
        return NULL;
    }
    
    // Mark start of token
    token_start = current;
    
    // Find end of token (next delimiter or end of string)
    while (*current != '\0' && !is_delimiter(*current, delim)) {
        current++;
    }
    
    // If we found a delimiter, replace it with null terminator
    if (*current != '\0') {
        *current = '\0';
        *saveptr = current + 1;
    } else {
        // Reached end of string
        *saveptr = NULL;
    }
    
    return token_start;
}

// Concatenate source string to destination string
char *strcat(char *dest, const char *src) {
    char *original_dest = dest;
    
    if (dest == NULL || src == NULL) {
        return dest;
    }
    
    // Find the end of the destination string
    while (*dest != '\0') {
        dest++;
    }
    
    // Copy source string to the end of destination
    while (*src != '\0') {
        *dest = *src;
        dest++;
        src++;
    }
    
    // Add null terminator
    *dest = '\0';
    
    return original_dest;
}

// Concatenate at most n characters from source to destination
char *strncat(char *dest, const char *src, size_t n) {
    char *original_dest = dest;
    size_t i;
    
    if (dest == NULL || src == NULL) {
        return dest;
    }
    
    // Find the end of the destination string
    while (*dest != '\0') {
        dest++;
    }
    
    // Copy at most n characters from source
    for (i = 0; i < n && src[i] != '\0'; i++) {
        dest[i] = src[i];
    }
    
    // Always null-terminate
    dest[i] = '\0';
    
    return original_dest;
}

char *strchr(const char *s, int c) {
    char char_to_find = (char)c;

    while (*s != '\0') {
        if (*s == char_to_find) {
            return (char *)s;
        }
        s++;
    }

    if (char_to_find == '\0') {
        return (char *)s; 
    }

    return NULL;
}

void reverse(char s[]) {
    int i, j;
    char c;
    int len = strlen(s); // Pastikan strlen sudah ada di string.c atau diinclude dari header lain
    for (i = 0, j = len - 1; i < j; i++, j--) {
        c = s[i];
        s[i] = s[j];
        s[j] = c;
    }
}

void simple_itoa(uint32_t n, char s[]) {
    uint32_t i = 0;
    if (n == 0) {
        s[i++] = '0';
        s[i] = '\0';
        return;
    }
    while (n != 0) {
        s[i++] = (n % 10) + '0';
        n = n / 10;
    }
    s[i] = '\0';
    reverse(s);
}

uint32_t simple_atoi(char *str) {
    uint32_t res = 0;
    int i = 0;
    while (str[i] != '\0') {
        if (str[i] >= '0' && str[i] <= '9') {
            res = res * 10 + str[i] - '0';
        } else {
            break; 
        }
        i++;
    }
    return res;
}