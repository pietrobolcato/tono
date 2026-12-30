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
    assert(host_screen[78*240+MOVE_X-64/5]==gold);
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
