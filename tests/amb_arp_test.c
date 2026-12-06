/* SPDX-License-Identifier: GPL-3.0-only */
#define AMB_MAIN unused_amb_main
#include "amb_native_test.c"

static void arp_fixture(void)
{
    amb_fixture_scene(AMB_SCENE_GARDEN);
    amb_patch(0,2,9);
    amb_prepare();amb_render(CTL);
    ambr.target=1;ambr.edit_layer=0;ambr.view=1;ambr.page=4;ambr.bank=0;
    amb.layer[0].mode=4;amb.layer[0].generated=1;amb.layer[0].speed=0;
    amb_knob(0,1);
    assert(amb_arp_active(&amb.layer[0]) && amb_valid(&amb));
    int notes[]={60,64,67,71};memcpy(ambr.voicing,notes,sizeof notes);
}

static void event(unsigned step,unsigned mask,unsigned pitch)
{
    amb_layer_step(0,step,mask);
    if(ambr.recent[0][step&15]!=pitch)fprintf(stderr,"step=%u got=%u expected=%u engine=%u/%u handoff=%u src=%u source clock=%u\n",step,ambr.recent[0][step&15],pitch,trk[0].engine,amb.layer[0].engine,ambr.handoff[0],amb_controls.arp[0].source,amb_controls.arp[0].layer_time);
    assert(ambr.recent[0][step&15]==pitch);
    if(pitch)assert(ambr.held_n[0]==1 && ambr.held[0][0]==pitch);
}

int main(void)
{
    memset(amb_nor,255,sizeof amb_nor);ui_power_on();amb_init();arp_fixture();
    event(0,0,60);
    assert(ambr.off[0]==(FS*60u/(4u*amb.global[G_BPM]))*60u/100u);
    event(1,0,64);
    ambr.voicing[2]=68;event(2,0,68);event(3,0,71);
    amb_knob(2,2);amb_knob(3,1);
    unsigned cycle[]={60,64,68,71,72,76,80,83,80,76,72,71,68,64,60};
    for(unsigned i=0;i<NELEM(cycle);i++)event(i,0,cycle[i]);
    press(B_ARP);assert(!ambr.bank && amb_arp_active(&amb.layer[0]));
    press(B_EDIT);assert(ambr.bank && amb_arp_active(&amb.layer[0]));
    press(B_ARP);assert(ambr.bank && amb_arp_active(&amb.layer[0]));
    amb_knob(3,2);
    char label[16],value[24];
    amb_knob_value(3,label,value);
    assert(!strcmp(label,"ORDER") && !strcmp(value,"Dn/Up"));
    const unsigned descending[]={83,80,76,72,71,68,64,60,64};
    for(unsigned i=0;i<NELEM(descending);i++)event(i,0,descending[i]);
    amb_knob(3,1);
    unsigned seen=0;
    for(unsigned i=0;i<64;i++){
        amb_layer_step(0,i,0);
        unsigned n=ambr.recent[0][i&15],j=0;
        while(j<8 && n!=descending[j])j++;
        assert(j<8);seen|=1u<<j;
    }
    assert(seen==255);
    press(B_EDIT);amb_knob_value(2,label,value);
    assert(!strcmp(label,"ORDER") && !strcmp(value,"Random"));
    press(B_EDIT);amb_knob(3,-3);
    amb_knob(0,1);amb_knob(1,1);
    event(0,1,0);
    fm1_in.notes=1u<<7;host_notes=fm1_in.notes;amb_input();
    fm1_in.notes|=1;host_notes=1;amb_input();
    event(1,0,0);event(2,1,53);event(3,1,60);
    fm1_in.notes=0;amb_input();event(4,1,0);
    amb_knob(0,1);
    fm1_in.notes=1u<<7;host_notes=fm1_in.notes;amb_input();
    fm1_in.notes|=1;host_notes=1;amb_input();fm1_in.notes=0;amb_input();
    press(B_EDIT);amb_knob(2,1);amb_knob(3,-1);
    event(0,1,60);event(1,1,53);
    fm1_in.notes=1u<<4;host_notes=fm1_in.notes;amb_input();
    fm1_in.notes=0;amb_input();event(2,1,57);
    press(B_EDIT);assert(ambr.bank);
    press(B_SEQ);assert(!amb.layer[0].generated && !ambr.bank);
    amb.layer[0].notes[0]=72;
    press(B_SEQ);assert(amb_arp_active(&amb.layer[0]) && amb.layer[0].notes[0]==72);
    ambr.view=3;ambr.slot=0;song.playing=0;amb_save();
    assert(amb_stage_slot(0));amb_install(&amb_pending);amb_render(FS);event(3,1,57);
    assert(amb_trailer_bytes[9]==96);

    /* A real queued harmony edit reaches the arpeggio at the next downbeat. */
    arp_fixture();amb.policy.active[0]=1;
    event(0,0,60);ambr.chord_q=3;ambr.step=16;amb_step();
    uint8_t chord[24];unsigned n=amb_arp_pitches(0,chord,1);
    assert(amb.chord==3 && n>=3 && ambr.held[0][0]==chord[1]);

    /* Capture the rhythm actually heard. The previous manual bass slides
       and the speed remembered for Steady must not change its timing. */
    song.playing=0;amb_fixture_scene(0);amb_patch(0,3,0);
    amb.layer[0].mode=AMB_ARP;amb.layer[0].generated=1;amb.layer[0].speed=3;
    amb.layer[0].drums[3]=0xffff;amb_controls.arp[0].layer_time=1;
    amb_prepare();amb_render(CTL);ambr.view=1;ambr.page=4;ambr.edit_layer=0;ambr.bank=1;
    for(unsigned i=0;i<16;i++)amb_layer_step(0,i,(i%3==1));
    press(B_REC);
    assert(!amb.layer[0].generated && !ambr.bank && ambr.recording);
    assert(amb.layer[0].speed==0 && !amb.layer[0].drums[3]);
    for(unsigned i=0;i<16;i++)assert((amb.layer[0].notes[i]!=0)==(i%3==1));
    song.playing=0;
    for(unsigned scene=AMB_SCENE_GLASS_LANDING;scene<=AMB_SCENE_NIGHT_BUS;scene++){
        ambr.view=0;ambr.piece_preview=scene;amb_rec();
        assert(amb_arp_active(&amb.layer[0]) && amb_valid(&amb));
        amb_arp_t original=amb_controls.arp[0];
        assert(original.order==(scene==AMB_SCENE_NIGHT_BUS?ARP_DOWN:ARP_UP_DOWN));
        assert(original.layer_time==(scene==AMB_SCENE_NIGHT_BUS));
        ambr.view=3;ambr.slot=1;ambr.overwrite=1;amb_save();
        amb_factory(AMB_SCENE_GARDEN);
        assert(amb_controls.arp[0].order==ARP_UP);
        assert(amb_recall(1) && !memcmp(&original,&amb_controls.arp[0],sizeof original));
    }
    puts("Arp controls, live harmony, two-octave Up/Dn, rhythm, held/latch, manual and save/recall PASS");
}
