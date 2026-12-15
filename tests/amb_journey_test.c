/* SPDX-License-Identifier: GPL-3.0-only */
#define AMB_MAIN unused_tono_main
#define AMB_TEST_PRODUCTION_LIBRARY
#include "amb_native_test.c"

/* Control-clock soak. No audio or emulated CPU claims from this test. */
static void soak(unsigned scene)
{
    song.playing=0;amb_fixture_scene(scene);
    ambr.view=0;ambr.step=0;
    unsigned changed=0,cp_visits=0,leaves=0,prior=0;
    amb_layer_t first[4];memcpy(first,amb.layer,sizeof first);
    unsigned bars=10*60*amb.global[G_BPM]/4;
    song.playing=1;
    for(unsigned b=0;b<bars;b++){
        ambr.step=b*16;
        fm1_ms+=240000/amb.global[G_BPM];
        amb_auto_tick();
        if(travel.ready)amb_landscape_bar();
        amb_ensemble_downbeat();cp_tick(ambr.step);
        unsigned active=amb.policy.active[1]==AMB_COUNTERPOINT;
        cp_visits+=active && !prior;leaves+=!active && prior;prior=active;
        for(unsigned i=0;i<4;i++){
            ambr.handoff[i]=ambr.fade_slot[i]=0;
            assert(!memcmp(first[i].notes,amb.layer[i].notes,16));
            assert(!memcmp(first[i].velocity,amb.layer[i].velocity,16));
            if(first[i].patch!=amb.layer[i].patch || first[i].role!=amb.layer[i].role)changed|=1u<<i;
        }
        assert(amb_valid(&amb));
        if(b==bars/3 && scene==AMB_SCENE_SOLAR_OCHRE){
            /* Capture what is playing, allow later changes, then commit. */
            ambr.slot=0;ambr.overwrite=1;amb_save();
            assert(amb_save_slot);
        }
    }
    song.playing=0;
    if(scene>=AMB_SCENE_SOLAR_BLUE_HOUR)assert(cp_visits && leaves);
    printf("scene %u bars %u decisions %u swaps mask %x counterpoint %u exits %u\n",scene,bars,travel.chapter,changed,cp_visits,leaves);
    if(scene==AMB_SCENE_SOLAR_OCHRE){
        assert(changed==15);
        amb_piece_t saved=amb_snapshot;
        amb_commit_snapshot();
        assert(amb_recall(0) && !travel.ready);
        assert(!memcmp(saved.layer,amb.layer,sizeof saved.layer));
        assert(!memcmp(saved.global,amb.global,sizeof saved.global));
        assert(!memcmp(&saved.policy,&amb.policy,sizeof saved.policy));
    }
}
int main(void){
    memset(amb_nor,255,sizeof amb_nor);ui_power_on();fm6_init();amb_init();
    amb_fixture_scene(AMB_SCENE_SOLAR_OCHRE);
    ambr.view=2;ambr.page=6;
    char label[16],value[24];
    amb_knob_value(0,label,value);assert(!strcmp(label,"PACE"));
    amb_knob_value(2,label,value);assert(!strcmp(value,"55%"));
    assert(amb_walk_value(0) && amb_roam_lane(0) && amb_roam_lane(1));
    amb_knob(3,-1);amb_knob(0,1);amb_knob(2,99);
    assert(!amb_walk_value(0) && amb_pace()==2 && amb_memory_amount()==100);
    amb_knob(3,1);amb_knob(2,-99);assert(!amb_memory_amount());
    ambr.view=0;amb_landscape_start();
    journey_scene();
    assert(amb.layer[0].generated && amb.layer[1].generated);
    amb_set_generated(0,0);journey_scene();assert(!amb.layer[0].generated);
    for(unsigned i=0;i<AMB_PICKER_SONGS;i++)soak(i<2?AMB_SCENE_GARDEN+i:i-2+AMB_SCENE_LAST_TRAM);
    puts("Journey factory catalogue, manual priority and mid-set save PASS");
}
