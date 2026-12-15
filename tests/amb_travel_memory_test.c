/* SPDX-License-Identifier: GPL-3.0-only */
#define AMB_MAIN unused_tono_main
#define AMB_TEST_PRODUCTION_LIBRARY
#include "amb_native_test.c"

static void dial(int delta,const char *label,const char *value)
{
    char l[16],v[24];
    if(delta)turn(EN_K1,delta);
    amb_knob_value(0,l,v);
    assert(!strcmp(label,l) && !strcmp(value,v));
}
static void visit(unsigned mode)
{
    amb_fixture_scene(AMB_SCENE_GARDEN);
    ambr.view=2;ambr.page=6;amb_knob(0,(int)mode-MEM_KEEP);
    ambr.view=0;amb_landscape_start();
    unsigned initial=amb.layer[1].patch;
    through_handoff(1,through_sound(1,1,1));unsigned guest=amb.layer[1].patch;
    assert(initial!=guest);
    reprise.stage=reprise.next=RP_SPACE;
    amb_landscape_turn(1);
    assert(reprise.stage==RP_RETURN && !reprise.away);
    unsigned settled=mode==MEM_RETURN?initial:guest;
    assert(amb.layer[1].patch==settled && travel.origin[1].patch==settled);
    through_handoff(1,through_sound(1,1,2));
    assert(reprise.away==2 && amb.layer[1].patch!=settled);
    reprise.stage=reprise.next=RP_ANSWER;
    amb_notices.travel=0;amb_landscape_turn(-1);
    assert(amb.layer[1].patch==settled && !reprise.away);
}
/* Advance the panel and downbeat clocks independently of real-time audio.
 * Check the settled instruments after 64 visits, then cut the next one short. */
static void long_session(unsigned mode)
{
    amb_fixture_scene(AMB_SCENE_GARDEN);song.playing=0;
    ambr.view=2;ambr.page=6;amb_knob(0,(int)mode-MEM_KEEP);ambr.view=0;
    amb_landscape_start();
    unsigned settled=amb.layer[1].patch,trim=0;
    unsigned phrase=amb.policy.active[1],interplay=amb.policy.active[2];
    amb_notices.travel=0;
    for(unsigned n=0;n<65;n++){
        through_handoff(1,through_sound(1,1,n+42));
        unsigned guest=amb.layer[1].patch,grid=amb.policy.active[0];
        assert(guest!=settled);
        if(n<64 && (mode==MEM_ROAM || (mode==MEM_KEEP && !(n&1)))){
            settled=guest;trim=through_seats[1].trim;
        }
        reprise.stage=reprise.next=RP_SPACE;
        amb_landscape_turn(n<64?1:-1);
        assert(amb.layer[1].patch==settled && travel.origin[1].patch==settled);
        assert(through_seats[1].trim==trim && !reprise.away);
        assert(amb.policy.active[1]==phrase && amb.policy.active[2]==interplay);
        assert((amb.policy.active[0]!=grid)==(mode==MEM_ROAM && n<64));
    }
    assert(reprise.trips==64);
}
/* Only the stage clock may issue an automatic Roam invitation, and only
 * on its own Gathering downbeat. The bass, drums and phrase stay put. */
static void role_clock(void)
{
    amb_fixture_scene(AMB_SCENE_GARDEN);
    ambr.view=2;ambr.page=6;amb_knob(0,1);ambr.view=0;
    amb_apply_generate(amb_take_recipe.values);cp_start(12);
    amb_landscape_start();amb_notices.travel=1;
    unsigned prior[4];
    for(unsigned k=0;k<4;k++)prior[k]=amb.layer[k].role;
    reprise.stage=reprise.next=RP_LIFT;
    ambr.step=16*64;reprise.bar=64;
    for(unsigned n=0;n<6;n++){
        reprise.trips=n;
        assert(reprise_roam_role()==(n==2 || n==4));
    }
    reprise.trips=1;
    amb_ensemble_downbeat();assert(!reprise.borrowed);
    reprise.trips=2;amb_lane_adjust(1,0,-1);
    amb_ensemble_downbeat();assert(!reprise.borrowed);
    amb_lane_adjust(1,0,2);assert(!amb_roam_lane(1) && amb_lane_value(1,0));
    amb_lane_adjust(1,0,-1);assert(amb_roam_lane(1));
    ambr.solo=0;amb_ensemble_downbeat();assert(!reprise.borrowed);
    ambr.solo=-1;amb_ensemble_downbeat();assert(reprise.borrowed);
    assert(amb.layer[2].role==prior[2] && amb.layer[3].role==prior[3]);
    assert((amb.layer[0].role!=prior[0])+(amb.layer[1].role!=prior[1])==1);
    assert(amb.policy.active[1]==AMB_COUNTERPOINT);
    amb_notices.travel=0;
}
/* The panel sees the next step a fraction of a beat ahead of the mixer.
 * Even at one bar per stage it must honour an early return. */
static void one_bar_return(void)
{
    amb_fixture_scene(AMB_SCENE_GARDEN);ambr.view=2;ambr.page=6;amb_knob(0,1);
    ambr.view=0;amb_apply_generate(amb_take_recipe.values);cp_start(12);
    amb_controls.walk[1]=amb_controls.walk[2]=1;
    amb_landscape_start();song.playing=1;
    ambr.step=16*12+7;
    reprise.stage=reprise.next=RP_LIFT;reprise.trips=1;
    amb_notices.travel=0;amb_landscape_turn(-1);
    amb_auto_reset();amb_auto_tick();
    assert(reprise.next==RP_RETURN && reprise.back);
    ambr.step=16*13;amb_auto_tick();
    assert(reprise.next==RP_RETURN && reprise.back);
    amb_landscape_bar();
    assert(reprise.stage==RP_RETURN && reprise.trips==1);
    ambr.step+=16;amb_auto_tick();amb_landscape_bar();
    assert(reprise.stage==RP_HOME);
    song.playing=0;
}
int main(void)
{
    memset(amb_nor,255,sizeof amb_nor);ui_power_on();fm6_init();amb_init();
    for(unsigned i=0;i<AMB_PICKER_SONGS;i++){
        amb_stage_factory(i<2?AMB_SCENE_GARDEN+i:i-2+AMB_SCENE_LAST_TRAM);
        assert((amb_pending.policy.memory&3)==MEM_KEEP);
    }
    amb_fixture_scene(AMB_SCENE_GARDEN);ambr.view=0;
    press(B_GLO);press(B_SCL);assert(ambr.page==6);
    dial(0,"MEMORY","Keep");dial(-3,"MEMORY","Return");dial(2,"MEMORY","Roam");
    turn(EN_SELECT,-1);dial(-1,"TRAVEL","Bounded");
    turn(EN_SELECT,1);dial(0,"MEMORY","Roam");
    turn(EN_SELECT,-1);dial(0,"TRAVEL","Bounded");
    turn(EN_SELECT,1);dial(0,"MEMORY","Roam");
    press(B_EDIT);turn(EN_SELECT,1);
    dial(0,"CHANGE","Roam");dial(1,"CHANGE","Rotate");dial(1,"CHANGE","Preset");
    dial(-2,"CHANGE","Roam");dial(-1,"CHANGE","Off");
    turn(EN_SELECT,1);dial(0,"ACTIVE","Roam");dial(1,"ACTIVE","On");dial(-1,"ACTIVE","Roam");
    assert(!amb_roam_lane(0) && amb_roam_lane(1));
    ambr.view=3;ambr.slot=0;amb_save();
    amb_fixture_scene(AMB_SCENE_DREAM_MOON);
    assert(amb_recall(0) && amb_memory_mode()==MEM_ROAM && !amb_roam_lane(0) && amb_roam_lane(1));
    amb_piece_t old=amb;old.policy.memory=0;
    assert(!st_save(amb_object(1),&old,sizeof old) && amb_recall(1));
    assert(amb_memory_mode()==MEM_RETURN);
    cp_start(7);assert(amb_memory_mode()==MEM_RETURN);
    one_bar_return();role_clock();
    for(unsigned m=MEM_RETURN;m<=MEM_ROAM;m++){visit(m);long_session(m);}
    amb_fixture_scene(AMB_SCENE_DREAM_MOON);ambr.view=2;ambr.page=6;
    cp_start(12);amb_landscape_start();song.playing=1;ambr.step=160;
    unsigned seed=amb.policy.seed,oldrhythm=amb.policy.active[0];
    reprise.stage=reprise.next=RP_SPACE;
    amb_knob(0,1);
    assert(reprise.stage==RP_SPACE && amb.policy.seed==seed && ambr.step==160 && amb.policy.active[0]==oldrhythm);
    amb_policy_choose(&amb.policy,0,3,1);
    amb_notices.travel=1;amb_landscape_turn(1);amb_landscape_bar();
    assert(amb.policy.active[0]==oldrhythm && amb.policy.pending[0]==3);
    puts("Travel Memory: factory, K1, lanes, slots, early return, live edits PASS");
}
