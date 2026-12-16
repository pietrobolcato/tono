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
/* Each caption must fit in full next to the other axis on a 240px LCD. */
static void check_captions(void)
{
    static const char *const name[2][5]={
        {"Mellow lows","Darker chords","Warm chords","Clearer highs","Airy highs"},
        {"Long rests","Fewer notes","Even pulse","More answers","Shorter rests"}
    };
    for(int i=0;i<5;i++){
        travel.aim.x=travel.aim.y=i*50-100;
        for(int k=0;k<2;k++){
            char label[16]={0},value[24]={0};
            amb_knob_value(k,label,value);
            assert(!strcmp(value,name[k][i]));
            assert(text_w(&AF_M,value)<=109);
        }
    }
}
/* The live star must stay on top even one click away from a target. */
static void check_star(void)
{
    ambr.dirty=1;amb_draw();
    int x=compass_motion.shown[4],y=compass_motion.shown[13];
    assert(swap16(host_screen[240*y+x])==0xffff);
    assert(swap16(host_screen[240*y+x+8])==0xffbc);
    assert(swap16(host_screen[240*(y-8)+x])==0xffbc);
}
/* Both selectors sit over the identical live geometry and same forecast.
 * The free cursor must never push an existing marker to a different lane. */
static void check_route(void)
{
    ambr.dirty=1;amb_draw();
    assert(compass_motion.valid);
    uint8_t anchors[18];memcpy(anchors,compass_motion.target,sizeof anchors);
    compass_move_t route[4];memcpy(route,compass.ahead,sizeof route);
    unsigned chapter=travel.chapter, seed=journey.seed;
    check_star();
    turn(EN_ALGO,2);assert(ambr.proposal==6);check_star();
    ambr.dirty=1;amb_draw();
    assert(!memcmp(anchors,compass_motion.target,sizeof anchors));
    enter(1);assert(explore_open());check_star();
    assert(amb_help_pages(0)==3);
    for(int i=0;i<4;i++){
        turn(EN_K1,(i&1)?64:-64);turn(EN_K2,(i&2)?64:-64);
        /* Simulate the scratch buffer being reused by another view. */
        memset(compass.ahead,0,sizeof compass.ahead);
        compass_motion.valid=0;
        ambr.dirty=1;amb_draw();
        assert(compass_motion.valid);
        assert(!memcmp(anchors,compass_motion.target,sizeof anchors));
        for(int j=0;j<4;j++){
            assert(compass.ahead[j].chord==route[j].chord && compass.ahead[j].tone==route[j].tone);
            assert(compass.ahead[j].energy==route[j].energy && compass.ahead[j].stage==route[j].stage);
        }
    }
    press(B_GLO);assert(!explore_open() && amb_compass_page());
    assert(travel.chapter==chapter && journey.seed==seed);
}

int main(void)
{
    memset(amb_nor,255,sizeof amb_nor);ui_power_on();fm6_init();amb_init();
    amb_fixture_scene(AMB_SCENE_GARDEN);
    turn(EN_SELECT,1);enter(1);assert(ambr.evolve_open && !explore_open());
    press(B_HOME);turn(EN_SELECT,-1);assert(!ambr.target);
    enter(5);assert(explore_open() && amb_rec_action()==REC_UNAVAILABLE);
    assert(travel.aim.x==travel.aim.from_x && travel.aim.y==travel.aim.from_y);
    int x=travel.aim.x,y=travel.aim.y;
    turn(EN_SELECT,3);turn(EN_ALGO,3);turn(EN_K3,1);turn(EN_K4,1);
    assert(travel.aim.x==x && travel.aim.y==y && !ambr.target);
    check_star();
    turn(EN_K1,1);assert(travel.aim.x==x+4 && travel.aim.y==y);
    assert(amb_rec_action()==REC_CONFIRM);
    check_star();
    turn(EN_K2,-1);assert(travel.aim.x==x+4 && travel.aim.y==y-4);
    assert(amb_help_pages(0)==3);
    turn(EN_K1,-64);turn(EN_K2,64);
    assert(travel.aim.x==-100 && travel.aim.y==100);
    assert(!travel.ready && !travel.past);
    check_captions();
    press(B_HOME);assert(!explore_open() && !ambr.view);
    turn(EN_ALGO,1);assert(amb_compass_pick() && ambr.proposal==5);press(B_HOME);
    press(B_GLO);assert(amb_compass_page());
    for(unsigned i=0;i<AMB_PICKER_SONGS;i++){
        song.playing=0;
        amb_fixture_scene(i<2?AMB_SCENE_GARDEN+i:AMB_SCENE_LAST_TRAM+i-2);
        ambr.view=2;ambr.page=6;
        amb_walk_clock(WALK_BARS,0);
        amb.layer[3].reserved=0xa1;
        check_route();
        unsigned bpm=amb.global[G_BPM],key=amb.key,scale=amb.scale;
        amb_layer_t layer=amb.layer[0];
        enter(1);assert(explore_open());
        turn(EN_K2,-64);turn(EN_K1,64);press(B_REC);
        assert(travel.past==1 && !travel.aim.left && !amb_walk_value(0));
        assert(travel.harmony>0 && journey.energy==-4 && reprise.stage==RP_SPACE);
        assert(amb_valid(&amb) && amb.global[G_BPM]==bpm && amb.key==key && amb.scale==scale);
        assert(!memcmp(&layer,&amb.layer[0],sizeof layer));
        /* A second destination can change only activity, even when the
         * exact X falls between two available voicings. */
        unsigned chord=amb.chord;
        int tone=travel.harmony;
        turn(EN_K2,64);press(B_REC);
        assert(amb.chord==chord && travel.harmony==tone && journey.energy==4);
        assert(travel.aim.density==25 && !amb_walk_value(0));
        press(B_GLO);assert(amb_compass_page() && !explore_open());
        check_route();
    }
    amb_fixture_scene(AMB_SCENE_GARDEN);ambr.view=2;ambr.page=6;
    song.playing=1;ambr.step=5;amb_auto_tick();
    unsigned due=auto_walk.due,serial=auto_walk.serial,seed=journey.seed;
    enter(-1);assert(explore_open());
    turn(EN_K1,-64);turn(EN_K2,64);
    press(B_REC);assert(travel.aim.left==EXPLORE_WAIT && !travel.past);
    press(B_HOME);assert(!travel.aim.left && !travel.past);
    assert(auto_walk.due==due && auto_walk.serial==serial && journey.seed==seed);
    if(!explore_open())enter(-1);
    turn(EN_K1,-64);turn(EN_K2,64);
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
    enter(1);turn(EN_K2,-4);assert(explore_open());
    ambr.step=auto_walk.due;amb_auto_tick();
    assert(travel.chapter==before+1 && !travel.aim.left);
    press(B_HOME);assert(!explore_open());
    puts("Explore shared timeline and free route, control priority, free targets, protected parts, next-bar queue, cancel and Auto resume PASS");
}
