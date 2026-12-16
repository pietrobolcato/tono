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
static void audition_fx(void)
{
    amb_fixture_scene(AMB_SCENE_GARDEN);
    song.playing=1;ambr.view=0;amb_landscape_start();
    amb_fx_switch(1);
    amb_piece_t stored=amb;
    amb_song_controls_t settings=amb_controls;
    trk[1].p[P_REV]=0;
    reprise.stage=RP_LIFT;journey.energy=3;
    for(int i=0;i<6000;i++)amb_control_tick();
    assert(amb_trem_audio[0].depth>30);
    assert(!amb_trem_audio[2].depth && !amb_trem_audio[3].depth);
    reprise.stage=RP_SPACE;journey.energy=-3;
    for(int i=0;i<8000;i++)amb_control_tick();
    assert(amb_trem_audio[0].depth<5 && trk[1].p[P_REV]>80);
    unsigned shelves=0;
    for(unsigned k=0;k<4;k++)shelves+=journey_fx.layer[k].tilt!=0;
    assert(shelves<=1);
    assert(!memcmp(&stored,&amb,sizeof amb) && !memcmp(&settings,&amb_controls,sizeof settings));
    amb.layer[3].reserved=0xa2; /* lock bells */
    for(int i=0;i<6000;i++)amb_control_tick();
    assert(!journey_fx.layer[1].active && journey_fx.layer[0].active);
    amb_walk_clock(WALK_BARS,0);
    for(int i=0;i<6000;i++)amb_control_tick();
    assert(!journey_fx.active && amb_fx_enabled());
    amb_walk_clock(WALK_BARS,1);
    amb_controls.trem[0]=(amb_trem_t){.depth=19,.rate=3};
    reprise.stage=RP_LIFT;
    for(int i=0;i<6000;i++)amb_control_tick();
    assert(amb_trem_audio[0].depth==19 && amb_trem_audio[0].rate==3);
    amb_fx_switch(0);
    for(int i=0;i<6000;i++)amb_control_tick();
    assert(!journey_fx.active);
    song.playing=0;
}
int main(void){
    memset(amb_nor,255,sizeof amb_nor);ui_power_on();fm6_init();amb_init();
    audition_fx();
    amb_fixture_scene(AMB_SCENE_SOLAR_OCHRE);
    ambr.view=2;ambr.page=6;
    char label[16],value[24];
    amb_knob_value(0,label,value);assert(!strcmp(label,"PACE"));
    amb_knob_value(2,label,value);assert(!strcmp(value,"55%"));
    assert(amb_walk_value(0) && amb_change()==2);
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
