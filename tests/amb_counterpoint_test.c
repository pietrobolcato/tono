/* SPDX-License-Identifier: GPL-3.0-only */
#define AMB_MAIN unused_amb_main
#define AMB_TEST_PRODUCTION_LIBRARY 1
#include "amb_native_test.c"

int main(void)
{
    memset(amb_nor,255,sizeof amb_nor);
    ui_power_on();fm6_init();amb_init();
    assert(amb_style_count(1)==13);
    for(unsigned scene=0;scene<18;scene++){
        amb_fixture_scene(AMB_SCENE_SOLAR_BLUE_HOUR+scene);
        amb_layer_t before[4];memcpy(before,amb.layer,sizeof before);
        ambr.view=2;ambr.page=2;
        amb_knob(1,AMB_COUNTERPOINT-amb_gen_style(1));
        for(unsigned i=0;i<4;i++)assert(!amb.layer[i].generated);
        assert(amb_rec_action()==REC_UNAVAILABLE);
        fm1_ms+=401;amb_input();
        assert(amb.policy.active[1]==AMB_COUNTERPOINT && amb.policy.pending[1]==255);
        assert(amb_journey_style()==WALK_REPRISE && amb_walk_value(0)==WALK_BARS);
        assert(amb_walk_value(1)==4 && amb_walk_value(2)==4 && amb_walk_value(3)==4);
        assert(amb.policy.active[0]==5 && amb.policy.active[2]==0 && amb.policy.variation==53);
        unsigned fresh=amb.policy.seed;
        amb_rec();assert(amb.policy.seed==fresh);
        for(unsigned k=0;k<4;k++){
            assert(amb.layer[k].generated);
            assert(!memcmp(amb.layer[k].notes,before[k].notes,16));
            assert(!memcmp(amb.layer[k].velocity,before[k].velocity,16));
            assert(amb.layer[k].speed==before[k].speed);
        }
        song.playing=1;amb_auto_tick();song.playing=0;
        assert(travel.ready);cp_begin();
        for(unsigned stage=0;stage<6;stage++){
            reprise.stage=stage;
            cp_tick(64);
            assert(cp.stage==stage);
            for(unsigned t=0;t<64;t++)for(unsigned k=0;k<4;k++){
                unsigned n=cp_event(k,t);
                assert(!n || (n<128 && ((amb_pool()>>((n+12-amb.key)%12))&1)));
            }
        }
        /* Rendering the forecast must not consume the next cue or advance the motif. */
        struct cp_session plan=cp;
        amb_grid_cue_t cues[4];memcpy(cues,ambr.grid_cue,sizeof cues);
        cv_begin(240,147,ABG);
        amb_score(0);amb_score(AMB_ORCHESTRA);
        glow_fresh=1;zen_afterglow();
        assert(!memcmp(&plan,&cp,sizeof cp) && !memcmp(cues,ambr.grid_cue,sizeof cues));
        amb_set_generated(2,0);
        assert(!amb.layer[2].generated && !memcmp(amb.layer[2].notes,before[2].notes,16));
    }
    /* Save a mixed Auto and written arrangement, then load it over Garden. */
    unsigned seed=amb.policy.seed;
    amb_layer_t written=amb.layer[2];
    press(B_HOME);press(B_SAVE);press(B_REC);
    assert(amb_slot_state[0]==AMB_SAVED);
    amb_fixture_scene(AMB_SCENE_GARDEN);
    assert(amb_recall(0) && amb.policy.active[1]==AMB_COUNTERPOINT);
    assert(amb.policy.seed==seed && amb.layer[0].generated && !amb.layer[2].generated);
    assert(!memcmp(amb.layer[2].notes,written.notes,16));
    /* No song change while browsing, cancelling or recalling a preset. */
    amb_fixture_scene(AMB_SCENE_DREAM_MOON);
    ambr.view=2;ambr.page=2;
    const amb_piece_t moon=amb;
    int delta=AMB_COUNTERPOINT-(int)amb_gen_style(1);
    amb_knob(1,delta);fm1_ms+=200;amb_input();
    amb_knob(1,-delta);fm1_ms+=401;amb_input();
    assert(!memcmp(&amb,&moon,sizeof amb));
    song.playing=1;ambr.last_play=1;ambr.step=47;
    amb_knob(1,delta);fm1_ms+=401;amb_input();
    assert(ambr.generate_queued==AMB_CP_TAKE && !amb.layer[0].generated);
    amb_knob(1,-delta);fm1_ms+=401;amb_input();
    assert(!ambr.generate_queued && !memcmp(&amb,&moon,sizeof amb));
    amb_controls.manual_arp[2].enabled=1;
    amb_knob(1,delta);fm1_ms+=401;amb_input();
    ambr.step=63;amb_step();assert(!amb.layer[0].generated);
    amb_step();assert(amb.layer[0].generated && !amb.layer[2].generated);
    assert(!ambr.generate_queued && cp.entered==64 && amb.policy.active[1]==AMB_COUNTERPOINT);
    amb_auto_tick();
    for(unsigned n=0;n<6;n++){
        unsigned last=reprise.away;
        amb_notices.travel=1;amb_landscape_turn(1);reprise_commit(1);
        if(n!=2 && n!=4)assert(last==reprise.away);
        assert(!(reprise.away & (reprise.away-1)));
    }
    song.playing=0;amb_fixture_scene(AMB_SCENE_GARDEN);cp_begin();
    assert(cp.seat[2]==0 && cp.seat[0]==1 && cp.seat[1]==2);
    puts("Counterpoint: 18 arrangements, 6 stages, in-pool voices, written patterns retained");
}
