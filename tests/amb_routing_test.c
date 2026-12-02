/* SPDX-License-Identifier: GPL-3.0-only */
#define AMB_MAIN unused_amb_native_main
#include "amb_native_test.c"

static void settle(void)
{
    for(unsigned n=0;n<300;n++)amb_prepare();
}

static void check_random_rate(void)
{
    amb_fixture_scene(0);
    press(B_HOME);amb_target(1);
    press(B_LFO);if(amb_second_editor())press(B_LFO);assert(!amb_second_editor());
    amb_layer_t *l=&amb.layer[0];
    l->base[P_LRATE]=60;
    unsigned depth=l->lfo_depth, destination=l->lfo_dest;
    press(B_EDIT);
    assert(ambr.page==3 && ambr.bank);
    amb_knob(0,1);
    assert(l->base[P_LRATE]==amb_rate_range(48,72));
    amb_knob(1,100);
    assert(l->base[P_LRATE]==amb_rate_range(72,72));
    amb_knob(2,40);
    press(B_EDIT);
    amb_knob(1,4);
    int range=amb_rate_range(76,116);
    assert(l->base[P_LRATE]==range && !ambr.bank);
    amb_prepare();
    track_t *t=&trk[0];
    unsigned changes=0;
    for(unsigned n=0;n<24000;n++){
        uint32_t phase=t->lfo_ph, held=t->lfo_rnd;
        int rate=amb_cycle_rate(range,held,0);
        assert(rate>=76 && rate<=116);
        track_lfo_tick(t);
        assert(t->lfo_ph-phase==LFO_INC[rate]);
        if(t->lfo_ph>=phase)assert((uint32_t)t->lfo_rnd==held);
        else changes+=rate!=amb_cycle_rate(range,t->lfo_rnd,0);
    }
    assert(changes>2 && l->lfo_depth==depth && l->lfo_dest==destination);
    assert(amb_valid(&amb));
    l->base[P_LRATE]=amb_rate_range(92,91);assert(!amb_valid(&amb));
    l->base[P_LRATE]=range;
    ambr.slot=3;amb_save();
    amb_fixture_scene(0);assert(amb_recall(3));
    assert(l->base[P_LRATE]==range);
    press(B_HOME);amb_target(1);press(B_LFO);press(B_EDIT);
    int current=amb_cycle_rate(range,t->lfo_rnd,0);
    amb_knob(0,-1);assert(l->base[P_LRATE]==current);
    amb_knob(0,2);
    assert(l->base[P_LRATE]==(AMB_RANDOM_BARS|3));
    amb_knob(1,1);amb_knob(2,40);
    range=l->base[P_LRATE];
    assert(amb_rate_min(range)==1 && amb_rate_max(range)==15 && amb_valid(&amb));
    amb_knob(3,1);turn(EN_SELECT,1);
    assert(l->lfo_dest==destination && !amb_page_bank());
    l->base[P_LRATE]=AMB_RANDOM_BARS|16;assert(!amb_valid(&amb));l->base[P_LRATE]=range;
    ambr.slot=4;amb_save();amb_fixture_scene(0);assert(amb_recall(4));
    assert(l->base[P_LRATE]==range);
    amb_prepare();
    for(unsigned n=0;n<24;n++){
        t->lfo_ph=0xffffffff;track_lfo_tick(t);
        unsigned bars=1+amb_cycle_rate(range,t->lfo_rnd,0);
        assert(bars>=2 && bars<=16);
        for(int bpm=60;bpm<=120;bpm+=60){
            song.g[G_BPM]=bpm;
            uint32_t before=t->lfo_ph,held=t->lfo_rnd;
            track_lfo_tick(t);
            assert(t->lfo_ph-before==(uint32_t)(((uint64_t)CTL<<32)/(beat_samples()*4u*bars)));
            assert(t->lfo_rnd==held);
        }
    }
    puts("Random LFO UI, cycle timing, bounds and song recall PASS");
}

static void link_last_edit(void)
{
    fm1_in.buttons|=1u<<panel.btn[B_HOME];
    frame();
    press(B_LFO);
    fm1_in.buttons&=~(1u<<panel.btn[B_HOME]);
    frame();
    assert(ambr.view==1 && ambr.page==3);
}

static void check_filter_and_eq(void)
{
    amb_fixture_scene(0);
    press(B_HOME);amb_target(4);press(B_FX);ambr.fx=6;
    amb_knob(0,8);
    amb_next_link[3]=0;
    amb_knob(1,1);
    assert(amb_frequency_hz(amb_controls.filter[3]&15,amb_frequency_bank(3))==100);
    amb_knob(1,12);
    assert(amb_frequency_hz(amb_controls.filter[3]&15,amb_frequency_bank(3))==1300);
    link_last_edit();assert(amb.layer[3].lfo_dest==ROUTE_FX_FREQ);
    amb.layer[3].lfo_depth=100;
    trk[3].lfo_val=32767;
    unsigned up=amb_layer_filter_setting(3);
    trk[3].lfo_val=-32767;
    unsigned down=amb_layer_filter_setting(3);
    assert(amb_frequency_hz(up&15,up>>16)>amb_frequency_hz(down&15,down>>16));
    press(B_FX);ambr.fx=6;amb_knob(3,2);link_last_edit();
    assert(amb_controls.second[3].dest==ROUTE_FX_RES);
    press(B_FX);ambr.fx=7;turn(EN_SELECT,1);assert(ambr.view==1 && ambr.page==6);
    amb_knob(0,1);amb_knob(1,-100);amb_knob(2,1);amb_knob(3,100);
    assert(amb_controls.eq_isolator&8);
    assert(amb_eq_ticks(amb.layer_eq[3][0])==-48 && amb_eq_ticks(amb.layer_eq[3][1])==1);
    assert(amb_eq_ticks(amb.layer_eq[3][2])==36 && amb_valid(&amb));
    ambr.slot=6;amb_save();amb_fixture_scene(0);assert(amb_recall(6));
    assert(amb.layer[3].lfo_dest==ROUTE_FX_FREQ && amb_controls.second[3].dest==ROUTE_FX_RES);
    assert(amb_frequency_hz(amb_controls.filter[3]&15,amb_frequency_bank(3))==1300);
    assert(amb_controls.eq_isolator&8 && amb_eq_ticks(amb.layer_eq[3][1])==1);
    press(B_GLO);press(B_FX);assert(ambr.view==2 && ambr.page==3);
    ambr.fx=4;turn(EN_SELECT,1);assert(ambr.page==4);
    amb_knob(0,1);amb_knob(2,1);assert(amb_controls.eq_isolator&16 && amb_eq_ticks(amb.eq[1])==1);
    turn(EN_SELECT,-1);assert(ambr.page==3 && ambr.fx==4);
    amb_notices.head=amb_notices.tail=0;
    amb_auto_event(AUTO_ROLE,0,1,2);amb_auto_event(AUTO_SOUND,3,2,3);amb_auto_event(AUTO_RHYTHM,0,4,4);
    assert(amb_notices.head==2 && amb_notices.events[1].layer==3);
    puts("Layer FX cutoff, alternating links, EQ navigation and song recall PASS");
}

static void check_layer_shortcut(void)
{
    amb_fixture_scene(0);
    amb_target(1);
    amb_patch(0,0,8);
    amb_layer_t *l=&amb.layer[0];
    assert(l->engine==ENGI_VOICE);
    l->lfo_dest=2;l->lfo_depth=31;
    int rate=l->base[P_LRATE],wave=l->base[P_LWAVE],breath=l->base[P_E5];
    ambr.view=1;ambr.page=1;ambr.bank=0;
    turn(EN_K3,1);
    assert(l->base[P_E5]!=breath);
    press(B_LFO);
    assert(l->lfo_dest==2);
    link_last_edit();
    assert(!strcmp(amb_route_name(l,l->lfo_dest),"BREATH"));
    assert(l->lfo_depth==31 && l->base[P_LRATE]==rate && l->base[P_LWAVE]==wave);

    ambr.view=0;amb_master(512,1);amb_master(100,0);link_last_edit();
    assert(amb_second_editor() && amb_controls.second[0].dest==3 && l->lfo_depth==31);
    assert(!strcmp(amb_route_name(l,l->lfo_dest),"BREATH"));
    l->lfo_dest=3; /* Exercise the primary lane fader against its full cycle. */
    /* The shortcut targets the actual layer fader, also used by percussion
     * and the wet sends. Depth zero must reproduce the manual level. */
    int saved_level=l->level;assert(saved_level>0);trk[0].lfo_fade=32767;
    l->lfo_depth=100;
    trk[0].lfo_val=-32768;amb_prepare();assert(trk[0].p[P_LEVEL]==0);
    trk[0].lfo_val=32767;amb_prepare();assert(trk[0].p[P_LEVEL]==saved_level);
    trk[0].lfo_val=0;amb_prepare();assert(abs(2*trk[0].p[P_LEVEL]-saved_level)<=1);
    l->lfo_depth=0;amb_prepare();assert(trk[0].p[P_LEVEL]==saved_level);
    assert(l->level==saved_level && trk[0].p[P_LD_AMP]==0);

    held_turn(B_HOME,1);
    assert(ambr.edit_layer==1);
    uint8_t previous=amb.layer[1].lfo_dest;
    link_last_edit();
    assert(amb.layer[1].lfo_dest==previous);
    assert(!strcmp(ambr.notice,"NO RECENT LAYER CONTROL"));
    held_turn(B_HOME,-1);
    assert(ambr.edit_layer==0);

    ambr.page=5;ambr.fx=5;
    turn(EN_K1,1);
    link_last_edit();
    assert(l->lfo_dest==ROUTE_GRAIN);
    ambr.page=6;
    turn(EN_K3,1);
    link_last_edit();
    assert(amb_controls.second[0].dest==ROUTE_EQ+1 && l->lfo_dest==ROUTE_GRAIN);
    ambr.page=5;ambr.fx=2;
    turn(EN_K4,1);
    unsigned next=amb_next_link[0];
    link_last_edit();
    assert(amb_next_link[0]!=next && l->lfo_dest==ROUTE_DELAY_TYPE);
    assert(amb_controls.second[0].dest==ROUTE_EQ+1);

    amb_patch(0,0,0);
    l->lfo_dest=2;
    ambr.page=2;
    turn(EN_K4,-1);
    l->base[P_ATK]=0;
    turn(EN_K1,-1);
    link_last_edit();
    assert(l->base[P_ATK]==0);
    assert(!strcmp(amb_route_name(l,amb_edit_dest(l)),"ATK"));
    amb_patch(0,0,1);
    link_last_edit();
    assert(l->lfo_dest==0);
    assert(!strcmp(ambr.notice,"NO RECENT LAYER CONTROL"));
}

static void check_home_glide(void)
{
    amb_fixture_scene(0);
    unsigned patch=0;
    for(;patch<amb_patch_count(3);patch++){
        amb_patch(0,3,patch);
        if(amb.layer[0].engine==ENGI_AMB_A22 && amb.layer[0].base[P_E0]==13)break;
    }
    assert(patch<amb_patch_count(3));
    amb.layer[0].mode=2; /* WALK plays the acid voice monophonically. */
    amb_target(1);ambr.view=0;
    char label[16],value[24],detail[24];
    amb_knob(2,127);settle();
    assert(amb.layer[0].base[P_GLIDE]==127 && trk[0].p[P_GLIDE]==127);
    engine_block(&trk[0]);amb_render(FS/4);
    trk_note_on(&trk[0],48,100);amb_render(CTL*4);
    trk_note_on(&trk[0],60,100);amb_render(CTL*4);
    assert(trk[0].v[0].pitch_cur<trk[0].v[0].pitch16);
    assert(amb_knob_value(2,label,value)==&TP[P_GLIDE] && !strcmp(label,"GLIDE"));
    assert(ambr.last_edit_route[0]==amb_param_route(P_GLIDE)+1);
    assert(amb_knob_card(&amb.layer[0],2)==H_time_to_slide_to_a_note);
    ambr.view=1;ambr.page=1;ambr.bank=1;ambr.detail=2;ambr.edit_layer=0;
    assert(amb_knob_value(0,label,detail)==&TP[P_GLIDE] && !strcmp(detail,value));
    amb_knob(0,-127);settle();
    ambr.view=0;
    assert(amb.layer[0].base[P_GLIDE]==0 && trk[0].p[P_GLIDE]==0);
    trk_note_on(&trk[0],55,100);amb_render(CTL*4);
    assert(trk[0].v[0].pitch_cur==trk[0].v[0].pitch16);
    amb_patch(0,3,11);
    amb_knob_value(2,label,value);
    assert(!strcmp(label,"ENV MOD"));
}

int main(void)
{
    unsigned patches=0, routes=0, voice_patches=0;
    memset(amb_nor,255,sizeof amb_nor);
    ui_power_on();amb_init();amb_fixture_scene(0);
    amb_layer_t *l=&amb.layer[0];
    for(unsigned role=0;role<NELEM(AMB_ROLE);role++)for(unsigned patch=0;patch<(role==6?NELEM(N_AS_SOURCE):amb_patch_count(role));patch++){
        amb_patch(0,role,role==6?0:patch);
        if(role==6)l->base[P_E0]=patch;
        amb_base_revision[0]++;
        int16_t saved[P_COUNT],quiet[P_COUNT];
        memcpy(saved,l->base,sizeof saved);
        for(unsigned knob=0;knob<4;knob++){
            l->macro[knob]=0;settle();memcpy(quiet,trk[0].p,sizeof quiet);
            l->macro[knob]=127;settle();
            unsigned changed=0;
            for(unsigned i=0;i<P_COUNT;i++)changed+=quiet[i]!=trk[0].p[i];
            if(changed<2)fprintf(stderr,"role %u patch %u knob %u changed %u\n",role,patch,knob,changed); assert(changed>=2);
            l->macro[knob]=64;
        }
        ambr.view=1;ambr.page=3;l->lfo_depth=100;
        uint8_t seen[ROUTE_COUNT]={0};
        do{
            unsigned first=l->lfo_dest;
            do{
                unsigned route=l->lfo_dest;
                assert(!seen[route] && amb_route_name(l,route));seen[route]=1;routes++;
                if(l->engine==ENGI_VOICE && !strcmp(amb_route_name(l,route),"BREATH")){
                    trk[0].lfo_val=-32767;amb_prepare();int low=trk[0].p[P_E5];
                    trk[0].lfo_val=32767;amb_prepare();assert(trk[0].p[P_E5]-low>=60);
                    assert(amb_valid(&amb));voice_patches++;
                }
                amb_knob(3,1);
            }while(l->lfo_dest!=first);
            turn(EN_SELECT,1);
        }while(l->lfo_dest!=0);
        for(unsigned i=0;i<ROUTE_COUNT;i++)assert(seen[i]==!!amb_route_name(l,i));
        settle();
        assert(!memcmp(saved,l->base,sizeof saved));patches++;
    }
    assert(voice_patches>0);
    check_home_glide();
    amb_fixture_scene(0);ambr.view=0;amb_target(0);amb_prepare();
    int baseline_drive=trk[0].p[P_DIST],baseline_cut=trk[0].p[P_E4];
    amb_knob(3,30);settle();
    assert(trk[0].p[P_DIST]>baseline_drive && trk[0].p[P_E4]<baseline_cut);
    assert(song.g[G_DCOLOR]<amb.global[G_DCOLOR] && song.g[G_CLIP]>amb.global[G_CLIP]);
    amb_knob(3,-30);settle();assert(trk[0].p[P_DIST]==baseline_drive && trk[0].p[P_E4]==baseline_cut);
    amb_piece_t old=amb;old.version=4;old.release_ms=5750;
    assert(!st_save(amb_object(1),&old,1420));assert(amb_recall(1));
    assert(amb.version==5 && amb.release_ms==5750);
    amb.layer[0].lfo_dest=ROUTE_EQ;amb.release_ms=30000;ambr.slot=2;amb_save();
    amb_fixture_scene(0);assert(amb_recall(2));
    assert(amb.layer[0].lfo_dest==ROUTE_EQ && amb.release_ms==30000);
    amb_fixture_scene(0);
    for(unsigned k=0;k<4;k++){
        amb_target(k+1);
        for(unsigned knob=0;knob<4;knob++){
            ambr.view=0;
            turn(EN_K1+knob,-25);
            link_last_edit();
            assert(amb_lfo_page[k]==(knob&1));
            assert(!strncmp(ambr.notice,knob&1?"LFO 2: ":"LFO 1: ",7));
            assert(amb_edit_dest(&amb.layer[k])==(knob==1?ROUTE_HOME_DENSITY:ROUTE_MACRO+knob));
        }
        assert(amb_controls.layer_thinning[k]==50);
    }
    amb.layer[2].lfo_dest=ROUTE_HOME_DENSITY;
    amb.layer[2].lfo_depth=100;
    trk[2].lfo_val=-32767;
    for(unsigned step=0;step<256;step++)assert(!amb_keep_onset(2,step));
    trk[2].lfo_val=32767;
    for(unsigned step=0;step<256;step++)assert(amb_keep_onset(2,step));
    ambr.slot=7;amb_save();amb_fixture_scene(0);
    assert(!amb_controls.layer_thinning[2] && amb_recall(7));
    assert(amb_controls.layer_thinning[2]==50 && amb.layer[2].lfo_dest==ROUTE_HOME_DENSITY);
    check_filter_and_eq();
    check_layer_shortcut();
    check_random_rate();
    puts("HOME + LFO uses last actual layer edit, keeps LFO settings and rejects unavailable targets PASS");
    printf("%u patch/source macro sweeps, %u destinations, %u voice Breath sweeps, master reversibility and v4/v5 recall PASS\n",patches,routes,voice_patches);
    return 0;
}
