/* SPDX-License-Identifier: GPL-3.0-only */
/* AMBO motion bank. All oscillators follow the voice's pitch clock. The
 * slow envelope keys describe synthesized motion; they contain no PCM. */
typedef struct {
    uint32_t ratio_packed, phase, beat, delta_flags;
    uint16_t vib, attack;
} ambo_mode_t;
typedef struct {
    const ambo_mode_t *mode;
    const uint8_t *pitch_low;
    const uint8_t *gain;
    const int8_t *gain_residue;
    const uint8_t *motion;
    const int8_t *motion_off;
    const uint8_t *factors;
    const int8_t *weights;
    const uint16_t *means;
    const uint8_t *chord;
    unsigned step;
    uint8_t count, axes, block, gain_stride;
} ambo_model_t;
#include "amb_hybrid_data.h"

/* Exact random access to the variable-length gain rows. The bank compiler
 * fits a constant stride and stores the signed residual for every row. */
static const uint8_t *ambo_gain_record(const ambo_model_t *model,unsigned k)
{
    int offset=(int)(k*model->gain_stride)+model->gain_residue[k];
    return model->gain+offset;
}

static void ambo_gains(const uint8_t *data,int16_t w[20])
{
    const uint8_t *bits=data+3;
    unsigned pos=0;
    for(unsigned g=0;g<5;g++){
        unsigned width=(data[g>>1]>>((g&1u)*4))&15;
        unsigned mask=(1u<<width)-1;
        for(unsigned j=0;j<4;j++,pos+=width){
            const uint8_t *at=bits+(pos>>3);
            unsigned word=at[0]|((unsigned)at[1]<<8)|((unsigned)at[2]<<16);
            unsigned u=(word>>(pos&7))&mask;
            w[4*g+j]=(int)(u>>1)^-(int)(u&1);
        }
    }
}

/* Supporting notes share these 20 oscillators with the lead. Unpack four
 * rows per block before dispatch; both audio cores then read the same cache.
 * Release voices from a previous patch may still read their own flash data. */
typedef struct {
    int16_t gains[20][20];
    uint8_t lookup[64], ready, preset_key;
} ambo_cache_t;
static ambo_cache_t ambo_even[2];
static ambo_cache_t ambo_odd[2] __attribute__((section(".pool")));

static ambo_cache_t *ambo_cache_for(track_t *t)
{
    unsigned part=(unsigned)(t-trk);
    return part>=4?0:(part&1)?&ambo_odd[part/2]:&ambo_even[part/2];
}

static void ambo_prepare_cache(track_t *t)
{
    unsigned preset=t->preset;
    if(preset>=NELEM(ambo_models))return;
    ambo_cache_t *cache=ambo_cache_for(t);
    if(!cache)return;
    if(cache->preset_key!=preset+1){
        memset(cache->lookup,0,sizeof cache->lookup);
        cache->ready=0;
        cache->preset_key=preset+1;
    }
    const ambo_model_t *model=&ambo_models[preset];
    for(unsigned n=0;n<4 && cache->ready<20;n++){
        unsigned i=cache->ready++,k=model->chord[i];
        ambo_gains(ambo_gain_record(model,k),cache->gains[i]);
        cache->lookup[k]=(uint8_t)(i+1);
    }
}

/* A wide lead can play on any layer. Prepare its entire gain table while
 * both cores are idle between mix jobs. Split the storage between RAM banks.
 * Other parts playing the same model share these read-only coefficients. */
static int16_t ambo_lead_low[32][20];
static int16_t ambo_lead_high[32][20] __attribute__((section(".pool")));
static uint8_t ambo_lead_key,ambo_lead_ready,ambo_thin_mix;

static int16_t *ambo_lead_row(unsigned k)
{return k<32?ambo_lead_low[k]:ambo_lead_high[k-32];}

static __attribute__((noinline)) void ambo_prepare_lead(void)
{
    unsigned key=0, idle=0, voices=0;
    for(unsigned k=0;k<NPART;k++){
        const track_t *t=&trk[k];
        if(t->engine!=ENGI_AMBO || t->preset>=NELEM(ambo_models)){
            for(unsigned i=0;i<NVOICE;i++)if(t->v[i].active){voices++;break;}
            continue;
        }
        if(!idle)idle=t->preset+1;
        for(unsigned i=0;i<NVOICE;i++){
            const voice_t *v=&t->v[i];
            if(!v->active)continue;
            voices++;
            if(!key && !v->s[7] && (unsigned)v->s[3]<NELEM(ambo_models))key=(unsigned)v->s[3]+1;
        }
    }
    /* Latch the lighter ensemble for this chord; avoid pumping as the meter
     * crosses its threshold. A solitary lead always regains its full spectrum. */
    if(voices<2)ambo_thin_mix=0;
    else if(load_tight)ambo_thin_mix=1;
    if(!key)key=idle;
    if(!key)return;
    if(key!=ambo_lead_key){ambo_lead_key=key;ambo_lead_ready=0;}
    const ambo_model_t *model=&ambo_models[key-1];
    for(unsigned n=0;n<4 && ambo_lead_ready<model->count;n++){
        unsigned k=ambo_lead_ready++;
        ambo_gains(ambo_gain_record(model,k),ambo_lead_row(k));
    }
}

static int pris_exp(unsigned q12)
{
    /* exp(-x), with x in Q12. Four squarings keep the per-note calculation
     * bounded and avoid a floating-point exponential in the callback. */
    if(q12>=8*4096)return 0;
    int v=(int)((32768u*65536u)/(65536u+q12));
    v=mulq15(v,v); v=mulq15(v,v);
    v=mulq15(v,v); v=mulq15(v,v);
    return v;
}

/* Each octave grid accumulates once per carrier. Upsample each grid just
 * once after all partials have been added. */
static const unsigned pris_grid_offset[]={0,CTL+1,CTL+CTL/2+2,CTL+CTL/2+CTL/4+3};
enum {PRIS_GRID_SIZE=CTL+CTL/2+CTL/4+CTL/8+4};

typedef struct {int32_t mid,side;} pris_pair_t;

/* Keep gains in registers for the whole grid. Both quadratures come from
 * the original SINE table and retain its exact signed 16-bit values. */
static __attribute__((noinline)) void pris_carrier(pris_pair_t *buffer,unsigned n,uint32_t phase,uint32_t inc,
        int mid_s,int mid_c,int side_s,int side_c)
{
    unsigned grid=(n&7u)?0:inc<0x03200000u?3:inc<0x06400000u?2:inc<0x0c800000u?1:0;
    buffer+=pris_grid_offset[grid];
    inc<<=grid;
    /* Only coarser grids need their endpoint for interpolation. */
    unsigned samples=(n>>grid)+(grid!=0);
    do {
        const int16_t *wave=SINE+(phase>>22);
        int s=wave[0],c=wave[256];
        buffer->mid+=(s*mid_s+c*mid_c)>>14;
        buffer->side+=(s*side_s+c*side_c)>>14;
        ++buffer;
        phase+=inc;
    } while(--samples);
}
static void pris_upsample(pris_pair_t *data,unsigned n)
{
    for(unsigned grid=3;grid;--grid){
        const pris_pair_t *coarse=data+pris_grid_offset[grid];
        pris_pair_t *fine=data+pris_grid_offset[grid-1];
        for(unsigned j=0;j<(n>>grid);j++){
            fine[2*j].mid+=coarse[j].mid;
            fine[2*j].side+=coarse[j].side;
            fine[2*j+1].mid+=(coarse[j].mid+coarse[j+1].mid)>>1;
            fine[2*j+1].side+=(coarse[j].side+coarse[j+1].side)>>1;
        }
        fine[n>>(grid-1)].mid+=coarse[n>>grid].mid;
        fine[n>>(grid-1)].side+=coarse[n>>grid].side;
    }
}
static unsigned ambo_motion_at(const ambo_model_t *model, unsigned block)
{
    const int8_t *index = model->motion_off;
    return (int)block * index[0] + index[1 + block];
}

/* Walk forward from the row already decoded for interpolation. For a new
 * note, reverse motion or a seek, restart at the block keyframe. */
static __attribute__((noinline)) void pris_read_rows(const ambo_model_t *model,unsigned frame,ambo_voice_controls_t *state,int cold)
{
    unsigned shift=model->block==4?2:4, bytes=model->axes/2;
    const uint8_t *src=model->motion+ambo_motion_at(model,frame>>shift);
    unsigned pos=frame&(model->block-1u),bit=0;
    uint8_t (*rows)[8]=state->pris.rows;
    unsigned first=0;
    if(!cold && pos && frame==(unsigned)state->pris.frame+1u){
        first=pos;
        bit=state->pris.next_bit;
    }else memcpy(rows[1],src,bytes);
    state->pris.frame=(uint16_t)frame;
    src+=bytes;
    for(unsigned step=first;step<=pos;step++){
        if(step==pos){
            memcpy(rows[0],rows[1],bytes);
            if(frame==30u*model->axes)return;
            if(pos+1==model->block){memcpy(rows[1],model->motion+ambo_motion_at(model,(frame+1)>>shift),bytes);return;}
        }
        for(unsigned d=0;d<model->axes;d++){
            unsigned byte=bit>>3;
            unsigned w=(src[byte]|((unsigned)src[byte+1]<<8))>>(bit&7);
            if(!(w&1)){bit++;continue;}
            unsigned shift=(d&1)*4;
            unsigned old=rows[1][d>>1],v;
            if((w&3)==3){v=(w>>2)&15;bit+=6;}
            else{v=((old>>shift)&15)+((w&4)?-1:1);bit+=3;}
            rows[1][d>>1]=(old&~(15u<<shift))|(v<<shift);
        }
    }
    state->pris.next_bit=(uint16_t)bit;
}

/* Q36 reciprocal gives exact truncation by 225 for the bounded spectral
 * gain products here (|x| < 190 million). Avoid a divide per coefficient. */
static inline int pris_scale_gain(int32_t x)
{
    return (int)(((int64_t)x * 305419897) >> 36) + (x < 0);
}

static __attribute__((noinline)) void pris_finish(voice_t *v,const vmod_t *m,uint64_t clock,
        uint32_t elapsed,pris_pair_t *grid,int32_t *out,int32_t *spatial,unsigned n,int add,int air)
{
    if(!(n&7u))pris_upsample(grid,n);
    uint32_t rng=(uint32_t)v->s[0];int low=v->s[1],slow=v->s[2];
    int noise=air*15;
    if(elapsed<FS)noise=mulq15(noise,32768-pris_exp(elapsed*8u/43u));
    /* The layer ADSR owns the release for tonal components and air alike. */
    for(unsigned i=0;i<n;i++){
        rng=rng*1664525u+1013904223u;
        low+=(((int)(rng>>16)-32768-low)*28)>>8;
        slow+=(low-slow)>>4;
        int amp=amp_at(m,i);
        int mid=mulq15(mulq15(grid[i].mid+((low-slow)*noise>>13),amp),VOICE_FS);
        int side=mulq15(mulq15(grid[i].side,amp),VOICE_FS);
        out[i]=(add?out[i]:0)+mid;
        spatial[i]=(add?spatial[i]:0)+side;
    }
    clock+=(uint64_t)m->inc*n;
    v->ph[0]=(uint32_t)clock;v->ph[1]=(uint32_t)(clock>>32);
    v->s[0]=(int32_t)rng;v->s[1]=low;v->s[2]=slow;v->s[5]=(int32_t)(elapsed+n);
}

static void pris_synthesize(const int16_t *p,voice_t *v,int32_t *out,int32_t *spatial,
        unsigned n,const vmod_t *m,ambo_voice_controls_t *scratch,const ambo_cache_t *cache,int add)
{
    if(!n)return;
    const ambo_model_t *model=&ambo_models[(unsigned)v->s[3]];
    pris_pair_t grid[PRIS_GRID_SIZE]={{0,0}};
    uint64_t clock=((uint64_t)v->ph[1]<<32)|v->ph[0];
    uint32_t elapsed=(uint32_t)v->s[5];
    /* Motion keys change at 16 Hz. Stagger the 64 curve reads across
     * four blocks (under 3 ms), and hold their last levels on key-up. */
    unsigned group=(unsigned)v->s[4]&3u;
    unsigned trim=(unsigned)v->s[4]>>2;
    /* Keep the strong moving partials while the ensemble is busy. Fade
     * the other partials together, including on notes already releasing. */
    if(ambo_thin_mix)trim=trim<112?trim+16:128;
    else if(trim)trim--;
    int cold=!elapsed;
    unsigned motion=v->ph[2], frame=motion>>16, frac=(motion>>8)&255;
    const unsigned last=30u*model->axes,span=last<<16;
    if(frame>=last){unsigned back=2*span-motion;frame=back>>16;frac=(back>>8)&255;}
    int motion_axes[16];
    if((cold || v->gate) && (cold || scratch->pris.frame!=frame)){
        pris_read_rows(model,frame,scratch,cold);
    }
    if(cold || v->gate)for(unsigned d=0;d<model->axes;d++){
        int sh=(d&1)*4;
        int a=((scratch->pris.rows[0][d/2]>>sh)&15)-7;
        int b=((scratch->pris.rows[1][d/2]>>sh)&15)-7;
        motion_axes[d]=((a*256+(b-a)*(int)frac)*model->factors[d])>>8;
    }
    /* Hold the last reached mix of partials when the key is released. */
    if(v->gate){
        unsigned ticks=(unsigned)v->s[6]+n*(1024u*model->axes*(59u+p[7]));
        v->s[6]=(int32_t)(ticks%FS);
        v->ph[2]=(motion+ticks/FS)%(2*span);
    }
    v->s[4]=(int32_t)((trim<<2)|((group+(v->gate!=0))&3u));
    const int color=p[0]-64+((m->shape-(64<<8))>>8);
    const int band_gain[]={
        clamp(128-color/2+20*(p[4]-3),0,320),
        clamp(128-color/2+20*(p[5]-3),0,320),
        clamp(128+color+20*(p[5]-3),0,320),
        clamp(128+color+20*(p[6]-3),0,320),
    };
    const int flat=p[1]==64 && !color && p[4]==3 && p[5]==3 && p[6]==3;
    const int detune=clamp(p[2]*128/15,0,320);
    const uint32_t origin=(uint32_t)(clock>>20);
    unsigned count=v->s[7]==2?8u:v->s[7]?20u:model->count;
    if(trim==128 && count>8)count=8;
    for(unsigned i=0;i<count;i++){
        unsigned k=(v->s[7] || trim==128)?model->chord[i]:i;
        unsigned atten=0;
        if(trim && trim<128){
            /* Tail slots have no gain cache. Their eight priority modes must
             * survive every intermediate fade step as well. */
            unsigned rank=i;
            if(!v->s[7]){
                rank=cache && cache->preset_key==v->s[3]+1 && cache->ready>=8
                    ? (unsigned)cache->lookup[k]-1u : 8;
                if(rank>=8 && (!cache || cache->preset_key!=v->s[3]+1 || cache->ready<8)){
                    for(rank=0;rank<8 && model->chord[rank]!=k;rank++){}
                }
            }
            if(rank>=8)atten=trim;
        }
        const ambo_mode_t *mode=&model->mode[k];
        unsigned f=mode->ratio_packed & 0x03ffffffu;
        int env;
        if(!cold && (!v->gate || (k&3u)!=group)){
            env=scratch->pris.lo[k]+(((scratch->pris.hi[k>>3]>>(k&7u))&1u)<<8);
        }else{
            int shape=(int)model->means[k]*64;
            const int8_t *weights=model->weights+k*model->axes;
            for(unsigned d=0;d<model->axes;d+=4){
                shape+=weights[d]*motion_axes[d]+weights[d+1]*motion_axes[d+1]
                     +weights[d+2]*motion_axes[d+2]+weights[d+3]*motion_axes[d+3];
            }
            shape=clamp(shape>>6,0,1280);
            env=(shape*shape*225)>>20;
            scratch->pris.lo[k]=(uint8_t)env;
            unsigned bit=1u<<(k&7u);
            uint8_t *hi=&scratch->pris.hi[k>>3];
            *hi=(uint8_t)((*hi&~bit)|((env>>8)?bit:0));
        }
        /* The first control block is silent for every partial. Its motion
         * levels above must still be ready when the attack opens. */
        if(cold)continue;
        uint64_t carrier=(uint64_t)m->inc*f>>20;
        if(carrier>=0x75000000u)continue;
        /* MOTION, COLOR and band levels stay editable on the instrument. */
        if(!flat){
            env=clamp(76+((env-76)*p[1])/64,0,380);
            unsigned band=f<(1u<<20)?0:f<=(2u<<20)?1:f<(4u<<20)?2:3;
            env=(env*band_gain[band])>>7;
        }
        if(!env)continue;
        if(elapsed<4*FS){
            unsigned attack=(uint32_t)(((uint64_t)elapsed*mode->attack)>>16);
            env=mulq15(env,32768-pris_exp(attack));
        }
        if(atten)env=env*(128-(int)atten)>>7;
        if(!env)continue;
        uint32_t beat=mode->beat+elapsed*(mode->delta_flags & 0x7ffffu);
        int sn=SINE[beat>>22],cs=SINE[(beat>>22)+256];
        uint32_t vib=mode->phase+elapsed*mode->vib;
        uint32_t bend=(uint32_t)(SINE[vib>>22]*8344);
        int dry[4];
        int16_t unpacked[20];
        unsigned row=cache && cache->preset_key==v->s[3]+1?cache->lookup[k]:0;
        const int16_t *gains=unpacked;
        if(ambo_lead_key==v->s[3]+1 && k<ambo_lead_ready)gains=ambo_lead_row(k);
        else if(row)gains=cache->gains[row-1];
        else ambo_gains(ambo_gain_record(model,k),unpacked);
        for(unsigned j=0;j<4;j+=2){
            const int16_t *w=gains+4+2*j;
            int re=(cs*w[0]+sn*w[1])>>15;
            int im=(cs*w[2]+sn*w[3])>>15;
            if(detune!=128){re=(re*detune)>>7;im=(im*detune)>>7;}
            dry[j]=pris_scale_gain((gains[j]+re)*env);
            dry[j+1]=pris_scale_gain((gains[j+1]+im)*env);
        }
        uint32_t phase=mode->phase+bend;
        if(dry[0]||dry[1]||dry[2]||dry[3])
            pris_carrier(grid,n,origin*f+phase,(uint32_t)carrier,dry[0],dry[1],dry[2],dry[3]);
        for(unsigned image=0;image<2;image++){
            const int16_t *w=gains+12+4*image;
            if(!(w[0]|w[1]|w[2]|w[3]))continue;
            int a=pris_scale_gain(w[0]*env), b=pris_scale_gain(w[1]*env);
            int c=pris_scale_gain(w[2]*env), d=pris_scale_gain(w[3]*env);
            if(!(a|b|c|d))continue;
            /* Restore the original octave residual exactly (tools/gen_ambo_bank.py). */
            unsigned residual = model->pitch_low[k] | ((mode->ratio_packed >> 26) << 8)
                                | (((mode->delta_flags >> 19) & 15u) << 14);
            unsigned ratio = 2u*f + residual - (1u << 17);
            if(image){
                int shift=(int)(mode->delta_flags>>28)-4;
                int rem=(int)((mode->delta_flags>>24)&15)-8;
                ratio+=(unsigned)(shift*(int)model->step+rem);
            }
            uint64_t freq=(uint64_t)m->inc*ratio>>20;
            if(freq>=0x75000000u)continue;
            pris_carrier(grid,n,origin*ratio+phase,(uint32_t)freq,
                         a,b,c,d);
        }
    }
    pris_finish(v,m,clock,elapsed,grid,out,spatial,n,add,p[3]);
}

static void pris_render(track_t *t,voice_t *v,int32_t *out,unsigned n,const vmod_t *m)
{
    pris_synthesize(t->p+P_E0,v,out,voice_bank[t-trk].a22.side,n,m,
                    &voice_bank[t-trk].ambo[v-t->v],ambo_cache_for(t),1);
}

#if FELUCCA_DUAL_CORE
/* Only the audio thread selects this path, before dispatching any ordinary
 * part jobs. The worker owns the copies until the mailbox acknowledges them. */
static void fx_run(uint32_t n);
static track_t *pris_split_track;
static unsigned pris_worker_slot;
static struct {
    voice_t voice;
    ambo_voice_controls_t motion;
    const ambo_cache_t *cache;
    int16_t control[8];
    vmod_t mod;
} pris_job;
static int32_t pris_output[2][CTL] __attribute__((section(".pool")));

static __attribute__((noinline)) track_t *pris_find_pair(void)
{
    track_t *pair=0;
    unsigned sounding=0;
    for(unsigned k=0;k<NPART;k++){
        track_t *t=&trk[k];
        unsigned count=0, highest=0;
        for(unsigned i=0;i<NVOICE;i++){
            const voice_t *v=&t->v[i];
            if(!v->active)continue;
            if(!count && ++sounding>1)return 0; /* other parts can run alongside the whole chord */
            const voice_t *best=&t->v[highest];
            if(!count || v->s[7]<best->s[7] || (v->s[7]==best->s[7] && v->note>best->note))highest=i;
            count++;
        }
        if(t->engine==ENGI_AMBO && count>=2){pris_worker_slot=highest;pair=t;}
    }
    return pair;
}

static void pris_worker(uint32_t n)
{
    pris_synthesize(pris_job.control,&pris_job.voice,pris_output[0],pris_output[1],
                    n,&pris_job.mod,&pris_job.motion,pris_job.cache,0);
}

static __attribute__((noinline)) voice_t *pris_dispatch(track_t *t,voice_t *v,const vmod_t *m,unsigned n)
{
    pris_job.cache=ambo_cache_for(t);
    pris_job.voice=*v;
    pris_job.motion.pris=voice_bank[t-trk].ambo[v-t->v].pris;
    memcpy(pris_job.control,t->p+P_E0,sizeof pris_job.control);
    pris_job.mod=*m;
    return fm1_mc_run(pris_worker,n)?v:0;
}

static __attribute__((noinline)) void pris_join(track_t *t,voice_t *v,int32_t *out,unsigned n)
{
    /* The previous block's effect sends are ready. Process them on the main
     * core while the independent oscillator is still rendering. */
    fx_run(n);
    pris_split_track=0;
    if(fm1_mc_wait()){
        fm1_mc_bar_set();
        pris_render(t,v,out,n,&pris_job.mod);
        return;
    }
    *v=pris_job.voice;
    voice_bank[t-trk].ambo[v-t->v].pris=pris_job.motion.pris;
    for(unsigned i=0;i<n;i++){
        out[i]+=pris_output[0][i];
        voice_bank[t-trk].a22.side[i]+=pris_output[1][i];
    }
}
#endif
