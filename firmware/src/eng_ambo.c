/* SPDX-License-Identifier: GPL-3.0-only */
/* Transposable modal voices fitted to our independently synthesized listening renders.
 * All phase, motion and air-filter state belongs to the sounding note. */
#define AMBO(name,...) AMBO_##name,
enum {
#include "amb_ambo_bank.def"
    AMBO_COUNT
};
#undef AMBO
#include "amb_ambo_held.h"
#include "amb_ambo_tables.h"
#define AMBO(id,name,rate,attack,release,chorus,room) \
    {"AMBO " #name,{64,64,15,64,3,3,3,rate},{attack,80,118,release},0,TAG(PAD),FX(0,chorus,0,room)},
static const preset_t ambo_presets[] = {
#include "amb_ambo_bank.def"
};
#undef AMBO
_Static_assert(NELEM(ambo_models)==NELEM(ambo_presets),"AMBO model order");

#if TONO_PRIS_STUDY
#include "eng_pris_study.c"
#endif

static void ambo_on(track_t *t, voice_t *v)
{
    uint32_t seed = v->age*2654435761u + v->note*2246822519u + t->preset*3266489917u;
    v->ph[0]=seed;
    v->ph[1]=seed>>20;
    v->ph[2]=seed*1664525u;
    v->s[0]=(int32_t)(seed|1);
    v->s[5]=(int32_t)seed;
    v->s[1]=v->s[2]=0;v->s[4]=-1;
    v->s[3]=t->preset < NELEM(ambo_models) ? t->preset : 0;
#if TONO_PRIS_STUDY
    if(v->s[3]==AMBO_PRIS){
        /* Keep the chosen spectrum throughout a note, including its tail. */
        v->s[7]=0;
        for(unsigned i=0;i<NVOICE;i++){
            const voice_t *other=&t->v[i];
            if(other!=v && other->active && other->s[3]==AMBO_PRIS && !other->s[7]){
                v->s[7]=1;
                break;
            }
        }
        v->ph[0]=v->ph[1]=v->ph[2]=0;v->s[4]=v->s[5]=v->s[6]=0;
    }
#endif
}

static void ambo_block(track_t *t)
{
    memset(voice_bank[t-trk].a22.side,0,sizeof voice_bank[0].a22.side);
}

static void ambo_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p=t->p+P_E0;
    const __typeof__(ambo_models[0]) *model=&ambo_models[v->s[3]];
#if TONO_PRIS_STUDY
    if(v->s[3]==AMBO_PRIS){pris_render(t,v,out,n,m);return;}
#endif
    /* Keep fractional carrier cycles across note bends and sub-block boundaries.
     * Multiplying the Q21 clock by a Q11 ratio gives an entire uint32_t phase. */
    uint64_t clock=((uint64_t)v->ph[1]<<32)|v->ph[0];
    uint32_t origin=(uint32_t)(clock>>11);
    clock+=(uint64_t)m->inc*n;
    v->ph[0]=(uint32_t)clock; v->ph[1]=(uint32_t)(clock>>32);
    uint32_t drift=v->ph[2];
    v->ph[2]+=n*(9000u+((unsigned)p[7]+3u)*((unsigned)p[7]+3u)*32u);
    /* Partials are ordered low to high. Refine the accumulated waveform only
     * when a higher partial needs the extra bandwidth. A bright overtone
     * need not make all twelve oscillators run at audio rate. */
    unsigned stride=(n&7u)?1:8;
    int32_t sum[CTL+1],difference[CTL+1];
    /* Refinement writes every midpoint before the next partial reads it.
     * Only the coarsest grid needs to be cleared for each sounding note. */
    for(unsigned j=0;j<=n;j+=stride)sum[j]=difference[j]=0;
    int *side=voice_bank[t-trk].a22.side;
    ambo_control_t *controls=voice_bank[t-trk].ambo[v-t->v].partial;
    int refresh=v->s[4]<=0;
    /* At 44.1 kHz this samples the slow LFO every 2.9 ms. Oscillator phase,
     * pitch bends and the note envelope still advance every render block. */
    if(v->s[4]<0)v->s[4]=(int32_t)(v->age&3u);
    else v->s[4]=refresh?3:v->s[4]-1;
    int held=model->swell>=128;
    uint32_t cursor=(uint32_t)v->s[5];
    if(held)v->s[5]=(int32_t)(cursor+n*(4096u+p[7]*400u));
    int swell=held?128:128+((SINE[drift>>22]*(int)model->swell*p[1])>>21);
    int color=p[0]-64+((m->shape-(64<<8))>>8);
    for(unsigned k=0;k<NELEM(model->ratio);k++){
        unsigned ratio=model->ratio[k], level=model->level[k];
        if(!level)break;
        uint64_t frequency=(uint64_t)m->inc*ratio>>11;

        if(refresh){
            uint32_t wobble = drift * (1u + (k % 3)) + k * 1640531527u;
            uint32_t slow_wobble = drift * (2u + (k % 2)) + k * 987654321u;
            int sine = SINE[wobble >> 22];
            int slow_sine = SINE[slow_wobble >> 22];
            int packed = model->motion_phase[k], depth = packed & 15;
            unsigned angle = ((unsigned)((int8_t)(packed & 240) * 2)) & 1023u;
            int band = ratio < 1400 ? p[4] : ratio < 4200 ? p[5] : p[6];
            int tilt = ratio > 2600 ? color : -(color / 2);
            int weight = clamp(128 + tilt + (band - 3) * 20 + ((sine * depth * p[1]) >> 20), 0, 340);
            if(held){
                /* Each key has its own movement clock. Read two adjacent
                 * half-second controls and interpolate before applying MOTION. */
                unsigned frame = cursor >> 27;
                const uint8_t *curve = ambo_held_gain[model->swell-AMBO_HELD_FIRST][k];
                int a = (curve[frame>>1] >> ((frame&1)*4)) & 15;
                unsigned next = (frame+1)&31;
                int b = (curve[next>>1] >> ((next&1)*4)) & 15;
                int envelope = a*16+(((b-a)*(int)((cursor>>19)&255))>>4);
                weight=clamp(weight+((envelope-112)*p[1]*3>>7),0,384);
            }
            int gain = (level * weight * swell) >> 14;
            int angle_offset = ratio >= 1400 ? ((slow_sine * p[1]) >> 16) : 0;
            unsigned current_angle = (angle + angle_offset) & 1023u;
            controls[k].mid = (gain * SINE[(current_angle + 256) & 1023] + 16384) >> 15;
            controls[k].side = (gain * SINE[current_angle] + 16384) >> 15;
            controls[k].phase = k * 2654435761u + (uint32_t)(sine * p[2]) * 128u;
        }
        if(frequency>=0x78000000u)continue;
        unsigned needed=frequency<0x05000000u?8:frequency<0x0a000000u?4:frequency<0x14500000u?2:1;
        while(stride>needed){
            unsigned half=stride>>1;
            for(unsigned j=0;j<n;j+=stride){
                sum[j+half]=(sum[j]+sum[j+stride])>>1;
                difference[j+half]=(difference[j]+difference[j+stride])>>1;
            }
            stride=half;
        }
        int mid_gain=controls[k].mid,side_gain=controls[k].side;
        uint32_t phase=origin*ratio+controls[k].phase;
        uint32_t step=(uint32_t)frequency*stride;
        for(unsigned j=0;j<=n;j+=stride){
            unsigned index=phase>>22;
            sum[j]+=SINE[index]*mid_gain;
            difference[j]+=SINE[(index+256)&1023]*side_gain;
            phase+=step;
        }
    }
    uint32_t rng=(uint32_t)v->s[0];
    int air=v->s[1], low=v->s[2];
    unsigned cutoff=model->cutoff;
    int hiss=model->noise*p[3]>>9;
    unsigned shift=stride==8?3:stride>>1;
    /* The block envelope is linear. Advance its Q20 accumulator instead of
     * multiplying the sample index by the slope for every stereo sample. */
    int amp=mulq15(m->amp0,VOICE_FS)*CTL;
    int amp_step=mulq15(m->amp1,VOICE_FS)-mulq15(m->amp0,VOICE_FS);
    for(unsigned i=0;i<n;i+=stride){
        int sample=sum[i]>>8, end=sum[i+stride]>>8;
        int slope=(end-sample)>>shift;
        int spatial=difference[i]>>8;
        int side_slope=((difference[i+stride]>>8)-spatial)>>shift;
        for(unsigned j=0;j<stride;j++){
            rng=rng*1664525u+1013904223u;
            air+=(((int)(rng>>16)-32768-air)*(int)cutoff)>>8;
            low+=((air-low)*(int)cutoff)>>8;
            int amplitude=amp>>CTL_LOG2;
            amp+=amp_step;
            out[i+j]+=mulq15(sample+((low*hiss)>>5),amplitude);
            side[i+j]+=mulq15(spatial,amplitude);
            sample+=slope;spatial+=side_slope;
        }
    }
    v->s[0]=(int32_t)rng;v->s[1]=air;v->s[2]=low;
}
static const engine_t ENG_AMBO={
    .name="AMBO",.page_title={"MOTION","SPECTRUM"},
    .edit={{"COLOR",F_PCT,0,127,64,0,0},{"MOTION",F_PCT,0,127,64,0,0},
           {"DETUNE",F_PCT,0,127,15,0,0},{"AIR",F_PCT,0,127,64,0,0},
           {"LOW",F_INT,0,7,3,0,0},{"MID",F_INT,0,7,3,0,0},
           {"HIGH",F_INT,0,7,3,0,0},{"RATE",F_PCT,0,127,20,0,0}},
    .presets=ambo_presets,.npresets=NELEM(ambo_presets),.knob={P_E0,P_E1,P_E2,P_E3},
    .poly=4,.block=ambo_block,.note_on=ambo_on,.render=ambo_render
};
