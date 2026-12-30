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
    assert(coh_step(coh.partner,24));
    assert(coh_step(coh.partner,28));
    assert(reprise.cell.count==3 && reprise.cell.notes[1]==69 && reprise.cell.offset[2]==8);
    amb.layer[1].generated=0;assert(!coh_step(1,29));amb.layer[1].generated=1;
    ambr.solo=2;assert(!coh_step(1,29));ambr.solo=-1;
    amb_controls.reply[1]=1;assert(!coh_step(1,29));amb_controls.reply[1]=0;
    amb_walk_clock(WALK_BARS,0);assert(!coh_step(1,29));coh_bar(2);assert(!coh.play);
    amb_walk_clock(WALK_BARS,1);coh_bar(0);assert(!coh.play);
    test_sing(1);amb_dialogue_clear();coh_bar(1);assert(!coh.play);
    test_sing(1);coh_bar(2);assert(coh.play);amb_dialogue_clear();assert(!coh.play);
    /* A line that only moves once per bar should be heard as a whole.
     * An unchanging pedal cannot fill the theme slot. */
    for(int b=0;b<3;b++){
        dialogue_tick=b*16;amb_listen(0,55,72);amb_listen(1,60+2*b,76);
        coh_bar(b+1);
    }
    assert(coh.play && coh.lead==1 && coh.theme.count==3);
    assert(coh_step(1,48));coh_bar(4);assert(coh_step(1,64));
    amb_dialogue_clear();
    /* Read a fixed written line without ever taking its track. */
    amb.layer[1].generated=0;amb.layer[1].speed=0;
    test_sing(1);coh_bar(1);
    assert(coh.play && coh.lead==1 && coh.partner<4 && !coh_step(1,16));
    coh_bar(2);assert(coh_step(coh.partner,36));
    amb_dialogue_clear();
    amb.layer[1].generated=1;
    /* Protected parts keep their own jobs, even as arrangements change. */
    amb.layer[1].base[P_MUTE]=1;assert(!coh_source(1));amb.layer[1].base[P_MUTE]=0;
    uint8_t locks=amb.layer[3].reserved;
    amb.layer[3].reserved=0xa2;assert(!coh_source(1));amb.layer[3].reserved=locks;
    unsigned old_mode=amb.layer[1].mode;
    amb.layer[1].mode=AMB_ARP;assert(!coh_source(1));amb.layer[1].mode=old_mode;
    amb.layer[1].generated=0;amb_controls.manual_arp[1].enabled=1;
    assert(!coh_source(1));amb_controls.manual_arp[1].enabled=0;
    amb.layer[1].generated=1;
    /* An accented riff can lead in any chair, including the last one. */
    amb_patch(3,3,11);amb.layer[3].generated=1;
    amb.layer[3].speed=0;ambr.recent_slide[3]=1u<<7;
    for(int j=0;j<10;j++){
        dialogue_tick=j;amb_listen(3,48+(j%4)*2,j%4?72:107);
    }
    coh_bar(1);assert(coh.play && coh.lead==3 && coh.partner!=3);
    assert(coh.theme.offset[0]==2 && coh.theme.offset[7]==9);
    assert(coh.theme.accent[5]==(128|72) && coh.theme.accent[6]==107);
    assert(!coh_step(3,16) && coh_step(3,18));amb.layer[3].generated=0;assert(!coh_step(3,19));
    amb_dialogue_clear();
    /* The old High is Mid. Its three passes stay solo / shared tail / full.
     * At High the two players lock earlier and have a fourth pass. */
    ambr.view=2;ambr.page=7;timing_tab=0;
    amb_knob(3,-1);assert(coh_level()==2);
    test_sing(1);coh_bar(1);assert(coh.play==1 && coh.from==4);
    coh_bar(2);assert(coh.play==2 && coh.from==1);
    coh_bar(3);assert(coh.play==3 && coh.from==0);
    coh_bar(4);assert(!coh.play);
    amb_dialogue_clear();amb_knob(3,1);assert(coh_level()==3);
    test_sing(1);coh_bar(1);assert(coh.play==3 && !coh.from);
    coh_bar(2);assert(coh.play && !coh.from);
    coh_bar(3);assert(coh.play && !coh.from);
    coh_bar(4);assert(coh.play==2 && coh.from==1);
    coh_bar(5);assert(!coh.play);
    amb_dialogue_clear();
    /* A pedal by itself cannot earn a repeat. */
    for(unsigned bar=0;bar<8;bar++){
        for(unsigned j=0;j<16;j++){dialogue_tick=bar*16+j;amb_listen(1,60,72);}
        coh_bar(bar+1);assert(!coh.play);
    }
    amb.policy.active[2]=AMB_ORCHESTRA;test_sing(1);coh_bar(1);assert(!coh.play);
    printf("Coherence OK: Movement, Memory, save, fresh start, lockstep, manual, solo, replies, Auto off, Orchestra\n");
}
