/* SPDX-License-Identifier: GPL-3.0-only */
#define AMB_MAIN unused_amb_main
#define AMB_TEST_PRODUCTION_LIBRARY 1
#include "amb_native_test.c"

static void expect_rec_pulse(int expected)
{
    amb_leds();
    unsigned pos=led_pos[panel.btn[B_REC]];
    assert(pos!=255);
    assert(!!(fm1_led_breath[pos>>3] & (1u<<(pos&7)))==expected);
}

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
    expect_rec_pulse(0);turn(EN_PRESET,1);expect_rec_pulse(1);
    assert(!memcmp(uta_draft,"hoshi no uta",12) && !strcmp(lyr_get(0),uta_default));
    turn(EN_PRESET,-1);expect_rec_pulse(0);
    uta_load_draft("");assert(uta_draft_state(0)==UTA_BLANK);expect_rec_pulse(0);press(B_HOME);
    assert(!memcmp(uta_draft,uta_default,strlen(uta_default)));
    turn(EN_K1,1);turn(EN_K4,1);assert(uta_cursor==0);
    turn(EN_SELECT,1);
    assert(uta_cursor==1);
    btn_down(B_HOME);frame();press(B_EDIT);btn_up(B_HOME);frame();
    assert(uta_edit && ambr.help==1 && amb_help_pages(0)==4 && amb_screen_card(&amb.layer[0])==H_uta_lyrics);
    turn(EN_SELECT,1);assert(ambr.help==2 && uta_cursor==1);
    turn(EN_SELECT,1);assert(ambr.help==3 && uta_cursor==1);
    press(B_HOME);assert(!ambr.help && uta_edit && uta_draft[0]=='i');
    press(B_HOME);
    assert(uta_edit && !uta_draft_state(0));press(B_HOME);
    assert(!uta_edit && !strcmp(lyr_get(0),uta_default));
    ambr.view=1;ambr.page=1;ambr.bank=0;ambr.edit_layer=0;
    press(B_EDIT);assert(uta_edit==1);
    turn(EN_K1,1);turn(EN_SELECT,1);press(B_OCTUP);press(B_OCTDN);
    press(B_REC);assert(uta_edit && !uta_draft_state(0) && !strcmp(lyr_get(0),"ii ga shizumu tsuki ga noboru"));
    press(B_HOME);press(B_EDIT);assert(uta_edit==1);
    turn(EN_PRESET,1);turn(EN_PRESET,-1);
    assert(!memcmp(uta_draft,uta_line(0),strlen(uta_line(0))));
    press(B_EDIT);assert(!uta_edit && ambr.bank==1 && ambr.detail==0);
    turn(EN_SELECT,1);assert(ambr.detail==1);
    press(B_EDIT);assert(!ambr.bank);
    ambr.edit_layer=1;press(B_EDIT);turn(EN_PRESET,1);
    press(B_REC);assert(!strcmp(lyr_get(1),"hoshi no uta"));press(B_HOME);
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
    ambr.view=1;ambr.page=1;ambr.bank=0;ambr.edit_layer=1;
    press(B_EDIT);turn(EN_SELECT,2);turn(EN_K3,1);
    assert(uta_cursor==2 && !memcmp(uta_draft,"hoshi no uta",12));
    turn(EN_PRESET,1);assert(!memcmp(uta_draft,"la luz del mar",14));press(B_REC);
    assert(trk[1].p[P_VLANG]==LG_ES && !trk[1].p[P_VLYR]);
    turn(EN_K2,2);turn(EN_K4,1);press(B_HOME);
    assert(!trk[1].p[P_VLYR] && !uta_hold[1]);
    turn(EN_K2,2);turn(EN_K4,1);press(B_REC);
    assert(uta_hold[1] && !uta_hold[0]);
    assert(trk[1].p[P_VLANG]==LG_ES && trk[1].p[P_VLYR]==UTA_DRIFT);
    assert(trk[0].p[P_VLANG]==LG_JA && !trk[0].p[P_VLYR]);
    ambr.slot=2;amb_save();assert(amb_stage_slot(2));amb_install(&amb_pending);amb_render(FS);
    assert(trk[1].p[P_VLANG]==LG_ES && trk[1].p[P_VLYR]==UTA_DRIFT);
    assert(!strcmp(lyr_get(1),"la luz del mar"));
    sing_t cursor={0};
    char previous[32]={0};
    unsigned last_scene=3, lines=0;
    while(lines<200){
        unsigned before=cursor.phr;
        assert(sy_word_next(&trk[1],&cursor,LG_ES,UTA_DRIFT) && cursor.wns);
        if(cursor.phr==before)continue;
        const char *line=sing_w[1].verse;
        assert(strlen(line)<32 && strcmp(line,previous));
        if(!(lines%4))assert(cursor.tpl!=last_scene);
        else assert(cursor.tpl==last_scene);
        last_scene=cursor.tpl;
        strcpy(previous,line);
        lines++;
    }
    press(B_EDIT);turn(EN_K2,1);press(B_REC);
    assert(!trk[1].p[P_VLYR] && !strcmp(lyr_get(1),"la luz del mar"));press(B_HOME);
    for(unsigned pass=0;pass<2;pass++){
        unsigned lang=pass?LG_JA:LG_ES;
        for(unsigned form=UTA_SONG1;form<=UTA_DRIFT;form++){
            ambr.view=1;ambr.page=1;ambr.bank=0;ambr.edit_layer=1;
            press(B_EDIT);
            if(uta_language!=lang)turn(EN_K3,1);
            for(unsigned i=0;uta_form!=form && i<16;i++)turn(EN_PRESET,1);
            assert(uta_form==form);press(B_REC);
            assert(trk[1].p[P_VLYR]==form);
            sing_t voice={0}; char stanza[8][32];
            for(unsigned i=0;i<16;i++){
                unsigned before=voice.phr;
                do {assert(sy_word_next(&trk[1],&voice,lang,form));}while(before==voice.phr);
                char shown[32];uta_line_at(1,lang,form,i,shown);
                assert(!strcmp(shown,sing_w[1].verse));
                if(i<8)strcpy(stanza[i],sing_w[1].verse);
                else if(form!=UTA_DRIFT)assert(!strcmp(stanza[i%8],sing_w[1].verse));
            }
            char held[32];strcpy(held,sing_w[1].verse);
            char label[16]={0},value[24]={0};
            amb_knob_value(3,label,value);assert(!strcmp(label,"HOLD") && !strcmp(value,"Off"));
            press(B_OCTUP);assert(!uta_hold[1]);
            turn(EN_K4,1);turn(EN_K4,1);assert(uta_hold[1] && !uta_hold[0]);
            amb_knob_value(3,label,value);assert(!strcmp(value,"On"));
            unsigned generation=lyr_gen[1];
            press(B_REC);assert(uta_edit && uta_hold[1] && generation==lyr_gen[1]);
            press(B_OCTUP);assert(uta_hold[1]);
            for(unsigned i=0;i<24;i++){
                assert(sy_word_next(&trk[1],&voice,lang,form));
                assert(!strcmp(held,sing_w[1].verse));
            }
            turn(EN_K4,-1);turn(EN_K4,-1);assert(!uta_hold[1]);
            amb_knob_value(3,label,value);assert(!strcmp(value,"Off"));
            while(held[voice.to+voice.tl]){
                assert(sy_word_next(&trk[1],&voice,lang,form));
                assert(!strcmp(held,sing_w[1].verse));
            }
            assert(sy_word_next(&trk[1],&voice,lang,form));
            assert(strcmp(held,sing_w[1].verse));press(B_HOME);
        }
    }
    /* Look ahead on a real Drift voice, flip pronunciation while a line is in
     * flight, and recall the same written language with the song. */
    ambr.view=1;ambr.page=1;ambr.bank=0;ambr.edit_layer=1;
    uta_open(1);
    assert(uta_form==UTA_DRIFT && uta_language==LG_JA);
    sing_t *v=&sing[1];sing_block(&trk[1]);sy_reset(v);v->rst=0;
    while(v->phr<7)assert(sy_word_next(&trk[1],v,LG_JA,UTA_DRIFT));
    assert(uta_current_line(1)==6);
    turn(EN_SELECT,20);turn(EN_SELECT,1);assert(uta_read_line(6)==10);
    turn(EN_SELECT,-4);assert(uta_browse_line==-1);
    turn(EN_SELECT,2);assert(uta_browse_line==8 && v->phr==7 && !uta_draft_state(1));
    char ahead[32];uta_line_at(1,uta_words,uta_form,uta_browse_line,ahead);
    turn(EN_SELECT,-2);assert(uta_browse_line==-1);
    turn(EN_K3,1);assert(uta_words==LG_JA && uta_draft_state(1));
    assert(uta_current_line(1)==6);
    expect_rec_pulse(1);press(B_REC);expect_rec_pulse(0);sing_block(&trk[1]);
    assert(v->lang==LG_ES && !v->rst && v->phr==7 && !uta_draft_state(1));
    unsigned mixed=trk[1].p[P_VLYR];assert(mixed==(UTA_DRIFT|4));
    while(v->phr<9)assert(sy_word_next(&trk[1],v,LG_ES,mixed));
    assert(!strcmp(ahead,sing_w[1].verse));
    ambr.slot=3;amb_save();assert(amb_stage_slot(3));
    amb_install(&amb_pending);amb_render(FS/4);uta_open(1);
    assert(uta_language==LG_ES && uta_words==LG_JA && uta_form==UTA_DRIFT);
    puts("Spanish and Japanese Phrase, Song, Drift, Hold, navigation, help and save/recall OK");
    puts("Japanese Pad picker, panel edit/apply/cancel, independent layers and saved lyrics OK");
    return 0;
}
