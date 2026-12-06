/* SPDX-License-Identifier: GPL-3.0-only */
#define AMB_MAIN unused_tono_main
#define AMB_TEST_PRODUCTION_LIBRARY
#include "amb_native_test.c"
int main(void)
{
    memset(amb_nor,255,sizeof amb_nor);ui_power_on();amb_init();ambr.view=0;
    amb_fixture_scene(AMB_SCENE_GARDEN);
    press(B_GLO);press(B_SCL);assert(ambr.page==6);
    turn(EN_SELECT,-1);assert(amb_journey_style()==WALK_THROUGHLINE);
    ambr.view=3;ambr.slot=0;amb_save();assert(amb_occupied(0));
    amb_fixture_scene(AMB_SCENE_LAST_TRAM);assert(amb_journey_style()==0);
    assert(amb_stage_slot(0));amb_install(&amb_pending);
    assert(amb_journey_style()==WALK_THROUGHLINE);
    for(unsigned role=0;role<8;role++){
        unsigned count=amb_playable_patch_count(role);
        for(unsigned i=0;i<count;i++){
            unsigned p=amb_playable_patch(role,i);
            amb_patch(0,role,p);unsigned next=through_sound(0,1,7);
            if(role==6)assert(next==(unsigned)amb.layer[0].base[P_E0]);
            else assert(next<amb_patch_count(role));
            through_handoff(0,next);
        }
    }
    amb_fixture_scene(AMB_SCENE_GARDEN);
    amb_walk_config()[4]=WALK_THROUGHLINE;
    for(unsigned k=0;k<4;k++)amb.layer[k].generated=0;
    uint8_t roles[4];for(unsigned k=0;k<4;k++)roles[k]=amb.layer[k].role;
    for(unsigned i=0;i<40;i++){lane_clock[1].serial++;amb_change_role();}
    for(unsigned k=0;k<4;k++)assert(amb.layer[k].role==roles[k]);
    /* A performer's edit takes priority over an already planned downbeat. */
    amb_walk_config()[4]=WALK_THROUGHLINE;
    amb_journey_recentre();
    amb_landscape_start();
    amb_journey_phrase(WALK_THROUGHLINE,4);
    unsigned k=0;
    while(k<4 && !(travel.pending_layers&(1u<<k)))k++;
    assert(k<4);
    amb_patch(k,3,0);
    if(through_seats[k].from_role==3 && !through_seats[k].from_patch)amb_patch(k,3,1);
    unsigned edited=amb.layer[k].patch;
    amb_journey_orchestrate(0);
    assert(amb.layer[k].role==3 && amb.layer[k].patch==edited);

    /* A written singer keeps the line, lyrics, and voice across knob turns
     * and automatic role changes in either direction. */
    amb_fixture_scene(AMB_SCENE_SUELA);
    amb_walk_config()[4]=WALK_THROUGHLINE;
    unsigned patch=amb.layer[0].patch;
    uint8_t notes[16];char words[UTA_CAP];
    memcpy(notes,amb.layer[0].notes,sizeof notes);
    memcpy(words,uta_live[0],sizeof words);
    for(unsigned i=0;i<80;i++){
        amb_landscape_turn(i<40?1:-1);
        lane_clock[1].serial++;
        amb_change_role();
    }
    assert(amb_uta(&amb.layer[0]) && amb.layer[0].patch==patch);
    assert(!memcmp(amb.layer[0].notes,notes,sizeof notes));
    assert(!memcmp(uta_live[0],words,sizeof words));
    puts("Throughline panel, save, legacy travel, all starting banks, protected edits and voice scores PASS");
}
