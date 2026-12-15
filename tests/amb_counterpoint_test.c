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
        assert(amb_rec_action()==REC_DIRECT);
        amb_rec();
        assert(amb.policy.active[1]==AMB_COUNTERPOINT && amb.policy.pending[1]==255);
        assert(amb_journey_style()==WALK_REPRISE && amb_walk_value(0)==WALK_BARS);
        for(unsigned k=0;k<4;k++){
            assert(amb.layer[k].generated);
            assert(!memcmp(amb.layer[k].notes,before[k].notes,16));
            assert(!memcmp(amb.layer[k].velocity,before[k].velocity,16));
            assert(amb.layer[k].speed==before[k].speed);
        }
        cp_begin();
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
        amb_score(0);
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
    puts("Counterpoint: 18 arrangements, 6 stages, in-pool voices, written patterns retained");
}
