/* SPDX-License-Identifier: GPL-3.0-only */
/* PRIS listening build. All oscillators follow the voice's pitch clock. The
 * slow envelope keys describe synthesized motion; they contain no PCM. */
#include "amb_pris_study.h"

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
/* Decode two adjacent control frames once per key change. Seek points limit
 * the work to three delta frames even when the motion reverses direction. */
static __attribute__((noinline)) void pris_read_rows(unsigned frame,uint8_t rows[2][8])
{
    const uint8_t *src=pris_motion_data+pris_keyframes[frame>>2];
    unsigned pos=frame&3u,bit=0;
    memcpy(rows[1],src,8);
    src+=8;
    for(unsigned step=0;step<=pos;step++){
        if(step==pos){
            memcpy(rows[0],rows[1],8);
            if(frame==480)return;
            if(pos==3){memcpy(rows[1],pris_motion_data+pris_keyframes[(frame+1)>>2],8);return;}
        }
        for(unsigned d=0;d<16;d++){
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
}

static void pris_synthesize(const int16_t *p,voice_t *v,int32_t *out,int32_t *spatial,
        unsigned n,const vmod_t *m,ambo_voice_controls_t *scratch,int add)
{
    if(!n)return;
    pris_pair_t grid[PRIS_GRID_SIZE]={{0,0}};
    uint64_t clock=((uint64_t)v->ph[1]<<32)|v->ph[0];
    uint32_t elapsed=(uint32_t)v->s[5];
    /* Motion keys change at 16 Hz. Stagger the 64 curve reads across
     * four blocks (under 3 ms), and hold their last levels on key-up. */
    unsigned group=(unsigned)v->s[4]&3u;
    int cold=!elapsed;
    unsigned motion=v->ph[2], frame=motion>>16, frac=(motion>>8)&255;
    const unsigned span=480u<<16;
    if(frame>=480){unsigned back=2*span-motion;frame=back>>16;frac=(back>>8)&255;}
    int motion_axes[16];
    if((cold || v->gate) && (cold || scratch->pris.frame!=frame)){
        pris_read_rows(frame,scratch->pris.rows);
        scratch->pris.frame=(uint16_t)frame;
    }
    if(cold || v->gate)for(unsigned d=0;d<16;d++){
        int sh=(d&1)*4;
        int a=((scratch->pris.rows[0][d/2]>>sh)&15)-7;
        int b=((scratch->pris.rows[1][d/2]>>sh)&15)-7;
        motion_axes[d]=((a*256+(b-a)*(int)frac)*pris_factors[d])>>8;
    }
    /* Hold the last reached mix of partials when the key is released. */
    if(v->gate){
        unsigned ticks=(unsigned)v->s[6]+n*(16384u*(59u+p[7]));
        v->s[6]=(int32_t)(ticks%FS);
        v->ph[2]=(motion+ticks/FS)%(2*span);
        v->s[4]=(int32_t)((group+1)&3u);
    }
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
    unsigned count=v->s[7]?NELEM(pris_chord_modes):NELEM(pris_modes);
    for(unsigned i=0;i<count;i++){
        unsigned k=v->s[7]?pris_chord_modes[i]:i;
        const __typeof__(pris_modes[0]) *mode=&pris_modes[k];
        unsigned f=mode->ratio[0];
        uint64_t carrier=(uint64_t)m->inc*f>>20;
        int env;
        if(!cold && (!v->gate || (k&3u)!=group)){
            env=scratch->pris.lo[k]+(((scratch->pris.hi[k>>3]>>(k&7u))&1u)<<8);
        }else{
            int shape=(int)pris_means[k]*64;
            const int8_t *weights=pris_weights[k];
            for(unsigned d=0;d<16;d+=4){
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
        if(carrier>=0x75000000u)continue;
        /* MOTION, COLOR and band levels stay editable on the instrument. */
        if(!flat){
            env=clamp(76+((env-76)*p[1])/64,0,380);
            unsigned band=f<(1u<<20)?0:f<=(2u<<20)?1:f<(4u<<20)?2:3;
            env=(env*band_gain[band])>>7;
        }
        if(elapsed<4*FS){
            unsigned attack=(uint32_t)(((uint64_t)elapsed*mode->attack)>>16);
            env=mulq15(env,32768-pris_exp(attack));
        }
        if(!env)continue;
        uint32_t beat=mode->beat+elapsed*(mode->delta_flags & 0xffffffu);
        int sn=SINE[beat>>22],cs=SINE[(beat>>22)+256];
        uint32_t vib=mode->phase+elapsed*mode->vib;
        uint32_t bend=(uint32_t)(SINE[vib>>22]*8344);
        int dry[4];
        for(unsigned j=0;j<4;j+=2){
            const int16_t *w=mode->gain+4+2*j;
            int re=(cs*w[0]+sn*w[1])>>15;
            int im=(cs*w[2]+sn*w[3])>>15;
            if(detune!=128){re=(re*detune)>>7;im=(im*detune)>>7;}
            dry[j]=(mode->gain[j]+re)*env/225;
            dry[j+1]=(mode->gain[j+1]+im)*env/225;
        }
        uint32_t phase=mode->phase+bend;
        if(dry[0]||dry[1]||dry[2]||dry[3])
            pris_carrier(grid,n,origin*f+phase,(uint32_t)carrier,dry[0],dry[1],dry[2],dry[3]);
        for(unsigned image=0;image<2;image++){
            /* 255 denotes a silent image. Otherwise the stored threshold is
             * the largest envelope for which every gain truncates to zero. */
            unsigned silent=pris_silent[k][image];
            if(silent==255 || (unsigned)env<=silent)continue;
            unsigned ratio=mode->ratio[1];
            if(image){unsigned step=73539u+((mode->delta_flags>>28)&1u);ratio+=(mode->delta_flags&(2u<<28))?-step:step;}
            uint64_t freq=(uint64_t)m->inc*ratio>>20;
            if(freq>=0x75000000u)continue;
            const int8_t *g=mode->wet[image];
            int w[4]={g[0],g[1],g[2],g[3]};
            unsigned wide=image?0:((mode->delta_flags>>24)&15u);
            for(unsigned j=0;wide;wide>>=1,j++)
                if(wide&1)w[j]+=w[j]<0?256:-256;
            pris_carrier(grid,n,origin*ratio+phase,(uint32_t)freq,
                         w[0]*env/225,w[1]*env/225,w[2]*env/225,w[3]*env/225);
        }
    }
    if(!(n&7u))pris_upsample(grid,n);
    uint32_t rng=(uint32_t)v->s[0];int low=v->s[1],slow=v->s[2];
    int noise=p[3]*15;
    if(elapsed<FS)noise=mulq15(noise,32768-pris_exp(elapsed*8u/43u));
    /* The layer ADSR owns the release for tonal components and air alike. */
    for(unsigned i=0;i<n;i++){
        rng=rng*1664525u+1013904223u;
        low+=(((int)(rng>>16)-32768-low)*28)>>8;
        slow+=(low-slow)>>4;
        int mid=voice_amp(grid[i].mid+((low-slow)*noise>>13),m,i);
        int side=voice_amp(grid[i].side,m,i);
        out[i]=(add?out[i]:0)+mid;
        spatial[i]=(add?spatial[i]:0)+side;
    }
    clock+=(uint64_t)m->inc*n;
    v->ph[0]=(uint32_t)clock;v->ph[1]=(uint32_t)(clock>>32);
    v->s[0]=(int32_t)rng;v->s[1]=low;v->s[2]=slow;v->s[5]=(int32_t)(elapsed+n);
}

static void pris_render(track_t *t,voice_t *v,int32_t *out,unsigned n,const vmod_t *m)
{
    pris_synthesize(t->p+P_E0,v,out,voice_bank[t-trk].a22.side,n,m,
                    &voice_bank[t-trk].ambo[v-t->v],1);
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
    int16_t control[8];
    vmod_t mod;
} pris_job;
static int32_t pris_output[2][CTL] __attribute__((section(".pool")));

static __attribute__((noinline)) track_t *pris_find_pair(void)
{
    for(unsigned k=0;k<NPART;k++){
        track_t *t=&trk[k];
        if(t->engine!=ENGI_AMBO)continue;
        unsigned count=0, highest=0;
        for(unsigned i=0;i<NVOICE;i++){
            const voice_t *v=&t->v[i];
            if(!v->active || v->s[3]!=AMBO_PRIS)continue;
            const voice_t *best=&t->v[highest];
            if(!count || v->s[7]<best->s[7] || (v->s[7]==best->s[7] && v->note>best->note))highest=i;
            count++;
        }
        if(count>=2){pris_worker_slot=highest;return t;}
    }
    return 0;
}

static void pris_worker(uint32_t n)
{
    pris_synthesize(pris_job.control,&pris_job.voice,pris_output[0],pris_output[1],
                    n,&pris_job.mod,&pris_job.motion,0);
}

static __attribute__((noinline)) voice_t *pris_dispatch(track_t *t,voice_t *v,const vmod_t *m,unsigned n)
{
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
