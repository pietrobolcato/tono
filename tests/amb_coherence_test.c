/* SPDX-License-Identifier: GPL-3.0-only */
#define AMB_MAIN unused_amb_main
#include "amb_native_test.c"
static void test_sing(unsigned k)
{
    for(int j=0;j<4;j++){
        dialogue_tick=4*j;
        amb_listen(k,62+((int[]){0,3,7,3})[j],72);
    }
}
int main(void)
{
    memset(amb_nor,255,sizeof amb_nor);ui_power_on();fm6_init();amb_init();
    amb_fixture_scene(AMB_SCENE_GARDEN);ambr.view=0;
    press(B_GLO);press(B_EDIT);
    assert(ambr.view==2 && ambr.page==7 && !timing_tab && !coh_level());
    unsigned before=amb_change(),mem=amb_memory_amount();
    for(int i=0;i<4;i++){
        if(i)turn(EN_K4,1);
        char label[16]={0},value[24]={0};
        amb_knob_value(3,label,value);
        assert(!strcmp(label,"COHERENCE") && !strcmp(value,((const char*[]){"Off","Low","Mid","High"})[i]));
        assert(coh_level()==i && amb_change()==before && amb_memory_amount()==mem);
    }
    turn(EN_K4,1);assert(coh_level()==3);
    press(B_EDIT);turn(EN_K3,-1);assert(coh_level()==3 && amb_memory_amount()==mem-5);
    press(B_HOME);ambr.slot=0;amb_save();
    amb_fixture_scene(AMB_SCENE_GARDEN);assert(!coh_level());
    assert(amb_stage_slot(0));amb_install(&amb_pending);assert(coh_level()==3);
    song.playing=1;amb_prepare();coh_bar(0);test_sing(1);coh_bar(1);
    assert(coh.play && coh.lead==1 && coh.theme.count==4);
    assert(coh_step(1,16));
    coh_bar(2);assert(coh.play && coh.partner<4 && coh.partner!=1);
    assert(coh_step(coh.partner,28));
    amb.layer[1].generated=0;assert(!coh_step(1,29));amb.layer[1].generated=1;
    ambr.solo=2;assert(!coh_step(1,29));ambr.solo=-1;
    amb_controls.reply[1]=1;assert(!coh_step(1,29));amb_controls.reply[1]=0;
    amb_walk_clock(WALK_BARS,0);assert(!coh_step(1,29));coh_bar(2);assert(!coh.play);
    amb_walk_clock(WALK_BARS,1);coh_bar(0);assert(!coh.play);
    test_sing(1);amb_dialogue_clear();coh_bar(1);assert(!coh.play);
    test_sing(1);coh_bar(2);assert(coh.play);amb_dialogue_clear();assert(!coh.play);
    amb.policy.active[2]=AMB_ORCHESTRA;test_sing(1);coh_bar(1);assert(!coh.play);
    printf("Coherence OK: Movement, Memory, save, fresh start, lockstep, manual, solo, replies, Auto off, Orchestra\n");
}
