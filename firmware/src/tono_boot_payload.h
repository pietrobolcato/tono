/* SPDX-License-Identifier: GPL-3.0-only */
/* Inverse of tools/boot_payload.py. Only called while both cores' audio
 * and DMA are stopped. The initialized RAM is identical to the ELF. */
static unsigned boot_read16(const uint8_t *p)
{
    return p[0] | ((unsigned)p[1] << 8);
}

static int boot_lz_length(const uint8_t **cursor, const uint8_t *end, unsigned *n)
{
    unsigned extra;
    if (*n == 15) {
        do {
            if (*cursor == end) return 0;
            extra = *(*cursor)++;
            *n += extra;
        } while (extra == 255);
    }
    return 1;
}

static int boot_expand_lz(const uint8_t *src, const uint8_t *end, uint8_t *out, uint8_t *limit)
{
    uint8_t *start = out;
    while (src < end) {
        unsigned token = *src++, literals = token >> 4, match = token & 15;
        if (!boot_lz_length(&src, end, &literals) || literals > (unsigned)(end - src)
            || literals > (unsigned)(limit - out)) return 0;
        while (literals--) *out++ = *src++;
        if (src == end) return out == limit;
        if (end - src < 2) return 0;
        unsigned distance = boot_read16(src);
        src += 2;
        if (!distance || distance > (unsigned)(out - start)
            || !boot_lz_length(&src, end, &match) || match + 4 > (unsigned)(limit - out)) return 0;
        for (match += 4; match; match--, out++) *out = *(out - distance);
    }
    return 0;
}

static int boot_expand_ram(const uint8_t *packed, const uint8_t *flash_end,
                           uint8_t *work, unsigned capacity, uint8_t *code, uint8_t *code_end,
                           uint8_t *data, uint8_t *data_end)
{
    if (flash_end - packed < 7) return 0;
    unsigned code_size = boot_read16(packed), total = code_size + boot_read16(packed + 2);
    unsigned bytes = boot_read16(packed + 4), depth = packed[6], symbols = 0;
    const uint8_t *counts = packed + 7;
    if (depth == 0 || depth > 16 || total > capacity || flash_end - counts < (int)(2 * depth)) return 0;
    for (unsigned i = 0; i < depth; i++) symbols += boot_read16(counts + 2*i);
    const uint8_t *order = counts + 2*depth;
    if (!symbols || symbols > 256 || (unsigned)(flash_end - order) < symbols + bytes) return 0;
    const uint8_t *bits = order + symbols, *end = bits + bytes;
    unsigned bit = 0;
    for (unsigned i = 0; i < total; i++) {
        unsigned index = 0, offset = 0;
        for (unsigned n = 0;; n++) {
            if (n == depth || bits == end) return 0;
            offset = (offset << 1) | ((*bits >> (7 - bit)) & 1);
            if (++bit == 8) { bit = 0; bits++; }
            unsigned count = boot_read16(counts + 2*n);
            if (offset < count) {
                work[i] = order[index + offset];
                break;
            }
            offset -= count;
            index += count;
        }
    }
    return boot_expand_lz(work, work + code_size, code, code_end)
        && boot_expand_lz(work + code_size, work + total, data, data_end);
}
