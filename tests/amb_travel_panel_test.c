/* SPDX-License-Identifier: GPL-3.0-only */
#define AMB_MAIN unused_tono_main
#include "amb_native_test.c"

int main(void)
{
    memset(amb_nor,255,sizeof amb_nor);
    ui_power_on();amb_init();amb_fixture_scene(AMB_SCENE_GARDEN);
    press(B_GLO);press(B_SCL);press(B_EDIT);
    assert(NELEM(timing_names)==2 && !timing_tab);
    for(unsigned t=0;t<4;t++){
        assert(timing_tab==t%2);
        assert(!strcmp(timing_names[timing_tab],t%2?"Handoffs":"Movement"));
        for(unsigned k=0;k<4;k++){
            char label[16]={0},value[24]={0};
            amb_knob_value(k,label,value);
            const char *expected=t%2?(const char*[]){"TAIL TIME","HANDOFF","WRITTEN",""}[k]:amb_walk_labels[k];
            assert(!strcmp(label,expected));
            assert(amb_knob_card(&amb.layer[0],k)==(t%2?(k==3?0:H_travel_memory+k):H_count_bars_or_seconds+k));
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
