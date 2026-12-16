/* SPDX-License-Identifier: GPL-3.0-only */
#define AMB_MAIN unused_tono_main
#include "amb_native_test.c"

int main(void)
{
    memset(amb_nor,255,sizeof amb_nor);
    ui_power_on();amb_init();amb_fixture_scene(AMB_SCENE_GARDEN);
    press(B_GLO);assert(ambr.page==6 && amb_global_index(6)==0);
    assert(amb_global_index(7)==0 && amb_global_index(4)==4);
    for(unsigned i=0;i<NELEM(amb_global_order);i++)assert(amb_global_index(amb_global_order[i])==i);
    turn(EN_K1,2);
    assert(amb_walk_value(1)==2 && amb_walk_value(2)==4 && amb_pace()==3);
    press(B_EDIT);turn(EN_K2,1);press(B_EDIT);
    assert(amb_walk_value(1)==3 && amb_pace()==4);
    turn(EN_K1,-1);assert(amb_walk_value(1)==16 && amb_walk_value(2)==32);
    turn(EN_K1,1);
    /* Browsing keeps the live score and its clock. Only REC stages a handoff. */
    song.playing=1;amb_auto_tick();
    amb_piece_t initial=amb;
    uint32_t due=auto_walk.due;
    turn(EN_ALGO,1);assert(ambr.proposal!=255 && amb_rec_action()==REC_CONFIRM);
    turn(EN_ALGO,1);press(B_HOME);
    assert(ambr.page==6 && ambr.view==2 && ambr.proposal==255 && amb_rec_action()!=REC_CONFIRM);
    assert(!memcmp(&initial,&amb,sizeof amb) && auto_walk.due==due && !travel.chapter);
    turn(EN_ALGO,1);
    unsigned seat=ambr.proposal&3,patch=list_pick.patch;
    press(B_REC);
    assert(ambr.proposal==255 && amb_rec_action()!=REC_CONFIRM && amb_turn_pending());
    assert(amb.layer[seat].patch==initial.layer[seat].patch);
    amb_landscape_bar();assert(amb.layer[seat].patch==patch);
    memset(ambr.handoff,0,sizeof ambr.handoff);memset(ambr.fade_slot,0,sizeof ambr.fade_slot);
    turn(EN_ALGO,-1);assert(ambr.proposal!=255 && list_pick.patch==initial.layer[seat].patch);
    press(B_REC);amb_landscape_bar();assert(amb.layer[seat].patch==initial.layer[seat].patch);
    turn(EN_ALGO,1);assert(ambr.proposal!=255);
    unsigned change=amb_change();turn(EN_K2,-1);assert(amb_change()==change);
    amb.layer[ambr.proposal&3].generated=0;press(B_REC);
    assert(ambr.proposal==255 && !travel.pending_layers);
    press(B_SCL);assert(ambr.page==0);
    turn(EN_ALGO,1);assert(ambr.proposal!=255);press(B_HOME);assert(ambr.proposal==255 && ambr.page==0);
    turn(EN_ALGO,1);unsigned proposed=ambr.proposal;press(B_REC);assert(ambr.chord_q==proposed);
    song.playing=0;amb_fixture_scene(AMB_SCENE_GARDEN);
    press(B_GLO);press(B_EDIT);
    assert(NELEM(timing_names)==2 && !timing_tab);
    for(unsigned t=0;t<4;t++){
        assert(timing_tab==t%2);
        assert(!strcmp(timing_names[timing_tab],t%2?"Handoffs":"Movement"));
        for(unsigned k=0;k<4;k++){
            char label[16]={0},value[24]={0};
            amb_knob_value(k,label,value);
            const char *expected=t%2?(const char*[]){"TAIL TIME","HANDOFF","WRITTEN","AUTO FX"}[k]:amb_walk_labels[k];
            assert(!strcmp(label,expected));
            assert(amb_knob_card(&amb.layer[0],k)==(t%2?H_travel_memory+k:H_count_bars_or_seconds+k));
            if(t%2 && k==3){
                assert(!strcmp(value,"Off"));
                turn(EN_K4,1);amb_knob_value(k,label,value);
                assert(!strcmp(value,"On") && amb_walk_value(0));
                turn(EN_K4,-1);amb_knob_value(k,label,value);
                assert(!strcmp(value,"Off") && amb_walk_value(0));
            }
        }
        turn(EN_SELECT,t<2?1:-1);
    }
    press(B_EDIT);assert(ambr.page==6);press(B_HOME);
    song.playing=1;turn(EN_ALGO,1);
    assert(travel.turn_layer && travel.pending_layers==(1u<<(travel.turn_layer-1)));
    assert(amb_turn_pending());
    unsigned k=travel.turn_layer-1;
    unsigned next=through_seats[k].next,old=amb.layer[k].patch;
    assert(next!=old);
    amb_landscape_bar();
    assert(amb.layer[k].patch==next && !amb_turn_pending());
    memset(ambr.handoff,0,sizeof ambr.handoff);memset(ambr.fade_slot,0,sizeof ambr.fade_slot);
    turn(EN_ALGO,-1);
    assert(travel.turn_layer==k+1 && reprise.back && travel.origin[k].patch==old);
    amb_landscape_bar();assert(amb.layer[k].patch==old);
    song.playing=0;amb_fixture_scene(AMB_SCENE_SOLAR_OCHRE);
    song.playing=1;turn(EN_ALGO,1);
    assert(!travel.turn_layer && !travel.pending_layers && amb_turn_pending());
    amb_walk_t saved=travel.walk;
    amb_walk_t copy=saved;
    unsigned chord=amb_travel_chord(&copy);
    assert(chord!=travel.turn_chord && travel.turn_chord==amb.chord);
    for(int i=0;i<8;i++)amb_turn_footer();
    assert(!memcmp(&saved,&travel.walk,sizeof saved));
    amb_landscape_bar();assert(!amb_turn_pending() && amb.chord==chord);
    song.playing=0;turn(EN_ALGO,1);assert(!amb_turn_pending());
    puts("Movement and Handoffs, help bindings, manual preview and sound return PASS");
}
