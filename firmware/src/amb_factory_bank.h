/* SPDX-License-Identifier: GPL-3.0-only */
/* Only the fixed, compile-time factory catalogue uses this format. Slot reads
 * and writes keep their existing validation, layout and migration path. */
#include "amb_factory_data.h"
_Static_assert(FACTORY_COUNT==AMB_SCENE_COUNT-AMB_SCENE_LAST_TRAM+2,"Regenerate factory bank");
_Static_assert(__builtin_offsetof(amb_piece_t,layer)==176 && sizeof(amb_layer_t)==306 &&
               __builtin_offsetof(amb_song_record_t,compact)==1440 &&
               sizeof(amb_song_controls_t)==168 && sizeof uta_pending==128,"Check factory layout");

/* A parent only refers to a lower row within the same section. The packer
 * bounds the ancestry and verifies every decoded byte against the C scores. */
static void amb_factory_part(unsigned section,unsigned row,uint8_t *dst)
{
    unsigned depth=0;
    uint16_t chain[FACTORY_DEPTH];
    amb_prefix_reader_t r={0,factory_data};
    do{
        r.bit=factory_offset[section+row];
        unsigned parent=amb_prefix_bits(&r,FACTORY_PARENT_BITS);
        chain[depth++]=r.bit;
        if(!parent)break;
        row=parent-1;
    }while(depth<FACTORY_DEPTH);
    while(depth){
        r.bit=chain[--depth];
        uint8_t *p=dst;
        for(;;){
            unsigned op=amb_prefix_symbol(&r,factory_op);
            if(op==255)break;
            p+=op>>1;
            if(op==254)continue;
            unsigned value=amb_prefix_symbol(&r,factory_value);
            unsigned n=(op&1)?amb_prefix_symbol(&r,factory_op)+2:1;
            do{*p++=(uint8_t)value;}while(--n);
        }
    }
}

static void amb_stage_factory(unsigned scene)
{
    unsigned i=amb_scene_catalog_index(scene);
    amb_load_take=0;amb_load_controls=1;
    uint8_t *dst=(uint8_t *)&amb_pending_song;
    memset(dst,0,sizeof amb_pending+sizeof amb_pending_song.compact);
    memset(uta_pending,0,sizeof uta_pending);
    amb_factory_part(0,i,dst);
    for(unsigned k=0;k<4;k++)
        amb_factory_part(FACTORY_COUNT,4*i+k,(uint8_t *)&amb_pending.layer[k]);
    amb_factory_part(5*FACTORY_COUNT,i,dst+__builtin_offsetof(amb_piece_t,layer_eq));
    amb_factory_part(6*FACTORY_COUNT,i,(uint8_t *)uta_pending);
}
