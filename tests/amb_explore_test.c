/* SPDX-License-Identifier: GPL-3.0-only */
#define AMB_MAIN unused_tono_main
#define AMB_TEST_PRODUCTION_LIBRARY
#include "amb_native_test.c"

static void enter(int dx)
{
    btn_down(B_HOME);frame();turn(EN_ALGO,dx);btn_up(B_HOME);frame();
}
static void advance(unsigned count)
{
    while(count--)amb_step();
}
int main(void)
{
    memset(amb_nor,255,sizeof amb_nor);ui_power_on();fm6_init();amb_init();
    amb_fixture_scene(AMB_SCENE_GARDEN);
    turn(EN_SELECT,1);enter(1);assert(ambr.evolve_open && !explore_open());
    press(B_HOME);turn(EN_SELECT,-1);assert(!ambr.target);
    enter(1);assert(explore_open() && amb_rec_action()==REC_CONFIRM);
    turn(EN_ALGO,-64);turn(EN_SELECT,64);
    assert(travel.aim.x==-100 && travel.aim.y==100);
    assert(!travel.ready && !travel.past);
    press(B_HOME);assert(!explore_open() && !ambr.view);
    turn(EN_ALGO,1);assert(amb_compass_pick() && ambr.proposal==5);press(B_HOME);
    press(B_GLO);assert(amb_compass_page());
    for(unsigned i=0;i<AMB_PICKER_SONGS;i++){
        song.playing=0;
        amb_fixture_scene(i<2?AMB_SCENE_GARDEN+i:AMB_SCENE_LAST_TRAM+i-2);
        ambr.view=2;ambr.page=6;
        amb_walk_clock(WALK_BARS,0);
        amb.layer[3].reserved=0xa1;
        unsigned bpm=amb.global[G_BPM],key=amb.key,scale=amb.scale;
        amb_layer_t layer=amb.layer[0];
        enter(1);assert(explore_open());
        turn(EN_SELECT,-64);turn(EN_ALGO,64);press(B_REC);
        assert(travel.past==1 && !travel.aim.left && !amb_walk_value(0));
        assert(travel.harmony>0 && journey.energy==-4 && reprise.stage==RP_SPACE);
        assert(amb_valid(&amb) && amb.global[G_BPM]==bpm && amb.key==key && amb.scale==scale);
        assert(!memcmp(&layer,&amb.layer[0],sizeof layer));
        /* A second destination can change only activity, even when the
         * exact X falls between two available voicings. */
        unsigned chord=amb.chord;
        int tone=travel.harmony;
        turn(EN_SELECT,64);press(B_REC);
        assert(amb.chord==chord && travel.harmony==tone && journey.energy==4);
        assert(travel.aim.density==25 && !amb_walk_value(0));
        press(B_GLO);assert(amb_compass_page() && !explore_open());
    }
    amb_fixture_scene(AMB_SCENE_GARDEN);ambr.view=2;ambr.page=6;
    song.playing=1;ambr.step=5;amb_auto_tick();
    unsigned due=auto_walk.due,serial=auto_walk.serial,seed=journey.seed;
    enter(-1);assert(explore_open());
    turn(EN_ALGO,-64);turn(EN_SELECT,64);
    press(B_REC);assert(travel.aim.left==EXPLORE_WAIT && !travel.past);
    press(B_HOME);assert(!travel.aim.left && !travel.past);
    assert(auto_walk.due==due && auto_walk.serial==serial && journey.seed==seed);
    if(!explore_open())enter(-1);
    turn(EN_ALGO,-64);turn(EN_SELECT,64);
    press(B_REC);advance(11);assert(travel.aim.left==EXPLORE_WAIT && !travel.past);
    advance(1);assert(travel.aim.left>0 && travel.aim.left<EXPLORE_WAIT);
    assert(travel.past==1 && travel.chapter==1 && reprise.stage==RP_LIFT);
    advance(travel.aim.left);assert(!travel.aim.left && travel.harmony<0 && journey.energy==4);
    assert(travel.aim.exact && travel.aim.from_x==-100 && travel.aim.from_y==100);
    amb_auto_tick();assert(auto_walk.armed);
    ambr.step=auto_walk.due;amb_auto_tick();assert(travel.chapter==2);
    assert(!travel.aim.exact);
    advance(16);assert(!travel.aim.density);
    press(B_HOME);assert(!explore_open());
    /* Aiming and cancelling across an Auto deadline must have no effect. */
    unsigned before=travel.chapter;
    enter(1);turn(EN_SELECT,-4);assert(explore_open());
    ambr.step=auto_walk.due;amb_auto_tick();
    assert(travel.chapter==before+1 && !travel.aim.left);
    press(B_HOME);assert(!explore_open());
    puts("Explore control priority, free targets, protected parts, next-bar queue, cancel and Auto resume PASS");
}
