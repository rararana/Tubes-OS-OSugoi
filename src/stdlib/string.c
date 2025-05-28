#include <stdint.h>
#include <stddef.h>
#include "../stdlib/string.h"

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
static char* itoa_simple(int value, char* str, int base) {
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