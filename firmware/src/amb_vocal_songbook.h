/* SPDX-License-Identifier: GPL-3.0-only */
/* Original 16-step phrases for the six vocal pieces. An empty row uses
 * the regular generative player. The held Pad steps connect each line. */
static const char *const amb_vocal_text[][4]={
    {"mu ma mu no","ta ka ti ka tu ku","gira la luz vuelve a mi","sora no ao"},
    {"tum bom tum ba","ka te ka ti ku","cha ki to pa","madera de mi voz"}
};

static const uint8_t amb_vocal_motif[][4][16]={
    { /* A D-minor quartet. The offbeat tongue and the high answer enter after the bass. */
        {50,0,0,0,48,0,0,0,43,0,0,45,50,0,0,0},
        {0,57,0,60,0,57,0,62,0,57,60,0,0,62,0,57},
        {0,62,0,65,0,69,0,0,67,0,65,0,64,0,62,0},
        {0,0,0,0,0,0,69,0,0,0,71,0,69,0,67,0}},
    { /* Tongue hocket: attacks alternate on either side of the low ostinato. */
        {45,0,0,52,0,45,0,48,45,0,0,52,0,50,0,48},
        {0,64,0,0,67,0,0,64,0,0,65,0,64,0,0,67},
        {0,0,57,0,0,59,0,0,60,0,57,62,0,0,59,0},
        {0,0,0,0,64,0,67,0,69,0,0,67,0,64,0,60}},
    { /* Descending cello anchors a cadential vocal arch. */
        {62,0,65,67,69,0,67,65,64,0,62,60,62,0,0,0},
        {50,0,0,0,46,0,0,0,48,0,0,0,45,0,0,0},
        {0},{0,0,0,57,0,0,60,0,0,0,57,0,0,53,0,0}},
    { /* Slow, widely spaced E-minor calls; sparse, unequal bell entrances. */
        {0,76,0,0,0,0,71,0,0,74,0,0,0,67,0,0},
        {0,0,0,0,83,0,0,0,0,0,0,0,78,0,0,0},
        {40,0,0,0,0,0,47,0,0,0,43,0,0,0,0,0},{0}},
    { /* The voice crosses two octaves over a fixed three-note bass figure. */
        {57,0,64,0,69,0,0,76,0,81,0,76,0,69,0,64},
        {45,0,0,0,52,0,0,0,48,0,0,0,52,0,0,0},
        {0,0,60,0,0,0,64,0,0,0,62,0,0,0,60,0},{0}},
    { /* Staggered C-minor voices. The two inner parts move in contrary motion. */
        {48,0,0,0,44,0,0,0,46,0,0,0,48,0,0,0},
        {0,0,55,0,0,56,0,0,58,0,0,55,0,0,53,0},
        {0,0,0,0,63,0,0,62,0,0,60,0,62,0,0,63},
        {0,0,0,0,0,0,0,67,0,0,68,0,70,0,67,0}}
};

/* Attack, decay, sustain, release, mouth shift, buzz, breath, Q, reverb. */
static const struct { uint8_t atk,dec,sus,rel; int8_t shift; uint8_t buzz,air,q,rev; } amb_sung_chair[][4]={
    {{24,75,102,54,-4,66,6,60,27},{2,36,47,30,1,88,15,82,18},
     {9,64,96,57,0,85,8,80,36},{33,84,95,71,3,63,20,70,46}},
    {{3,29,46,24,-5,91,7,76,14},{0,17,40,15,2,96,13,95,10},
     {1,22,40,19,4,81,29,83,15},{9,58,72,41,0,83,9,78,23}}
};
static void amb_vocal_songbook(amb_piece_t *p,unsigned piece)
{
    static const uint16_t pools[]={0x6ad,0x5ad,0x5ad,0x4a9,0x4a9,0x5ad};
    amb_piece_pool_set(p,pools[piece]);
    for(unsigned k=0;k<4;k++){
        amb_layer_t *l=&p->layer[k];
        const uint8_t *notes=amb_vocal_motif[piece][k];
        memset(l->notes,0,sizeof l->notes);
        memset(l->velocity,0,sizeof l->velocity);
        for(unsigned j=0;j<16;j++)if(notes[j]){
            l->generated=0;
            l->notes[j]=notes[j];
            l->velocity[j]=j%4==0?91:(j+k)%3==0?76:84;
        }
        /* Each chair is a single contrapuntal line, including the
         * generated bells. Released bell tails must not take another chair. */
        l->base[P_VOICE]=V_MONO;
        if(piece<2){
            const __typeof__(amb_sung_chair[0][0]) *v=&amb_sung_chair[piece][k];
            l->base[P_VLANG]=k==(piece?3:2)?LG_ES:LG_JA;l->base[P_VLYR]=0;
            l->base[P_ATK]=v->atk;l->base[P_DEC]=v->dec;l->base[P_SUS]=v->sus;l->base[P_REL]=v->rel;
            l->base[P_E2]=16;l->base[P_E3]=v->shift;l->base[P_E4]=v->buzz;
            l->base[P_E5]=v->air;l->base[P_E6]=v->q;l->base[P_REV]=v->rev;
            l->base[P_CHOR]=l->base[P_DLY]=l->lfo_depth=0;
        }
    }
}
