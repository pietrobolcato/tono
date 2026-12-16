/* SPDX-License-Identifier: GPL-3.0-only */
#define AMB_MAIN unused_tono_main
#include "amb_native_test.c"

/* Exercise old saved timer bytes through cold recall. The only clock
 * allowed to make decisions now is the one visible under Movement. */
int main(void)
{
    memset(amb_nor,255,sizeof amb_nor);
    ui_power_on();amb_init();amb_fixture_scene(AMB_SCENE_GARDEN);
    amb_controls.walk[5]|=28;
    amb.policy.memory|=32|128;
    memset(amb_controls.breaks,1,4);
    memcpy(amb_controls.lanes,(uint8_t[]){2,1,1,2,1,1},6);
    amb_walk_adjust(1,999);
    ambr.view=3;ambr.slot=0;amb_save();
    amb_fixture_scene(AMB_SCENE_303_FELLOWS);
    assert(amb_recall(0) && amb_walk_value(1)==512);
    assert(amb_controls.breaks[0] && amb_controls.lanes[1]);
    ambr.view=0;song.playing=1;
    uint8_t original[4];memcpy(original,amb.policy.active,3);original[3]=amb.policy.variation;
    amb_layer_t layers[4];memcpy(layers,amb.layer,sizeof layers);
    for(unsigned b=0;b<128;b++){
        ambr.step=b*16;fm1_ms+=3000;amb_auto_tick();amb_ensemble_downbeat();
        assert(!travel.chapter && !memcmp(original,amb.policy.active,3));
        assert(amb.policy.variation==original[3] && !memcmp(layers,amb.layer,sizeof layers));
    }
    /* Old opt-outs cannot silently veto the unified engine. */
    amb_landscape_start();journey.scene_pending=1;ambr.step=128*16;
    amb_ensemble_downbeat();assert(!journey.scene_pending);
    amb.layer[0].generated=0;
    for(unsigned i=0;i<40;i++){
        unsigned before[4];for(int k=0;k<4;k++)before[k]=amb.layer[k].role;
        role_serial++;amb_change_role();
        unsigned diff=0;
        for(int k=0;k<4;k++){
            diff+=before[k]!=amb.layer[k].role;
            ambr.fade_slot[k]=ambr.handoff[k]=0;
        }
        assert(before[0]==amb.layer[0].role && diff<=1 && amb_valid(&amb));
    }
    journey.scene_pending=journey.role_due=1;
    amb_journey_adjust(3,-1);assert(!journey.scene_pending && !journey.role_due && !auto_walk.armed);
    amb_journey_adjust(3,1);amb_auto_tick();assert(auto_walk.due==ambr.step+512*16);
    song.playing=0;ambr.view=2;ambr.page=2;
    for(unsigned i=1;i<AMB_MENU_GENERATE;i++){
        ambr.local_preset=i+1;amb_apply_page_preset();
        assert(!memcmp(amb.policy.active,amb_generate_menu[i].recipe->values,3));
    }
    uint8_t *user=amb_user_recipe(0);
    memcpy(user,original,4);user[3]|=128;
    ambr.local_preset=AMB_MENU_GENERATE+1;amb_apply_page_preset();
    assert(!memcmp(amb.policy.active,original,3) && amb.policy.variation==original[3]);
    puts("Retired timers inert, Auto pause and fresh wait, manual protection and Generate recall PASS");
}
