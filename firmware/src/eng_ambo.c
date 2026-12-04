/* SPDX-License-Identifier: GPL-3.0-only */
/* Append new patch IDs to keep saved layer selections stable. */
enum { AMBO_PRIS = 0 };
/* Pad and Drone store a role-local patch number in songs. PRIS occupied
 * offset 2 in the earlier 30-sound experimental bank. */
enum { AMBO_PRIS_SLOT=2, AMBO_OLD_SLOTS=30 };
#define AMBO_PATCHES(X) \
    X(0,"PRIS") X(1,"ZERO") X(2,"PLNT") X(3,"RAIN") X(4,"DEEP") X(5,"LAMP") X(6,"KODA") X(7,"LEFT") X(8,"A432") X(9,"H174") X(10,"H639") X(11,"H741") X(12,"H963") X(13,"OMNS") X(14,"JAHO") X(15,"KAZE")
#define AMBO_PRESET(i,n) {"AMBO " n,{64,64,15,64,3,3,3,5},{47,80,118,124},0,TAG(PAD),FX(0,24,0,24)},
static const preset_t ambo_presets[]={ AMBO_PATCHES(AMBO_PRESET) };
#undef AMBO_PRESET

static volatile uint8_t load_tight; /* maintained by the audio deadline monitor */
#include "eng_pris_study.c"

static void ambo_on(track_t *t,voice_t *v)
{
    uint32_t seed=v->age*2654435761u+v->note*2246822519u+AMBO_PRIS_SLOT*3266489917u;
    v->ph[0]=v->ph[1]=v->ph[2]=0;
    v->s[0]=(int32_t)(seed|1);
    v->s[1]=v->s[2]=0;
    v->s[3]=t->preset<NELEM(ambo_presets)?t->preset:AMBO_PRIS;
    v->s[4]=v->s[5]=v->s[6]=v->s[7]=0;
    /* Keep the established lead colour for the lifetime of a note. A
     * layered chord can reserve one wide lead and three supporting spectra,
     * or use four compact leads. Reserve room before the next note starts. */
    unsigned full_leads=0, compact_leads=0;
    for(unsigned k=0;k<NPART;k++){
        if(trk[k].engine!=ENGI_AMBO)continue;
        for(unsigned i=0;i<NVOICE;i++){
            const voice_t *other=&trk[k].v[i];
            if(other==v || !other->active || (unsigned)other->s[3]>=NELEM(ambo_models))continue;
            if(other->s[7])continue;
            if(&trk[k]==t && other->s[3]==v->s[3])v->s[7]=1;
            if(ambo_models[other->s[3]].count>32)full_leads++;
            else compact_leads++;
        }
    }
    if(full_leads || (ambo_models[v->s[3]].count>32 && compact_leads))v->s[7]=1;
    if(v->s[7] && load_tight)v->s[7]=2;
}

static void ambo_block(track_t *t)
{
    ambo_prepare_cache(t);
    memset(voice_bank[t-trk].a22.side,0,sizeof voice_bank[0].a22.side);
}

static const engine_t ENG_AMBO={
    .name="AMBO",.page_title={"MOTION","SPECTRUM"},
    .edit={{"COLOR",F_PCT,0,127,64,0,0},{"MOTION",F_PCT,0,127,64,0,0},
           {"DETUNE",F_PCT,0,127,15,0,0},{"AIR",F_PCT,0,127,64,0,0},
           {"LOW",F_INT,0,7,3,0,0},{"MID",F_INT,0,7,3,0,0},
           {"HIGH",F_INT,0,7,3,0,0},{"RATE",F_PCT,0,127,20,0,0}},
    .presets=ambo_presets,.npresets=NELEM(ambo_presets),.knob={P_E0,P_E1,P_E2,P_E3},
    .poly=4,.block=ambo_block,.note_on=ambo_on,.render=pris_render
};
