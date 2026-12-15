// SPDX-License-Identifier: GPL-3.0-only
/* The freestanding implementation must also handle packed settings and tails. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define AMBPLUS 1
#undef memset
#undef memcpy
#undef memcmp
#define memset target_fill
#define memcpy target_copy
#define memcmp target_compare
#include "../firmware/src/libc.c"
#undef memset
#undef memcpy
#undef memcmp

int main(void)
{
    _Alignas(4) unsigned char got[1040], expected[1040];
    const int values[] = {0, 1, 127, 254, 255, 256, -1, -382};
    for (unsigned v = 0; v < sizeof values / sizeof *values; ++v) {
        for (unsigned start = 4; start < 8; ++start) {
            for (unsigned len = 0; len <= 1024; ++len) {
                memset(got, 0xa5, sizeof got);
                memset(expected, 0xa5, sizeof expected);
                memset(expected + start, values[v], len);
                assert(target_fill(got + start, values[v], len) == got + start);
                assert(!memcmp(got, expected, sizeof got));
            }
        }
    }
    puts("Tono aligned fills, unaligned buffers and tails OK");
}
