// SPDX-License-Identifier: GPL-3.0-only
#define AMB_MAIN unused_amb_main
#include "amb_native_test.c"

/* Every sign including the field wrap and the short crossfade loop must
 * decode exactly as in the original per-sample reader. */
int main(void)
{
    amb_init();
    for (unsigned i=0; i<WET_FRAMES; ++i) {
        unsigned group=i>>8, bit=1u<<((i>>3)&31);
        unsigned mask=wet_literal_mask[group];
        unsigned pos=wet_offset[group]+__builtin_popcount(mask&(bit-1));
        int positive=mask&bit ? (wet_literal[pos]>>(i&7))&1 : !!(wet_full_mask[group]&bit);
        int level=wet_level[i>>7]*WET_UNIT;
        assert(rain_detail(i)==(positive?level:-level));
    }
    puts("Wet field cache matches the original frame by frame");
    return 0;
}
