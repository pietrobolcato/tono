/* SPDX-License-Identifier: GPL-3.0-only */
#define AMB_MAIN unused_amb_main
#include "amb_native_test.c"

static void draw_movement_frame(void)
{
    ambr.dirty=1;
    amb_draw();
    assert(cv_oy==0 && !dc_stale);
    assert(dc_n==3 && dc_st[2].base+dc_st[2].n<=DC_MAX);
}

static void test_opening(void)
{
    /* During the opening the cursor advances over the score. Even an
     * off-grid note must stay put for every phase of the current step. */
    ambr.step=2;ambr.phase=0;
    draw_movement_frame();
    glow_state_t *s=(glow_state_t *)(void *)(cv_px+240*MOVE_ROWS);
    glow_lane_t *r=s->lane;
    r->count=1;
    r->plan[0]=(glow_span_t){194,225,60-trk_trans(trk)};
    uint16_t strip[11];
    uint16_t *sample=host_screen+62*240+53;
    for(unsigned phase=0;phase<16;phase++){
        ambr.phase=(phase*amb_unit()+15)/16;
        draw_movement_frame();
        if(!phase){
            memcpy(strip,sample,sizeof strip);
            assert(strip[5]==swap16(ux_mix(RGB(22,36,43),amb_accent(0),85)));
        }else assert(!memcmp(strip,sample,sizeof strip));
    }
}

static void test_pair(void)
{
    /* Even two notes starting on the same tick do not constitute a
     * connection. Only opposing Coherence roles on that step qualify. */
    memset((void *)movement_hits,0,sizeof movement_hits);
    ambr.step=33;dialogue_tick=32;ambr.phase=0;
    unsigned k=0,b=2;
    int n=60-trk_trans(trk+k),m=60-trk_trans(trk+b);
    uint16_t gold=swap16(RGB(169,154,122));
    for(int mode=0;mode<3;mode++){
        memset((void *)movement_hits[0],0,sizeof movement_hits[0]);
        coh.emitting=mode?1:0;amb_listen(k,n,78);
        coh.emitting=mode;amb_listen(b,m,93);coh.emitting=0;
        draw_movement_frame();
        assert((host_screen[78*240+MOVE_X]==gold)==(mode==2));
        assert(host_screen[62*240+MOVE_X]==0xffff);
    }
    /* With time advance the two hits and their line move left together. */
    ambr.step+=4;draw_movement_frame();
    /* 64 fifths back puts the link at x=73.2. Its two edges must
     * travel with the same fraction as both notes. */
    uint16_t *line=host_screen+78*240;
    for(int i=0;i<5;i++){
        ambr.phase=(i*amb_unit()+15)/16;
        draw_movement_frame();
        int x5=MOVE_X*5-64-i, x=x5/5, q=x5%5*20;
        uint16_t bg=ux_mix(RGB(22,36,43),RGB(52,42,40),(x-12)/2*100/108);
        assert(line[x]==swap16(ux_mix(swap16(gold),bg,q)));
        bg=ux_mix(RGB(22,36,43),RGB(52,42,40),(x+1-12)/2*100/108);
        assert(line[x+1]==swap16(ux_mix(bg,swap16(gold),q)));
    }
    ambr.step+=20;draw_movement_frame();
    for(int x=13;x<MOVE_X;x++)assert(host_screen[78*240+x]!=gold);
    ambr.step=64;ambr.phase=0;
    /* Clear Coherence and Memory so the next downbeat generates only plain hits. */
    amb_dialogue_clear();reprise.cell.count=0;
    amb_step();
    for(unsigned i=0;i<NELEM(movement_hits[0]);i++)
        assert(!(movement_hits[0][i]>>9&3));
}

static void test_score(void)
{
    amb_fixture_scene(AMB_SCENE_GARDEN);ambr.view=0;
    press(B_GLO);press(B_EDIT);assert(ambr.view==2 && ambr.page==7 && timing_tab==0);
    for(int j=0;j<3;j++)turn(EN_K4,1);
    assert(coh_level()==3);
    amb_prepare();amb_render(FS/8);press(B_PLAY);
    unsigned pairs=0,sketch=0,last=0;
    for(unsigned f=0;f<11*FS;f+=CTL){
        fm1_ms=7100+f*1000/FS;
        if(f%(3*CTL)==0)amb_auto_tick();
        amb_render(CTL);
        if(ambr.step==last)continue;
        last=ambr.step;
        unsigned mask=0;
        for(unsigned i=0;i<NELEM(movement_hits[0]);i++){
            unsigned e=movement_hits[(last-1)&31][i];
            mask|=1u<<(e>>9&3);
        }
        pairs+=(mask&6)==6;
        amb_piece_t before=amb;
        __typeof__(coh) state=coh;
        __typeof__(auto_walk) timing=auto_walk;
        garden_layer_t gardens[4];memcpy(gardens,garden_layer,sizeof gardens);
        draw_movement_frame();
        assert(movement_valid && dc_st[0].h==MOVE_TOP && dc_st[1].h==MOVE_ROWS);
        assert(!memcmp(&amb,&before,sizeof before) && !memcmp(&coh,&state,sizeof state));
        assert(!memcmp(gardens,garden_layer,sizeof gardens) && !memcmp(&auto_walk,&timing,sizeof timing));
        glow_state_t *s=(glow_state_t *)(void *)(cv_px+240*MOVE_ROWS);
        for(unsigned k=0;k<4;k++){
            assert(s->lane[k].count<=NELEM(s->lane[k].plan));
            for(unsigned i=0;i<s->lane[k].count;i++)sketch+=s->lane[k].plan[i].b<0;
        }
    }
    assert(pairs && sketch);
    turn(EN_SELECT,1);draw_movement_frame();assert(!movement_valid && timing_tab==TIMING_HANDOFFS);
    turn(EN_SELECT,-1);draw_movement_frame();assert(movement_valid && !timing_tab);
    test_opening();
    test_pair();
    press(B_EDIT);draw_movement_frame();assert(ambr.page==6 && !movement_valid);
    printf("Movement: %u played pairs, %u planned marks across %u steps. Panel leaves score and deadlines intact.\n",pairs,sketch,last);
}

int main(void)
{
    memset(amb_nor,255,sizeof amb_nor);ui_power_on();fm6_init();amb_init();
    test_score();
    return 0;
}
