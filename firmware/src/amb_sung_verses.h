/* SPDX-License-Identifier: GPL-3.0-only */
/* A stanza stays in one place. Each line has two openings and two
 * grammatically compatible endings, in ordinary Spanish or Japanese romaji. */
enum { UTA_TEXT, UTA_SONG1, UTA_SONG2, UTA_DRIFT, UTA_FORMS };
static volatile uint8_t uta_hold[NTRK] __attribute__((section(".pool")));

/* Stored selections 0..3 retain their original meaning. Bit 2 selects
 * words from the other language, independently of voice pronunciation. */
static unsigned uta_text_lang(unsigned voice, unsigned selection)
{
    return selection & 4u ? voice ^ (LG_ES ^ LG_JA) : voice;
}
static unsigned uta_program(unsigned voice, unsigned selection)
{
    return selection && voice == LG_JA ? selection ^ 4u : selection;
}
static uint32_t uta_seed[NTRK] __attribute__((section(".pool")));

/* Both audio and the reader address the same line, without consuming RNG. */
static __attribute__((noinline)) unsigned uta_line_at(unsigned track, unsigned lang,
                                    unsigned form, unsigned number, char line[32])
{
    unsigned index = number & 3u, stanza = number >> 2, scene, choices;
    if (form == UTA_DRIFT) {
        uint32_t seed = uta_seed[track] + (stanza / 768u) * 0x9e3779b9u;
        scene = (seed % 3u + stanza) % 3u;
        /* An odd multiplier and a reversible byte shuffle use all 256
         * arrangements of a scene before revisiting one. */
        choices = (uint8_t)((stanza / 3u) * 157u + (seed >> 8) + scene * 89u);
        choices ^= choices >> 4;
        choices = (uint8_t)(choices * 173u);
    } else {
        /* Two authored eight-line songs, with a fixed turn into verse two. */
        scene = form == UTA_SONG1 ? stanza % 2u : 2u - stanza % 2u;
        choices = (form == UTA_SONG1 ? 0x6c39u : 0xb4d2u) >> ((stanza & 1u) * 8u);
    }
    unsigned pos = UTA_VERSE_START[(lang == LG_JA) * 12u + scene * 4u + index];
    unsigned length = 0;
    choices >>= index * 2u;
    for (unsigned i = 0; i < 4; i++) {
        int take = (i & 1u) == ((choices >> (i >> 1)) & 1u);
        if (i == 2) line[length++] = ' ';
        for (;;) {
            unsigned byte = pos >> 3;
            unsigned pair = UTA_VERSE_DATA[byte] | (UTA_VERSE_DATA[byte + 1] << 8);
            unsigned c = (pair >> (pos & 7u)) & 31u;
            pos += 5;
            if (c == 27) break;
            if (take) line[length++] = c == 26 ? ' ' : (char)('a' + c);
        }
    }
    line[length] = 0;
    return scene;
}
