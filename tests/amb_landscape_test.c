/* SPDX-License-Identifier: GPL-3.0-only */
#define AMB_MAIN unused_main
#include "amb_native_test.c"
static void preserve_open_editor(void)
{
    amb_fixture_scene(AMB_SCENE_GARDEN);
    amb_walk_config()[4]=0;memset(&travel,0,sizeof travel);
    song.playing=1;ambr.view=1;ambr.page=6;ambr.edit_layer=0;
    amb_layer_t edited=amb.layer[0],other=amb.layer[1];
    amb_landscape_turn(9);
    ambr.view=0; /* Close between the scheduled move and its downbeat. */
    for(unsigned i=0;i<50;i++)amb_landscape_colour(0);
    for(unsigned i=0;i<4;i++)amb_landscape_bar();
    assert(!memcmp(&amb.layer[0],&edited,sizeof edited));
    assert(memcmp(&amb.layer[1],&other,sizeof other));
    amb_landscape_turn(-18);
    amb_landscape_colour(0);amb_landscape_bar();
    assert(memcmp(&amb.layer[0],&edited,sizeof edited));

    amb_fixture_scene(AMB_SCENE_GARDEN);
    amb_walk_config()[4]=2;memset(&travel,0,sizeof travel);
    ambr.view=0;amb_landscape_turn(3);
    unsigned affected=(unsigned)__builtin_ctz(travel.pending_layers);
    ambr.view=1;ambr.edit_layer=affected;
    edited=amb.layer[affected];
    for(unsigned i=0;i<4;i++)amb_landscape_bar();
    ambr.view=0;amb_landscape_bar();
    assert(!memcmp(&amb.layer[affected],&edited,sizeof edited));
    song.playing=0;
}
static void toggle_sound_lock(void)
{
    fm1_in.buttons|=1u<<panel.btn[B_HOME];
    amb_input();
    press(B_PLAY);
    fm1_in.buttons&=~(1u<<panel.btn[B_HOME]);
    amb_input();
}
static void persistent_sound_lock(void)
{
    amb_fixture_scene(AMB_SCENE_GARDEN);
    song.playing=1;ambr.view=0;amb_target(1);transport_req=0;
    amb_walk_config()[4]=0;memset(&travel,0,sizeof travel);
    amb_layer_t before=amb.layer[0],other=amb.layer[1];
    toggle_sound_lock();
    assert(amb_sound_locks()==1 && !transport_req && song.playing);
    amb_landscape_turn(9);
    for(unsigned i=0;i<50;i++)amb_landscape_colour(0);
    for(unsigned i=0;i<4;i++)amb_landscape_bar();
    assert(!memcmp(&amb.layer[0],&before,sizeof before));
    assert(memcmp(&amb.layer[1],&other,sizeof other));
    lane_clock[1].serial=0;amb_change_role();
    assert(!memcmp(&amb.layer[0],&before,sizeof before));
    song.playing=0;ambr.view=3;ambr.slot=0;ambr.overwrite=1;amb_save();
    amb_fixture_scene(AMB_SCENE_GARDEN);
    assert(!amb_sound_locks());
    assert(amb_recall(0) && amb_sound_locks()==1);
    ambr.view=0;amb_target(1);
    toggle_sound_lock();
    assert(!amb_sound_locks() && !transport_req);
    amb_landscape_turn(-9);
    assert(memcmp(&amb.layer[0],&before,sizeof before));
}
int main(void)
{
    memset(amb_nor,255,sizeof amb_nor);ui_power_on();amb_init();
    preserve_open_editor();persistent_sound_lock();
    for(unsigned style=0;style<4;style++){
        amb_fixture_scene(AMB_SCENE_GARDEN);
        amb_controls.walk[4]=style;
        for(unsigned i=0;i<120;i++){
            amb_layer_t before[4];memcpy(before,amb.layer,sizeof before);
            amb_landscape_turn(i%7?1:-1);
            assert(amb_valid(&amb) && travel.chapter==i+1 && through_abs(travel.wanted)<=12);
            unsigned swaps=0;
            for(int k=0;k<4;k++)swaps+=before[k].patch!=amb.layer[k].patch;
            assert(swaps<=1);
        }
    }
    puts("Live locks, editor priority and one change per turn PASS");
}
