/* SPDX-License-Identifier: GPL-3.0-only */
/* These scores extend existing arrangements with the four parts from
 * their listening takes. Keep the source harmony, effects and seed. */
static const struct {
    uint8_t scene,bpm,key,scale,seed_step;
    struct { uint8_t role,patch,gain,mode,speed,density; int8_t pan,transpose; } chair[4];
} amb_songbook[]={
    {AMB_SCENE_303_FELLOWS,88,4,0,2,
        {{3,19,102,2,0,69,-2,-12},{0,61,98,3,2,75,-14,0},{1,50,102,0,3,77,17,0},{4,0,89,0,0,100,8,0}}},
    {AMB_SCENE_BLUE_HOUR,70,9,0,3,
        {{0,33,79,2,1,80,0,0},{2,14,113,2,2,60,-23,0},{1,47,103,0,3,88,4,0},{4,2,93,0,0,100,19,0}}},
    {AMB_SCENE_NIGHT_WIRE,80,0,3,4,
        {{2,16,116,2,1,74,-18,0},{1,58,95,0,3,76,18,0},{3,12,93,2,1,80,0,-12},{0,61,98,2,3,76,10,0}}},
    {AMB_SCENE_FIRST_FERRY,64,5,1,6,
        {{2,9,84,AMB_ARP,1,80,-19,-12},{0,61,107,3,3,77,12,0},{1,49,101,0,3,80,-3,0},{0,33,80,2,2,76,10,0}}},
    {AMB_SCENE_303_FELLOWS,82,0,0,0,
        {{3,19,104,2,0,71,0,-12},{0,61,99,3,2,74,-14,0},{1,49,91,0,3,72,13,0},{4,2,90,0,0,100,14,0}}},
    {AMB_SCENE_EVENING_ARRAY,76,0,0,0,
        {{2,15,119,2,1,74,-16,0},{0,32,101,2,3,78,11,0},{2,12,98,2,1,64,22,0},{1,47,103,0,3,83,-4,0}}},
    {AMB_SCENE_GLASS_LANDING,68,2,2,0,
        {{0,62,86,AMB_ARP,1,100,-19,0},{0,32,85,0,2,100,18,0},{0,68,76,1,1,79,10,0},{1,47,92,0,2,79,0,0}}},
    {AMB_SCENE_FIRST_FERRY,66,2,0,0,
        {{1,47,85,2,2,100,-3,0},{0,61,71,2,2,100,-20,0},{0,64,90,2,1,100,14,0},{1,50,62,0,2,100,19,0}}},
    {AMB_SCENE_FIRST_FERRY,68,2,1,7,
        {{0,AMB_UTA_SLOT,85,2,1,94,0,0},{2,9,79,3,2,74,-22,0},{1,13,76,0,3,65,8,-12},{2,12,51,1,3,58,24,0}}},
    {AMB_SCENE_BLUE_HOUR,86,9,0,9,
        {{0,AMB_UTA_SLOT,84,3,1,93,0,0},{3,0,94,2,1,90,-3,-12},{2,2,78,1,2,75,20,0},{4,2,69,0,0,82,-17,0}}},
    {AMB_SCENE_KILN,93,4,1,11,
        {{0,AMB_UTA_SLOT,78,2,1,92,-4,0},{2,10,122,AMB_ARP,1,73,25,12},{3,16,114,2,1,81,-2,-12},{2,5,106,3,3,61,-31,0}}},
    {AMB_SCENE_FIRST_FERRY,104,2,0,2, /* Toni, Pino, Gino, Nino */
        {{0,AMB_UTA_SLOT,95,0,2,100,-6,0},{0,AMB_UTA_SLOT,106,0,1,100,-35,0},{0,AMB_UTA_SLOT,97,0,1,100,7,0},{0,AMB_UTA_SLOT,90,0,2,100,36,0}}},
    {AMB_SCENE_BLUE_HOUR,119,9,0,3, /* Lengua de Madera */
        {{0,AMB_UTA_SLOT,99,0,1,100,0,0},{0,AMB_UTA_SLOT,115,0,0,100,-36,0},{0,AMB_UTA_SLOT,115,0,0,100,30,0},{0,AMB_UTA_SLOT,76,0,1,100,8,0}}},
    {AMB_SCENE_FIRST_FERRY,69,2,0,4, /* Under the Loggia */
        {{0,AMB_MEZZO_SLOT,94,0,2,100,1,0},{1,13,101,0,3,100,-10,0},{2,9,100,2,2,75,28,0},{2,14,104,2,2,76,-29,0}}},
    {AMB_SCENE_EVENING_ARRAY,58,4,0,5, /* Blue Aphelion */
        {{0,AMB_ARIA_SLOT,92,0,2,100,-9,0},{2,0,99,2,2,79,35,0},{1,0,78,0,3,100,0,0},{2,5,109,2,2,74,-35,0}}},
    {AMB_SCENE_BLUE_HOUR,88,9,0,6, /* Thread the Needle */
        {{0,AMB_ARIA_SLOT,96,0,1,100,3,0},{3,0,83,0,2,100,-3,0},{2,8,82,0,2,100,-25,0},{2,9,98,2,2,74,28,0}}},
    {AMB_SCENE_FIRST_FERRY,63,0,0,7, /* Four at Compline */
        {{0,AMB_MEZZO_SLOT,84,0,3,100,-9,0},{0,AMB_MEZZO_SLOT,83,0,2,100,-34,0},{0,AMB_ARIA_SLOT,83,0,2,100,29,0},{0,AMB_ARIA_SLOT,87,0,2,100,6,0}}}
};
_Static_assert(NELEM(amb_songbook)==AMB_SCENE_TRABALENGUAS-AMB_SCENE_BLUE_PLATFORM,"songbook count");

#include "amb_vocal_songbook.h"

static __attribute__((noinline,minsize)) void amb_songbook_parts(amb_piece_t *p,unsigned i)
{
    const __typeof__(amb_songbook[0]) *score=&amb_songbook[i];
    p->global[G_BPM]=score->bpm;
    const int tide=i==AMB_SCENE_LOW_TIDE_GLASS-AMB_SCENE_BLUE_PLATFORM;
    if(score->seed_step || tide){
        p->key=score->key;p->scale=score->scale;p->chord=0;
        p->policy.seed^=0x689d29u*score->seed_step;
    }
    for(unsigned k=0;k<4;k++){
        const __typeof__(score->chair[0]) *part=&score->chair[k];
        amb_layer_t *l=&p->layer[k];
        if(l->role!=part->role || l->patch!=part->patch){
            amb_fill_patch(l,p->key,k,part->role,part->patch);
            memset(p->layer_eq[k],0,sizeof p->layer_eq[k]);
        }
        if(score->seed_step || tide)l->base[P_ROOT]=p->key;
        l->base[P_MUTE]=0;l->base[P_PAN]=part->pan;l->base[P_TRANS]=part->transpose;
        l->level=part->gain;l->mode=part->mode;l->speed=part->speed;
        l->density=part->density;l->generated=1;
    }
    if(i>=AMB_SCENE_TONI-AMB_SCENE_BLUE_PLATFORM){
        amb_vocal_songbook(p,i-(AMB_SCENE_TONI-AMB_SCENE_BLUE_PLATFORM));
    }else if(i>=AMB_SCENE_SAL-AMB_SCENE_BLUE_PLATFORM){
        unsigned verse=i-(AMB_SCENE_SAL-AMB_SCENE_BLUE_PLATFORM);
        amb_layer_t *singer=&p->layer[0];
        /* A short sung contour leaves room for the answering layers. Stage
         * these like other hand-played parts so the player can edit or drift them. */
        static const uint8_t melody[][16]={
            {62,0,64,66,0,0,64,0,0,0,57,0,62,0,0,0},
            {57,0,0,60,62,0,0,60,0,0,57,0,55,0,0,0},
            {59,0,0,64,63,0,0,0,56,0,0,59,0,66,0,0}
        };
        singer->generated=0;
        memcpy(singer->notes,melody[verse],sizeof singer->notes);
        for(unsigned j=0;j<16;j++)singer->velocity[j]=j%4?74:91;
        singer->base[P_ATK]=verse==1?26:33;
        singer->base[P_FCUT]=verse==2?83:76;
        singer->base[P_VLANG]=LG_ES;
        static const uint8_t texts[]={UTA_SONG1,UTA_SONG2,UTA_DRIFT|4};
        singer->base[P_VLYR]=texts[verse];
        singer->base[P_VOICE]=V_MONO;
        static const uint8_t vocal_release[]={83,57,44};
        static const uint8_t vocal_reverb[]={49,29,44};
        singer->base[P_REL]=vocal_release[verse];
        singer->base[P_REV]=vocal_reverb[verse];
        singer->base[P_DLY]=verse==2?13:7;
        if(verse==2){
            /* Let the consonant through before the vowel opens. */
            singer->base[P_ATK]=8;singer->base[P_FCUT]=108;
            singer->base[P_E2]=12;singer->base[P_REV]=26;
        }
    }
    if(i<4){
        static const uint8_t motif[][16]={
            {52,0,0,52,0,59,0,0,55,0,52,0,0,0,62,0},
            {64,0,67,0,69,0,0,67,0,64,0,0,62,0,0,0},
            {64,0,67,0,0,71,0,69,0,67,0,0,66,0,0,0},
            {65,0,0,0,67,69,0,0,72,0,0,69,0,67,0,0}
        };
        amb_layer_t *lead=&p->layer[i==3?3:0];
        lead->generated=0;memcpy(lead->notes,motif[i],16);
        for(unsigned j=0;j<16;j++)lead->velocity[j]=j?83-j*7%22:94;
        if(i==1 || i==3){
            lead->base[P_VOICE]=V_MONO;lead->base[P_REL]=i==1?56:66;
            lead->base[P_REV]=i==1?31:52;lead->base[P_DLY]=i==1?4:14;
        }
    }
    if(i<2 || i==4){
        static const uint16_t drums[][4]={{0x0441,0x1010,0x4884,0x4000},{0x0101,0x1000,0x4044,0x0020},{0x0441,0x1010,0x4444,0x0800}};
        amb_layer_t *kit=&p->layer[3];kit->generated=0;
        memcpy(kit->drums,drums[i==4?2:i],sizeof drums[0]);
        if(i==4)for(unsigned j=0;j<16;j++)kit->velocity[j]=j%4==0?89:j==11?52:66;
        if(i!=1){p->layer[0].base[P_DLY]=i==4?24:29;p->layer[0].base[P_REV]=i==4?15:12;}
    }
    if(i==AMB_SCENE_RAIN_ON_GLASS-AMB_SCENE_BLUE_PLATFORM || tide){
        static const struct { uint8_t attack,release,reverb,notes[16]; } quartet[][4]={
            { /* Rain on Glass */
                {23,76,32,{0,62,0,0,0,0,65,0,0,0,0,69,0,0,67}},
                {40,87,42,{0,0,0,57,0,0,0,0,0,64}},
                {38,81,37,{0,0,0,0,0,57,0,0,0,0,0,0,60}},
                {45,84,26,{38,0,0,0,0,0,0,0,45}}
            },
            { /* Low Tide Glass */
                {32,65,18,{50,0,0,0,0,0,0,0,50}},
                {45,69,26,{0,0,69,0,0,0,0,0,0,74}},
                {13,54,29,{0,0,0,69,0,0,0,0,0,0,65,0,0,62}},
                {55,72,23,{0,0,0,0,0,62,0,0,0,0,0,0,69}}
            }
        };
        if(tide)amb_piece_pool_set(p,0x4a9); /* Minor pentatonic. */
        for(unsigned k=0;k<4;k++){
            const __typeof__(quartet[0][0]) *part=&quartet[tide][k];
            amb_layer_t *l=&p->layer[k];
            l->base[P_VOICE]=V_MONO;l->base[P_ATK]=part->attack;
            l->base[P_REL]=part->release;l->base[P_REV]=part->reverb;l->base[P_DLY]=6;
            l->generated=!tide && k>=2;
            memcpy(l->notes,part->notes,sizeof l->notes);
            for(unsigned j=0;j<16;j++)l->velocity[j]=j%4?78+(j*7+k*3)%12:100;
        }
    }
    amb_anchor_master(p);
}
