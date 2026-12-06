/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef AMB_WARM_ORBIT_H
#define AMB_WARM_ORBIT_H
/* A held sub, a slowly swelling fifth and a few tines whose repeats
 * continue under the aria. All four parts can be edited from SOUND. */
typedef struct {uint8_t param; int8_t value;} amb_score_param_t;
static __attribute__((noinline,minsize)) void amb_score_params(int16_t *out,
    const amb_score_param_t *settings,unsigned count)
{
    for(unsigned i=0;i<count;i++)out[settings[i].param]=settings[i].value;
}
static void amb_warm_orbit(amb_piece_t *p)
{
    static const uint8_t pad_line[16]={[0]=55,[8]=59,[14]=57};
    static const uint8_t tines[16]={[2]=71,[8]=67,[12]=69};
    static const amb_score_param_t space[]={
        {G_BPM,80},{G_RTYPE,0},{G_RSIZE,108},{G_RDAMP,70},{G_RWIDE,98},{G_RMOD,28},
        {G_DTIME,1},{G_DFDBK,65},{G_DMIX,81},{G_DCOLOR,52},{G_DPING,1},{G_WIDTH,112}
    };
    static const amb_score_param_t swell[]={
        {P_E0,0},{P_E1,8},{P_E2,45},{P_E7,7},{P_E4,48},{P_E5,18},{P_E6,32},
        {P_ATK,85},{P_SUS,109},{P_CHOR,45},{P_PAN,35},{P_VOICE,V_MONO},{P_LRATE,-12}
    };
    static const amb_score_param_t bass[]={
        {P_E0,2},{P_E1,2},{P_E2,65},{P_E7,-12},{P_E4,43},{P_TRANS,0},
        {P_ATK,52},{P_REV,15},{P_CHOR,0},{P_SUS,119},{P_DLY,0}
    };
    static const amb_score_param_t echoes[]={
        {P_ATK,13},{P_FCUT,72},{P_DLY,84},{P_REV,66},{P_PAN,-36},{P_VOICE,V_MONO}
    };
    amb_layer_t *singer=&p->layer[0],*pad=&p->layer[1],*sub=&p->layer[2],*bell=&p->layer[3];
    amb_score_params(p->global,space,NELEM(space));amb_anchor_master(p);
    singer->speed=3;singer->level=76;singer->base[P_REV]=68;
    amb_fill_patch(pad,p->key,1,0,4);
    pad->generated=0;pad->speed=3;pad->level=108;
    memcpy(pad->notes,pad_line,sizeof pad_line);memset(pad->velocity,82,sizeof pad->velocity);
    amb_score_params(pad->base,swell,NELEM(swell));pad->lfo_dest=0;pad->lfo_depth=24;
    sub->level=105;amb_score_params(sub->base,bass,NELEM(bass));
    amb_fill_patch(bell,p->key,3,2,12);
    bell->generated=0;bell->speed=2;bell->level=100;
    memcpy(bell->notes,tines,sizeof tines);memset(bell->velocity,84,sizeof bell->velocity);
    bell->velocity[8]=68;bell->velocity[12]=77;amb_score_params(bell->base,echoes,NELEM(echoes));
}
#endif
