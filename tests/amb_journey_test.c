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
static void arc_test(void)
{
    amb_fixture_scene(AMB_SCENE_DREAM_BLAST);
    amb_journey_adjust(1,3);amb_journey_adjust(3,1);
    amb_landscape_start();
    for(unsigned run=0;run<64;run++){
        journey.seed=amb_hash(run);
        compass_move_t m={0};
        unsigned peaks=0,releases=0;int growing=1;
        for(int i=1;i<=90;i++){
            int before=m.energy;
            compass_advance(&m,i,1);
            assert(m.energy>=-4 && m.energy<=4);
            assert(through_abs(m.energy-before)<=3);
            if(growing && m.energy>=3){peaks++;growing=0;}
            if(!growing && m.energy<=-3){releases++;growing=1;}
        }
        assert(peaks>=4 && releases>=4);
    }
    /* Quieter passages leave support for an audible foreground. */
    for(int i=0;i<4;i++)amb.layer[i].generated=1;
    journey.energy=-4;travel.chapter=12;reprise.stage=RP_SPACE;
    reprise_mix();
    unsigned quiet=0;
    for(int i=0;i<4;i++)quiet+=through_seats[i].depth>=60;
    assert(quiet && quiet<=2);
    journey.energy=4;reprise.stage=RP_LIFT;reprise_mix();
    for(int i=0;i<4;i++)assert(through_seats[i].depth<40);
}

static void expression_test(void)
{
    song.playing=0;amb_fixture_scene(AMB_SCENE_DREAM_BLAST);
    amb_journey_adjust(1,3);amb_journey_adjust(3,1);
    song.playing=1;amb_landscape_start();
    unsigned k=2;
    amb_layer_t *l=&amb.layer[k];l->generated=1;
    unsigned filter=l->lfo_depth,pan=amb_controls.second[k].depth;
    assert(filter==29 && pan==36 && l->base[P_GLIDE]==43);
    amb_layer_t next=*l;next.base[P_GLIDE]=0;next.patch=1+(l->patch==1);
    reprise_voice(k,&next);assert(!l->base[P_GLIDE]);
    reprise.stage=RP_SPACE;journey.energy=-4;reprise.away=1u<<k;
    ambr.handoff[k]=0;amb_fx_switch(0);
    for(int i=0;i<100;i++)journey_fx_tick(k);
    assert(!expression[k].soften[0]);
    amb_fx_switch(1);
    for(int i=0;i<600;i++)journey_fx_tick(k);
    /* A slow filter and slow pan need less room than a pitched grain,
     * a hard tremolo, a fast filter or a long, loud echo. */
    assert(amb_expression_depth(k,0,filter)>filter/2);
    assert(amb_expression_depth(k,1,pan)>pan*3/4);
    assert(l->lfo_depth==filter && amb_controls.second[k].depth==pan);
    l->base[P_LRATE]=119;l->lfo_depth=89;
    amb.grain[k][0]=85;amb.grain[k][2]=-7;
    amb_controls.trem[k]=(amb_trem_t){.depth=82,.rate=28,.shape=2};
    l->base[P_DLY]=104;amb.global[G_DFDBK]=85;amb.global[G_DMIX]=120;
    l->base[P_CHOR]=82;l->base[P_REV]=90;l->base[P_DIST]=80;
    amb.global[G_RSIZE]=110;amb.global[G_CDEPTH]=100;
    amb_base_revision[k]++;
    for(int i=0;i<900;i++)journey_fx_tick(k);
    amb_control_slot=4;amb_prepare();
    assert(amb_expression_depth(k,0,89)<35 && amb_expression_depth(k,1,pan)>pan*3/4);
    assert(amb_trem_audio[k].depth<36 && amb_grain_controls[k][0]<35);
    assert(trk[k].p[P_DLY]<60 && trk[k].p[P_DIST]<70);
    assert(trk[k].p[P_CHOR]<76 && trk[k].p[P_REV]<90);
    assert(amb.grain[k][0]==85 && amb_controls.trem[k].depth==82 && l->base[P_DLY]==104);
    amb.global[G_DMIX]=0;
    for(int i=0;i<500;i++)journey_fx_tick(k);
    assert(!expression[k].soften[EX_DELAY]);
    amb.global[G_DMIX]=120;
    reprise.stage=RP_RETURN;
    for(int i=0;i<500;i++)journey_fx_tick(k);
    assert(expression[k].soften[0]); /* a phrase alone cannot restore the insert */
    l->patch=travel.origin[k].patch;
    for(int i=0;i<500;i++)journey_fx_tick(k);
    assert(!expression[k].soften[0]);
    amb_prepare();
    assert(amb_trem_audio[k].depth==82 && amb_expression_depth(k,0,89)==89);
    assert(amb_grain_controls[k][0]>=85);
    l->patch=next.patch;
    reprise.stage=RP_LIFT;
    for(int i=0;i<300;i++)journey_fx_tick(k);
    assert(expression[k].soften[0]);
    ambr.view=1;ambr.page=3;ambr.edit_layer=k;ambr.bank=0;
    amb_knob(2,1);
    ambr.page=5;ambr.fx=5;amb_knob(0,1);
    ambr.view=0;
    for(int i=0;i<500;i++)journey_fx_tick(k);
    assert(!expression[k].soften[EX_GRAIN] && expression[k].soften[EX_TREM]);
    assert(expression[k].soften[1]); /* untouched LFO remains independent */
    assert(!expression[k].soften[0]);
    expression[k].glide_edit=1;l->base[P_GLIDE]=24;
    reprise_voice(k,&next);assert(l->base[P_GLIDE]==24);
    song.playing=0;amb_fixture_scene(AMB_SCENE_DREAM_BLAST);
    assert(!expression[k].glide_edit && !expression[k].lfo_edit);
}

int main(void){
    memset(amb_nor,255,sizeof amb_nor);ui_power_on();fm6_init();amb_init();
    arc_test();expression_test();
    audition_fx();
    amb_fixture_scene(AMB_SCENE_SOLAR_OCHRE);
    ambr.view=2;ambr.page=6;
    char label[16],value[24];
    amb_knob_value(0,label,value);assert(!strcmp(label,"PACE"));
    amb_knob_value(2,label,value);assert(!strcmp(value,"85%"));
    assert(amb_walk_value(0) && amb_change()==3);
    amb_knob(3,-1);amb_knob(0,-1);amb_knob(2,99);
    assert(!amb_walk_value(0) && amb_pace()==2 && amb_memory_amount()==100);
    amb_knob(3,1);amb_knob(2,-99);assert(!amb_memory_amount());
    ambr.view=0;amb_landscape_start();
    journey_scene();
    assert(amb.layer[0].generated && amb.layer[1].generated);
    amb_set_generated(0,0);journey_scene();assert(!amb.layer[0].generated);
    for(unsigned i=0;i<AMB_PICKER_SONGS;i++)soak(i<2?AMB_SCENE_GARDEN+i:i-2+AMB_SCENE_LAST_TRAM);
    puts("Journey factory catalogue, manual priority and mid-set save PASS");
}
