/* SPDX-License-Identifier: GPL-3.0-only */
#define AMB_MAIN unused_amb_main
#define AMB_TEST_PRODUCTION_LIBRARY 1
#include "amb_native_test.c"

int main(void)
{
    memset(amb_nor,255,sizeof amb_nor);
    ui_power_on();fm6_init();amb_init();
    assert(eng_gone(ENGI_ANIMAL) && eng_live(ENGI_ANIMAL)==ENGI_ANALOG);
    amb_fixture_scene(AMB_SCENE_GARDEN);
    unsigned last=amb_playable_position(0,AMB_UTA_SLOT);
    assert(amb_sound_from_browser(0,last)==AMB_UTA_SLOT);
    assert(last<amb_sound_count(0));
    for(unsigned i=0;i<2;i++)amb_patch(i,0,AMB_UTA_SLOT);
    amb_render(FS/8);
    assert(amb_valid(&amb));
    assert(!strcmp(lyr_get(0),uta_default));
    ambr.view=1;ambr.page=1;ambr.bank=0;ambr.edit_layer=0;
    press(B_REC);assert(!uta_edit);
    press(B_EDIT);assert(uta_edit==1);
    assert(!memcmp(uta_draft,uta_default,strlen(uta_default)));
    turn(EN_PRESET,1);
    assert(!memcmp(uta_draft,"hoshi no uta",12) && !strcmp(lyr_get(0),uta_default));
    turn(EN_PRESET,-1);
    assert(!memcmp(uta_draft,uta_default,strlen(uta_default)));
    turn(EN_K1,1);turn(EN_K1+1,1);
    assert(uta_cursor==1);
    btn_down(B_HOME);frame();press(B_EDIT);btn_up(B_HOME);frame();
    assert(uta_edit && ambr.help==1 && amb_help_pages(0)==3 && amb_screen_card(&amb.layer[0])==H_uta_lyrics);
    turn(EN_SELECT,1);assert(ambr.help==2 && uta_cursor==1);
    turn(EN_SELECT,1);assert(ambr.help==3 && uta_cursor==1);
    press(B_HOME);assert(!ambr.help && uta_edit && uta_draft[0]=='i');
    press(B_HOME);
    assert(!uta_edit && !strcmp(lyr_get(0),uta_default));
    ambr.view=1;ambr.page=1;ambr.bank=0;ambr.edit_layer=0;
    press(B_EDIT);assert(uta_edit==1);
    turn(EN_K1,1);turn(EN_SELECT,1);press(B_OCTUP);press(B_OCTDN);
    press(B_REC);assert(!uta_edit && !strcmp(lyr_get(0),"ii ga shizumu tsuki ga noboru"));
    press(B_EDIT);assert(uta_edit==1);
    turn(EN_PRESET,1);turn(EN_PRESET,-1);
    assert(!memcmp(uta_draft,uta_line(0),strlen(uta_line(0))));
    press(B_EDIT);assert(!uta_edit && ambr.bank==1 && ambr.detail==0);
    turn(EN_SELECT,1);assert(ambr.detail==1);
    press(B_EDIT);assert(!ambr.bank);
    ambr.edit_layer=1;press(B_EDIT);turn(EN_PRESET,1);
    press(B_REC);assert(!strcmp(lyr_get(1),"hoshi no uta"));
    amb.layer[0].base[P_M1AMT]=-32;
    ambr.slot=0;amb_save();assert(amb_slot_state[0]==AMB_SAVED);
    amb_fixture_scene(AMB_SCENE_GARDEN);
    assert(amb_stage_slot(0));amb_install(&amb_pending);amb_render(FS);
    assert(!strcmp(uta_line(0),"ii ga shizumu tsuki ga noboru") && !strcmp(uta_line(1),"hoshi no uta"));
    assert(amb.layer[0].base[P_M1AMT]==-32 && !strcmp(lyr_get(1),"hoshi no uta"));
    assert(sing_language(0)==0 && sing_language(LG_JA)==LG_JA && !sing_language(LG_EN));
    assert(!amb_uta(&amb.layer[2]));
    amb_patch(2,AMB_SAMPLE_ROLE,0);amb.layer[2].base[P_E0]=AMB_MIC_SOURCE;
    amb_take_t *take=amb_current_take();
    memset(take,0,sizeof *take);
    take->format=1;take->length=AMB_TAKE_FRAMES;take->root=60;
    for(unsigned i=0;i<AMB_TAKE_BLOCKS;i++)take->block[i][1]=1;
    ambr.slot=1;amb_save();assert(amb_slot_state[1]==AMB_SAVED);
    assert(amb_stage_slot(1) && amb_load_take);
    assert(!strcmp(uta_pending[1],"hoshi no uta"));
    assert(!memcmp(&amb_pending_song.legacy.take,take,sizeof *take));
    puts("Japanese Pad picker, panel edit/apply/cancel, independent layers and saved lyrics OK");
    return 0;
}
