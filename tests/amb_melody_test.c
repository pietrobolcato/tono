/* SPDX-License-Identifier: GPL-3.0-only */
#define AMB_MAIN unused_amb_main
#include "amb_native_test.c"

static void check_sound_swap(void)
{
    amb_fixture_scene(AMB_SCENE_GARDEN);
    amb_layer_t *l=&amb.layer[0];
    amb_patch(0,0,0);
    l->generated=0;l->notes[0]=61;l->velocity[0]=91;
    amb_controls.melody[0]=AMB_MELODY_DRIFT;
    melody_pass[0].loop=3;melody_pass[0].offset[0]=2;
    ambr.view=1;ambr.page=1;ambr.bank=0;ambr.edit_layer=0;
    ambr.proposal=amb_playable_position(0,amb_bank[0].count+AMBO_PRIS_SLOT);
    assert(amb_sound_picker());
    press(B_REC);
    assert(l->engine==ENGI_AMBO && !l->generated);
    assert(l->notes[0]==61 && l->velocity[0]==91 && amb_melody_note(0,0)==63);
    assert(amb_controls.melody[0]==AMB_MELODY_DRIFT && melody_pass[0].loop==3);
    amb_melody_advance(0);assert(melody_pass[0].loop==4);
    amb_controls.manual_arp[0].enabled=1;amb_controls.manual_arp[0].order=ARP_DOWN;
    amb_patch(0,0,0);
    assert(amb_controls.manual_arp[0].enabled && amb_controls.manual_arp[0].order==ARP_DOWN);
    amb_patch(0,1,0);
    assert(!amb_controls.manual_arp[0].enabled && !amb_controls.melody[0] && !melody_pass[0].loop);
}

int main(void)
{
    memset(amb_nor,255,sizeof amb_nor);
    ui_power_on();amb_init();amb_fixture_scene(0);amb_target(1);
    amb_layer_t *l=&amb.layer[0];
    l->role=3;l->generated=0;l->speed=1;
    memset(l->notes,0,16);
    l->notes[0]=60;l->notes[4]=64;l->notes[8]=67;l->notes[12]=64;
    uint8_t original[16];memcpy(original,l->notes,16);
    ambr.view=0;press(B_SEQ);assert(ambr.view==1 && ambr.page==4);
    press(B_REC);assert(ambr.recording && !l->generated);
    press(B_EDIT);assert(amb_melody_editor() && !ambr.recording);
    press(B_EDIT);assert(!amb_melody_editor() && !l->generated);
    press(B_EDIT);assert(amb_melody_editor());
    press(B_SEQ);assert(l->generated && !ambr.bank);
    press(B_SEQ);assert(!l->generated && !ambr.bank && !memcmp(l->notes,original,16));
    press(B_EDIT);assert(amb_melody_editor());
    for(unsigned mode=1;mode<=3;mode++){
        amb_knob(0,1);
        assert(amb_controls.melody[0]==mode);
        amb_layer_step(0,0,15);
        amb_layer_step(0,1,15);
        assert(melody_pass[0].loop==1);
        amb_layer_step(0,32,15);
        unsigned changed=0;
        for(unsigned i=0;i<16;i++){
            if(!original[i])assert(!amb_melody_note(0,i));
            if(amb_melody_note(0,i)!=original[i])changed++;
        }
        assert(changed==(mode==2?3:1));
        assert(!memcmp(original,l->notes,16));
        if(mode==1)assert(amb_melody_note(0,12)!=original[12]);
        if(mode==2)assert(amb_melody_note(0,0)==original[0]);
        amb_layer_step(0,64,15);
        if(mode<3)for(unsigned i=0;i<16;i++)assert(amb_melody_note(0,i)==original[i]);
    }
    uint8_t heard[16];for(unsigned i=0;i<16;i++)heard[i]=amb_melody_note(0,i);
    press(B_REC);assert(!amb_melody_editor() && !(amb_controls.melody[0]&3));
    assert(memcmp(heard,original,16) && !memcmp(heard,l->notes,16));
    press(B_EDIT);amb_knob(0,2);amb_knob(1,3);
    assert(amb_controls.melody[0]==14);
    ambr.slot=0;amb_save();assert(amb_read_slot(0)>0 && amb_pending_song.compact.melody[0]==14);
    amb_saved_song.compact.schema=9;
    assert(!st_save(amb_object(1),&amb_saved_song,sizeof amb+92));
    assert(amb_read_slot(1)>0 && !amb_pending_song.compact.melody[0]);
    amb_knob(0,-1);amb_knob(1,-3);amb_knob(2,2);
    assert(amb_controls.melody[0]==33);
    amb_melody_advance(0);amb_melody_advance(0);
    assert(!melody_pass[0].offset[0]);
    for(unsigned j=4;j<16;j+=4)assert(melody_pass[0].offset[j]);
    ambr.slot=2;amb_save();assert(amb_read_slot(2)>0 && amb_pending_song.compact.melody[0]==33);
    amb_knob(0,2);amb_melody_advance(0);amb_melody_advance(0);
    struct amb_melody_pass previous=melody_pass[0];
    amb_knob(2,1);assert(!memcmp(&previous,&melody_pass[0],sizeof previous));
    amb_melody_advance(0);assert(!memcmp(previous.offset,melody_pass[0].offset,16));
    amb_pool_set(1);amb.key=11;
    memset(l->notes,0,16);l->notes[1]=1;l->notes[15]=127;
    for(unsigned mode=1;mode<=3;mode++){
        amb_controls.melody[0]=mode;
        memset(&melody_pass[0],0,sizeof melody_pass[0]);
        for(unsigned i=0;i<64;i++){
            amb_melody_advance(0);
            for(unsigned slot=0;slot<16;slot++)if(melody_pass[0].offset[slot]){
                unsigned n=amb_melody_note(0,slot);
                assert(n>=1 && n<=127 && n%12==11);
            }
        }
    }
    amb_knob(0,-3);
    assert(!amb_controls.melody[0] && amb_melody_note(0,1)==1 && amb_melody_note(0,15)==127);
    l->role=4;assert(!amb_melody_editor());
    l->role=5;assert(!amb_melody_editor());
    check_sound_swap();
    puts("Evolve melody: playback modes, manual edits, keep, and old/new song trailers passed.");
    return 0;
}
