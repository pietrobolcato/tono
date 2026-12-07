/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#define NTRK 1
static struct {uint8_t acoustic[4][256];} voice_bank[NTRK];
#include "../firmware/src/amb_pcm_rice.h"

/* Expected FNV-1a values over the original companded PCM from
 * tools/amb_pcm_octets.py assets(include_piano=True), before Rice encoding. */
static void verify(const uint8_t *data,const uint8_t *offsets,unsigned source,
                   unsigned period,unsigned length,uint64_t expected)
{
    uint64_t hash=UINT64_C(14695981039346656037);
    static uint8_t original[40000];
    assert(length<=sizeof original);
    amb_pcm_invalidate(0);
    for(unsigned i=0;i<length;i++){
        original[i]=amb_rice_code(0,source,data,offsets,period,i);
        hash=(hash^original[i])*UINT64_C(1099511628211);
    }
    assert(hash==expected);
    amb_pcm_invalidate(0);
    for(unsigned i=length;i-->0;)
        assert(amb_rice_code(0,source,data,offsets,period,i)==original[i]);
    unsigned seed=7;
    for(unsigned i=0;i<4096;i++){
        seed=1664525u*seed+1013904223u;
        unsigned at=seed%length;
        assert(amb_rice_code(0,source,data,offsets,period,at)==original[at]);
    }
}
#define CHECK(name,id,p,n,h) verify(amb_rice_##name,amb_rice_##name##_offsets,id,p,n,h)
int main(void)
{
    CHECK(violin,0,38,26928,UINT64_C(0xcf46a881db501b29));
    CHECK(tenor,1,19,27428,UINT64_C(0xd0c1beaf6da654ee));
    CHECK(cello,2,46,39970,UINT64_C(0x228783e1c0c8910f));
    CHECK(flute,3,19,22372,UINT64_C(0x1eddec2ffd16aa7c));
    CHECK(piano,4,23,34192,UINT64_C(0xcb983a20d70cc488));
    puts("All five acoustic recordings match their original PCM");
    return 0;
}
