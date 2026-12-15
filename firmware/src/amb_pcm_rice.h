/* SPDX-License-Identifier: GPL-3.0-only
 * Seekable lossless storage of factory acoustic PCM. A block is independent,
 * with a period predictor and eight local residual classes.
 * Decode forward only as far as needed. Caching the decoded prefix also serves
 * reverse notes, adjacent samples for interpolation and overlapping loop tails. */
#include "amb_pcm_rice_data.h"

typedef struct {
    unsigned key, fill, bit, mode, lag, fraction;
    int error;
    const uint8_t *bits;
    uint32_t widths;
} amb_pcm_block_t;

typedef struct {
    amb_pcm_block_t block[4];
    uint8_t order[4];
} amb_pcm_cache_t;

#if AMBPLUS
static amb_pcm_cache_t amb_pcm_cache[NTRK] __attribute__((section(".pool")));
#else
static amb_pcm_cache_t amb_pcm_cache[NTRK];
#endif

static void amb_pcm_invalidate(unsigned track)
{
    amb_pcm_cache_t *c=&amb_pcm_cache[track];
    for(unsigned i=0;i<4;i++){ c->block[i].key=0;c->order[i]=(uint8_t)i; }
}

static unsigned amb_rice_code(unsigned track, unsigned source, const uint8_t *data,
                              const uint8_t *offsets, unsigned period, unsigned at)
{
    amb_pcm_cache_t *cache=&amb_pcm_cache[track];
    unsigned id=at>>8, index=at&255, key=1+(id<<3)+source, slot=cache->order[0];
    amb_pcm_block_t *b=&cache->block[slot];
    if(b->key!=key){
        unsigned pos=1;
        while(pos<4 && cache->block[cache->order[pos]].key!=key)pos++;
        if(pos==4)pos=3;
        slot=cache->order[pos];
        for(unsigned i=pos;i;i--)cache->order[i]=cache->order[i-1];
        cache->order[0]=(uint8_t)slot;
        b=&cache->block[slot];
        if(b->key!=key){
            /* Only a cache miss seeks. Seven byte additions at most locate a
             * block. All predictor data and decoded samples are unchanged. */
            const uint8_t *index_group=offsets+(id>>3)*9;
            unsigned offset=index_group[0]|((unsigned)index_group[1]<<8);
            for(unsigned i=0;i<(id&7);i++)offset+=index_group[2+i];
            const uint8_t *block=data+offset;
            const uint8_t *header=amb_rice_headers+3u*block[0];
            b->key=key;
            b->fill=b->bit=b->error=0;
            b->mode=header[0];
            b->lag=b->mode>=2?period+((b->mode-2)>>3)-2:period-1;
            b->fraction=((b->mode-2)>>1)&3;
            b->widths=(uint32_t)header[1]|((uint32_t)header[2]<<8)|
                      ((uint32_t)amb_rice_upper[block[1]]<<16);
            b->bits=block+2;
        }
    }
    uint8_t *value=voice_bank[track].acoustic[slot];
    /* Decode a small run at once so the flash reader, predictor and prefix table
     * stay in registers. The sample array is the prediction history. */
    unsigned i=b->fill;
    if(i<=index){
        unsigned bit=b->bit, mode=b->mode, lag=b->lag, fraction=b->fraction;
        int error=b->error;
        unsigned end=(index|7u)+1;
        int prev=i?value[i-1]:128, prev2=i>=2?value[i-2]:128;
        while(i<end){
            unsigned lead=i<=lag;
            unsigned group=i<64?!lead:i>>5;
            unsigned width=(b->widths>>(4*group))&15u;
            unsigned next=group?(group+1)*32:lag+1;
            unsigned limit=next<end?next:end;
            const uint8_t *contexts=amb_pcm_context+32*width+lead;
            do {
                int slope=prev-prev2;
                unsigned amplitude=(unsigned)__builtin_abs(prev-128)>>5;
                unsigned change=(unsigned)__builtin_abs(slope)>>3;
                unsigned book=contexts[8*(amplitude>3?3:amplitude)+2*(change>3?3:change)];
                const uint8_t *p=b->bits+(bit>>3);
                unsigned bits=p[0]|((unsigned)p[1]<<8)|((unsigned)p[2]<<16)|((unsigned)p[3]<<24);
                bits>>=bit&7;
                unsigned entry=amb_pcm_root[16*book+(bits&15)], width_bits=4;
                while(entry<128){
                    bit+=width_bits;bits>>=width_bits;
                    entry=amb_pcm_suffix[4*entry+(bits&3)];
                    width_bits=2;
                }
                unsigned used=1+((entry>>4)&7), symbol=entry&15;
                unsigned extra=symbol>=4?(symbol>>1)-1:0;
                unsigned magnitude=((symbol-2*extra)<<extra)|((bits>>used)&((1u<<extra)-1));
                bit+=used+extra;
                int diff=(int)(magnitude>>1)^-(int)(magnitude&1);
                if(i>=2 && slope<0)diff=-diff;
                int pred=prev, ref=0;
                if(mode>=2 && !lead){
                    ref=value[i-lag];
                    ref+=((value[i-lag-1]-ref)*(int)fraction+2)>>2;
                    pred=ref+((mode&1)?error:0);
                }else if(mode==1 && i>=2)pred+=slope;
                prev2=prev;
                value[i++]=(uint8_t)(pred+diff);
                prev=value[i-1];
                if(!lead)error=prev-ref;
            }while(i<limit);
        }
        b->bit=bit;b->fill=i;b->error=error;
    }
    return value[index];
}
