/* SPDX-License-Identifier: GPL-3.0-only */
#define AMB_MAIN unused_tono_main
#include "amb_native_test.c"

static void verify_route(void)
{
    for(unsigned i=0;i<AMB_PICKER_SONGS;i++){
        unsigned scene=i<2?AMB_SCENE_GARDEN+i:i-2+AMB_SCENE_LAST_TRAM;
        song.playing=0;amb_fixture_scene(scene);ambr.view=0;
        assert(!travel.ready && !travel.past);
        amb_landscape_start();amb_notices.travel=1;
        /* No intervening live edits or Drift on this control clock.
         * Four forecasts must agree with four successive decisions. */
        compass_project();
        for(int j=0;j<4;j++){
            compass_move_t m=compass.ahead[j];
            amb_landscape_turn(1);
            assert(travel.harmony==m.tone && amb.chord==m.chord && reprise.stage==m.stage);
        }
        song.playing=1;
        for(int j=0;j<16;j++){
            int delta=(j&1)?-(1+j/2%4):(1+j/2%4);
            compass_move_t live=compass_current();
            amb_compass_browse(delta);
            assert(amb_compass_pick() && ambr.proposal==4+delta);
            compass_move_t m=*compass_node(&live,4+delta);
            amb_compass_apply();assert(travel.jump==delta);
            assert(amb.chord==live.chord && reprise.stage==live.stage);
            amb_landscape_bar();
            assert(travel.past==4 && !travel.jump && amb.chord==m.chord);
            assert(travel.harmony==m.tone && reprise.stage==m.stage);
            assert(compass_past(-1)->move.chord==live.chord && amb_valid(&amb));
        }
    }
    song.playing=0;amb_fixture_scene(AMB_SCENE_GARDEN);ambr.view=0;
    amb_landscape_start();amb_notices.travel=1;
    compass_remember();
    unsigned original=amb.layer[1].patch;
    amb_replace_role(1,7,0);
    assert(amb.layer[1].role==7);
    amb_compass_browse(-1);amb_compass_apply();
    assert(amb.layer[1].role==2 && amb.layer[1].patch==original);
    /* Manual edits and locks outrank the historic instrumentation. */
    amb_travel_rebase(1);
    amb_compass_browse(-1);amb_compass_apply();
    assert(amb.layer[1].role==2 && amb.layer[1].patch==original);
    amb_replace_role(1,7,0);compass_remember();amb_replace_role(1,2,original);
    amb.layer[3].reserved=0xa2;
    amb_compass_browse(-1);amb_compass_apply();
    assert(amb.layer[1].role==2 && amb.layer[1].patch==original);
}

static void verify_texture(void)
{
    song.playing=0;amb_fixture_scene(AMB_SCENE_GARDEN);ambr.view=0;
    amb_landscape_start();journey.energy=0;
    assert(!(amb_role_options(1)&32)); /* Only one other pitched line. */
    amb_replace_role(3,7,0);
    assert(amb_role_options(1)&32);
    assert(!(amb_role_options(0)&32)); /* Sole bed. */
    journey.energy=3;assert(!(amb_role_options(1)&32));
    journey.energy=0;amb_controls.reply[3]=2;
    assert(!(amb_role_options(1)&32)); /* Keep caller. */
    amb_controls.reply[3]=0;
    uint8_t role,patch;
    assert(amb_role_proposal(1,5,&role,&patch) && role==5 && patch<12);
    amb_replace_role(1,role,patch);
    assert(amb_role_proposal(1,2,&role,&patch) && role!=5);
    amb_travel_rebase(1);
    amb.layer[3].reserved=0xad; /* Every other layer is locked. */
    travel.chapter=7;amb_change_role();assert(amb.layer[1].role==5);
    travel.chapter=8;amb_change_role();assert(amb.layer[1].role!=5);
}

static void verify_live_edit(void)
{
    /* Assemble our own Lead over a written pad. Apply the role change
     * through EDIT and REC while Auto has a remembered stop. */
    song.playing=0;amb_fixture_scene(AMB_SCENE_GARDEN);
    ambr.view=1;ambr.page=0;ambr.edit_layer=1;
    ambr.proposal=7;amb_rec();
    assert(amb.layer[1].role==7);
    amb.layer[0].generated=0;amb.layer[0].notes[0]=67;amb.layer[0].velocity[0]=88;
    amb_controls.walk[5]&=~2u;
    ambr.view=0;amb_journey_adjust(1,3);amb_journey_adjust(3,1);
    amb_fx_switch(1);song.playing=1;amb_landscape_start();
    compass_remember();assert(compass_past(-1)->role[1]==7);
    travel.pending_layers|=2;
    ambr.view=1;ambr.page=0;ambr.edit_layer=1;
    amb_turn_proposal(-2,0);assert(ambr.proposal==5);amb_rec();
    assert(amb.layer[1].role==5 && travel.origin[1].role==5);
    assert(expression[1].source==amb_expression_sound(amb.layer+1));
    assert(!(travel.pending_layers&2) && (travel.edited&2));
    assert(compass_past(-1)->role[1]==255);
    ambr.view=0;amb_compass_browse(-1);amb_compass_apply();amb_landscape_bar();
    assert(amb.layer[1].role==5 && !(travel.pending_layers&2));
    assert(amb_walk_value(0) && amb_fx_enabled());
    /* Keep means written notes stay under player control. */
    for(int b=1;b<=128;b++){
        ambr.step=b*16;fm1_ms+=240000/amb.global[G_BPM];
        amb_auto_tick();amb_landscape_bar();amb_ensemble_downbeat();cp_tick(ambr.step);
        for(int k=0;k<4;k++)ambr.handoff[k]=ambr.fade_slot[k]=0;
        assert(!amb.layer[0].generated && amb.layer[0].notes[0]==67 && amb.layer[0].velocity[0]==88);
    }
    assert(travel.chapter>4);song.playing=0;
}

static void verify_session_clock(void)
{
    char text[16];
    amb_elapsed_text(text,0);assert(!strcmp(text,"00:00"));
    amb_elapsed_text(text,3599);assert(!strcmp(text,"59:59"));
    amb_elapsed_text(text,3600);assert(!strcmp(text,"1:00:00"));
    amb_elapsed_text(text,36062);assert(!strcmp(text,"10:01:02"));
    amb_session_tick(0,1000);
    amb_session_tick(1,2000);
    amb_session_tick(0,12600);
    assert(session_time.elapsed==10600);
    amb_session_tick(0,13200);
    amb_session_tick(1,13600);
    amb_session_tick(0,14000);
    assert(session_time.elapsed==12000);
    amb_session_tick(1,18999);
    assert(session_time.elapsed==16999);
    amb_session_tick(0,19000);
    amb_session_tick(0,39000);
    assert(session_time.elapsed==17000);
    amb_session_tick(1,40000);
    assert(!session_time.elapsed);
    amb_session_tick(0,41000);
    amb_session_tick(1,46000);
    assert(!session_time.elapsed);
    amb_session_tick(0,47000);
    amb_session_tick(1,UINT32_MAX-1000u);
    amb_session_tick(0,999);
    assert(session_time.elapsed==2000);
    memset(&session_time,0,sizeof session_time);
}

static void verify_compass_motion(void)
{
    uint8_t a[18],b[18];
    memset(a,80,sizeof a);memset(b,120,sizeof b);
    compass_smooth(a,4,100);
    compass_smooth(b,3,150);
    assert(b[4]==80 && b[3]==80);
    memset(b,120,sizeof b);compass_smooth(b,3,550);
    assert(b[4]==100);
    /* If Drift moves the forecast again, start from this frame. */
    memset(b,60,sizeof b);compass_smooth(b,3,550);assert(b[4]==100);
    memset(b,60,sizeof b);compass_smooth(b,3,1350);assert(b[4]==60);
    assert(!compass_motion.moving);
    compass_motion.valid=0;
    memset(a,80,sizeof a);compass_smooth(a,4,1380);assert(a[4]==80);
    compass_motion.valid=0;
}

int main(void)
{
    verify_session_clock();verify_compass_motion();
    memset(amb_nor,255,sizeof amb_nor);
    ui_power_on();amb_init();amb_fixture_scene(AMB_SCENE_GARDEN);
    press(B_GLO);assert(ambr.page==6 && amb_global_index(6)==0);
    assert(amb_global_index(7)==0 && amb_global_index(4)==4);
    for(unsigned i=0;i<NELEM(amb_global_order);i++)assert(amb_global_index(amb_global_order[i])==i);
    assert(amb_pace()==3 && amb_change()==3 && amb_memory_amount()==85);
    turn(EN_K1,-2);assert(amb_pace()==1);turn(EN_K1,2);
    assert(amb_walk_value(1)==2 && amb_walk_value(2)==4 && amb_pace()==3);
    press(B_EDIT);turn(EN_K2,1);press(B_EDIT);
    assert(amb_walk_value(1)==3 && amb_pace()==4);
    turn(EN_K1,-1);assert(amb_walk_value(1)==16 && amb_walk_value(2)==32);
    turn(EN_K1,1);
    /* SELECT and ALGORITHM browse the same four real moves. Playback
     * continues, and moving the cursor never rolls the live seed. */
    song.playing=1;amb_auto_tick();
    amb_piece_t initial=amb;
    uint32_t due=auto_walk.due;
    turn(EN_SELECT,-1);assert(ambr.proposal==255);
    turn(EN_SELECT,2);assert(ambr.proposal==6 && amb_rec_action()==REC_CONFIRM);
    turn(EN_ALGO,9);assert(ambr.proposal==8);
    unsigned change=amb_change();turn(EN_K2,-1);assert(amb_change()==change);
    press(B_HOME);
    assert(ambr.page==6 && ambr.view==2 && ambr.proposal==255 && amb_rec_action()!=REC_CONFIRM);
    assert(!memcmp(&initial,&amb,sizeof amb) && auto_walk.due==due && !travel.chapter);
    turn(EN_SELECT,3);assert(ambr.proposal==7);
    compass_move_t move=compass.ahead[2];
    press(B_REC);
    assert(ambr.proposal==255 && amb_rec_action()!=REC_CONFIRM && travel.jump);
    assert(!memcmp(&initial,&amb,sizeof amb));
    amb_landscape_bar();
    assert(amb.chord==move.chord && reprise.stage==move.stage && travel.wanted==move.tone);
    assert(travel.chapter==3 && !travel.jump && travel.past==1);
    turn(EN_SELECT,-4);assert(ambr.proposal==3);
    press(B_REC);amb_landscape_bar();assert(amb.chord==initial.chord && reprise.stage==RP_HOME);
    turn(EN_SELECT,1);turn(EN_SELECT,-1);assert(ambr.proposal==255);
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
                assert(!strcmp(value,"On"));
                turn(EN_K4,-1);amb_knob_value(k,label,value);
                assert(!strcmp(value,"Off") && amb_walk_value(0));
                press(B_EDIT);turn(EN_K4,-1);turn(EN_K4,1);
                assert(amb_walk_value(0) && !amb_fx_enabled());
                press(B_EDIT);if(!timing_tab)turn(EN_SELECT,1);
                turn(EN_K4,1);amb_knob_value(k,label,value);
                assert(!strcmp(value,"On") && amb_walk_value(0));
            }
        }
        turn(EN_SELECT,t<2?1:-1);
    }
    press(B_EDIT);assert(ambr.page==6);press(B_HOME);
    song.playing=1;turn(EN_ALGO,1);
    assert(ambr.view==0 && ambr.proposal==5 && !travel.chapter && amb_rec_action()==REC_CONFIRM);
    turn(EN_SELECT,1);assert(ambr.proposal==6 && ambr.target==0);
    press(B_HOME);assert(ambr.proposal==255 && !ambr.view);
    turn(EN_ALGO,1);move=compass.ahead[0];press(B_REC);
    assert(travel.jump && amb.chord==initial.chord);amb_landscape_bar();
    assert(amb.chord==move.chord && reprise.stage==move.stage);
    song.playing=0;turn(EN_ALGO,-1);press(B_REC);assert(!travel.jump && amb.chord==initial.chord);
    amb_fixture_scene(AMB_SCENE_SOLAR_OCHRE);ambr.view=0;assert(!travel.past);
    amb_walk_clock(WALK_BARS,0);turn(EN_ALGO,4);move=compass.ahead[3];press(B_REC);
    assert(amb.chord==move.chord && reprise.stage==move.stage && !amb_walk_value(0));
    for(int i=0;i<4;i++)assert(!amb.layer[i].generated);
    verify_route();verify_texture();verify_live_edit();
    puts("Compass, bar jumps, navigation, protected written parts and timing PASS");
    return 0;
}
