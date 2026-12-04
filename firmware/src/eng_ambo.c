/* SPDX-License-Identifier: GPL-3.0-only */
/* PRIS is the only AMBO voice admitted to the local firmware trial. */
enum { AMBO_PRIS = 0 };
/* Pad and Drone store a role-local patch number in songs. PRIS occupied
 * offset 2 in the earlier 30-sound experimental bank. */
enum { AMBO_PRIS_SLOT=2, AMBO_OLD_SLOTS=30 };
static const preset_t ambo_presets[]={
    {"AMBO PRIS",{64,64,15,64,3,3,3,5},{47,80,118,124},0,TAG(PAD),FX(0,24,0,24)}
};

#include "eng_pris_study.c"

static void ambo_on(track_t *t,voice_t *v)
{
    uint32_t seed=v->age*2654435761u+v->note*2246822519u+AMBO_PRIS_SLOT*3266489917u;
    v->ph[0]=v->ph[1]=v->ph[2]=0;
    v->s[0]=(int32_t)(seed|1);
    v->s[1]=v->s[2]=0;
    v->s[3]=AMBO_PRIS;
    v->s[4]=v->s[5]=v->s[6]=v->s[7]=0;
    for(unsigned i=0;i<NVOICE;i++){
        const voice_t *other=&t->v[i];
        if(other!=v && other->active && other->s[3]==AMBO_PRIS && !other->s[7]){
            v->s[7]=1;
            break;
        }
    }
}

static void ambo_block(track_t *t)
{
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
