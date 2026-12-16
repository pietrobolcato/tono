/* SPDX-License-Identifier: GPL-3.0-only */
#define AMB_MAIN unused_tono_main
#define AMB_TEST_PRODUCTION_LIBRARY
#include "amb_native_test.c"

/* Drive the real memory bank with distinct motifs. Check forgetting,
 * delayed recall, retired flags, style migration and a deliberate return. */
int main(void)
{
    memset(amb_nor,255,sizeof amb_nor);ui_power_on();fm6_init();amb_init();
    amb_fixture_scene(AMB_SCENE_GARDEN);ambr.view=0;
    amb_landscape_start();amb_notices.travel=1;
    unsigned echoes=0;
    for(unsigned pass=0;pass<2;pass++){
        amb.policy.memory=J_MEMORY+20*pass;
        for(unsigned n=0;n<320;n++){
            ambr.step=n*16*8;
            if(!journey.recall)reprise.cell=(amb_cell_t){3,{48+n%24,60,62},{0,5,10},{75,77,74},1};
            reprise_plan(0);reprise_commit(0);
            if(journey.recall){
                assert(pass && reprise.cell.count==3 && reprise.cell.offset[2]==10);
                echoes++;
            }
            assert(journey.head<8 && journey.count<=8 && amb_valid(&amb));
        }
        assert(journey.count==8);
        unsigned distinct=0;
        for(unsigned i=0;i<8;i++)distinct|=1u<<(journey.phrases[i].notes[0]-48);
        assert(__builtin_popcount(distinct)>=4);
    }
    assert(echoes>20 && echoes<110);
    amb_notices.travel=0;amb.policy.memory=J_MEMORY;
    amb_landscape_turn(-1);assert(journey.recall && reprise.stage==RP_RETURN);
    amb.policy.memory|=32; /* retired pattern opt-out */
    ambr.view=3;ambr.slot=0;amb_save();
    amb_fixture_scene(AMB_SCENE_GARDEN);
    assert(amb_recall(0) && !amb_memory_amount());
    assert(!travel.ready);
    /* No retired pattern or role setting opts a saved piece into Auto FX. */
    for(unsigned old=0;old<32;old++){
        if((old&16) && !(old&4))continue;
        amb_controls.walk[5]=old;
        assert(!amb_fx_enabled());
    }
    amb_controls.walk[5]=7;
    ambr.view=2;ambr.page=7;timing_tab=TIMING_HANDOFFS;
    amb_knob(3,1);
    assert(amb_fx_enabled() && (amb_controls.walk[5]&3)==3);
    amb_knob(3,1);
    assert(amb_fx_enabled());
    ambr.slot=1;amb_save();
    amb_fixture_scene(AMB_SCENE_GARDEN);
    assert(amb_fx_enabled() && amb_memory_amount()==85);
    assert(amb_recall(1) && amb_fx_enabled());
    assert(!amb_memory_amount() && (amb_controls.walk[5]&3)==3);
    amb_knob(3,-1);
    assert(!amb_fx_enabled());
    /* A saved custom Journey and Handoffs override all eight factory values. */
    amb_controls.walk[5]=1;
    amb.release_ms=6000;amb_journey_adjust(0,-2);amb_journey_adjust(1,-1);
    amb_journey_adjust(3,-1);
    ambr.slot=2;amb_save();
    amb_fixture_scene(AMB_SCENE_SOLAR_OCHRE);
    assert(amb_recall(2) && !amb_fx_enabled() && !amb_crossfade());
    assert(!amb_walk_value(0) && amb_pace()==1 && amb_change()==2 && !amb_memory_amount());
    assert(amb.release_ms==6000 && !(amb_controls.walk[5]&2));
    for(unsigned i=0;i<4;i++){
        amb_stage_factory(AMB_SCENE_SOLAR_OCHRE);
        amb_pending.policy.memory=MEM_TAG|MEM_ROAM|4;
        amb_pending_song.compact.walk[4]=i;
        amb_pending_song.compact.walk[5]|=2;
        amb_install(&amb_pending);
        assert(amb_memory_amount()==55);
        assert(!(amb_controls.walk[5]&2));
    }
    puts("Phrase archive, zero memory, manual revisit, retired flags and legacy migration PASS");
}
