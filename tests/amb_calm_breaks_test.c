/* SPDX-License-Identifier: GPL-3.0-only */
#define AMB_MAIN unused_tono_main
#include "amb_native_test.c"

static void bar(unsigned bar_no)
{
    ambr.step=bar_no*16;
    amb_step();
}

static int same(const uint8_t values[4])
{
    return !memcmp(amb.policy.active,values,3) && amb.policy.variation==values[3];
}

int main(void)
{
    memset(amb_nor,255,sizeof amb_nor);
    ui_power_on();amb_init();amb_fixture_scene(AMB_SCENE_303_FELLOWS);
    press(B_GLO);press(B_SCL);press(B_EDIT);turn(EN_SELECT,3);
    assert(timing_tab==3 && !amb_calm_value(0));
    for(unsigned k=0;k<4;k++){
        char label[16]={0},value[24]={0};
        amb_knob_value(k,label,value);
        assert(!strcmp(label,(const char *[]){"UNIT","GAP MIN","GAP MAX","STAY"}[k]));
        assert(!strcmp(value,(const char *[]){"Off","16","32","8"}[k]));
        assert(amb_knob_card(&amb.layer[0],k)==H_calm_knobs+k);
    }
    turn(EN_K1,1);turn(EN_K2,-8);turn(EN_K3,-8);turn(EN_K4,-8);
    amb_walk_clock(WALK_BARS,1);amb.layer[1].generated=0;amb.layer[1].notes[3]=75;
    unsigned visited=0;const uint8_t original[]={1,AMB_ACID_PHRASE,0,28};
    unsigned previous=0;
    for(unsigned b=0;b<=128;b++){
        amb_notices.tail=amb_notices.head;
        bar(b);
        if(b && !(b%4)){
            amb_auto_event_t event=amb_notices.events[amb_notices.tail];
            assert(event.kind==(b%8?AUTO_BREAK_IN:AUTO_BREAK_OUT));
            assert(event.after==(b%8?calm.last-1:1));
        }
        if(b%8<4){assert(!calm.active && same(original));continue;}
        assert(calm.active && same(amb_generate_recipes[calm.last-1].values));
        assert(calm.last==11 || calm.last==16 || (calm.last>=21 && calm.last<=23));
        if(b%8==4){assert(previous!=calm.last);previous=calm.last;visited|=1u<<calm.last;}
        assert(!amb.layer[1].generated && amb.layer[1].notes[3]==75);
    }
    assert(__builtin_popcount(visited)==5);
    for(unsigned b=129;b<=132;b++)bar(b);
    assert(calm.active);
    /* An active break saves the home generator and clock settings; a loaded
     * arrangement starts a new gap. */
    ambr.slot=0;amb_save();assert(amb_occupied(0));
    amb_fixture_scene(AMB_SCENE_GARDEN);
    assert(!amb_calm_value(0) && amb_stage_slot(0));amb_install(&amb_pending);
    assert(!calm.active && amb_calm_value(0) && same(original));

    /* The four knob settings are absent from older records. */
    amb_controls.breaks[0]=0;memset(amb_controls.breaks,0,4);
    ambr.slot=1;amb_save();assert(amb_occupied(1));
    memset(amb_controls.breaks,1,4);assert(amb_stage_slot(1));amb_install(&amb_pending);
    assert(!amb_calm_value(0) && amb_calm_value(1)==4);
    amb_calm_adjust(0,1);amb_calm_adjust(1,-8);amb_calm_adjust(2,-8);
    for(unsigned b=0;b<=4;b++)bar(b);assert(calm.active);
    unsigned active=calm.last;unsigned variation=amb.policy.variation;
    ambr.view=2;ambr.page=2;turn(EN_K4,1);
    assert(!calm.active && amb.policy.variation==variation+2);
    for(unsigned b=5;b<=8;b++)bar(b);
    assert(!memcmp(amb.policy.active,amb_generate_recipes[active-1].values,3) && amb.policy.variation==variation+2);
    /* Factory and user recall share the normal Generate path. */
    for(unsigned i=1;i<AMB_MENU_GENERATE;i++){
        ambr.local_preset=i+1;amb_apply_page_preset();assert(same(amb_generate_menu[i].recipe->values));
    }
    uint8_t *user=amb_user_recipe(0);
    memcpy(user,original,4);user[3]|=128;
    ambr.local_preset=AMB_MENU_GENERATE+1;amb_apply_page_preset();assert(same(original));
    /* Follow-Travel movement during a break must not leave a queued rotation.
     * A seconds-based Pattern clock retains exactly the time it had left. */
    amb_lane_adjust(0,0,1);
    for(unsigned b=0;b<=4;b++)bar(b);
    assert(calm.active);amb_follow_travel_tick();assert(!pattern_pending);
    amb_calm_end(1);
    amb_lane_adjust(0,1,2);assert(amb_lane_value(0,1)==WALK_SECONDS);
    fm1_ms=0;bar(0);assert(lane_clock[0].armed);
    uint32_t due=lane_clock[0].due;
    for(unsigned b=1;b<=8;b++){fm1_ms=b*100;bar(b);}
    assert(calm.active); /* The saved test song has an eight-bar stay. */
    for(unsigned b=9;b<=12;b++){fm1_ms=b*100;bar(b);}
    assert(!calm.active && lane_clock[0].due==due+800);
    for(unsigned unit=CALM_BARS;unit<=CALM_HOURS;unit++){
        amb_calm_end(1);
        amb_controls.breaks[0]=unit;
        amb_controls.breaks[1]=amb_controls.breaks[2]=amb_controls.breaks[3]=128;
        fm1_ms=0xfffffff0u;
        bar(0);
        assert(calm.remaining==(unit==CALM_BARS?512:128));
        if(unit==CALM_BARS){
            for(unsigned b=1;b<512;b++)bar(b);
            assert(!calm.active);bar(512);
        }else{
            fm1_ms+=128u*amb_calm_unit_ms()-1;bar(1);assert(!calm.active);
            fm1_ms++;bar(2);
        }
        assert(calm.active);
        if(unit!=CALM_BARS){fm1_ms+=128u*amb_calm_unit_ms();bar(3);assert(!calm.active);}
    }
    puts("Calm breaks: all five shared presets, manual layers and Generate edits, timed return, save and legacy defaults PASS");
}
