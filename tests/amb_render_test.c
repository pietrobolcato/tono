/* SPDX-License-Identifier: GPL-3.0-only */
/* Bounds/overlap audit of Tono's real bitmap renderer at exactly 240x240. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void ar_text(int,int,int,int,const char*,unsigned);
static void ar_begin(void);
static void ar_cover(int,int,int,int);
static void ar_blit(int,int,unsigned);
#define GFX_HOOK_TEXT(a,b,c,d,s,f) ar_text(a,b,c,d,s,f)
#define GFX_HOOK_BEGIN() ar_begin()
#define GFX_HOOK_COVER(a,b,c,d) ar_cover(a,b,c,d)
#define GFX_HOOK_BLIT(x,y,r) ar_blit(x,y,r)
#define GFX_HOOK_PIXELS(n) ((void)0)
#define AMB_MAIN unused_amb_main
#include "amb_native_test.c"
typedef struct {int x0,y0,x1,y1;char s[40];} abox;
static abox ar_boxes[100];static unsigned ar_n,ar_bad,ar_frames,ar_version,ar_cue,ar_parts;static const char *ar_name;
static void ar_begin(void){ar_n=0;}
static void ar_cover(int a,int b,int c,int d)
{unsigned i;for(i=0;i<ar_n;i++)if(ar_boxes[i].x0>=a && ar_boxes[i].y0>=b && ar_boxes[i].x1<=c && ar_boxes[i].y1<=d)ar_boxes[i].s[0]=0;}
static void ar_text(int a,int b,int c,int d,const char *s,unsigned f)
{
    if(!strcmp(s,"v" TONO_RELEASE_VERSION))ar_version++;
    if(ambr.help)assert(strcmp(s,"ON THIS SCREEN"));
    if(!ambr.help){
        assert(!strstr(s,"REC  ") && !strstr(s,"SELECT SLOT") && !strstr(s,"SELECT chooses"));
        assert(!strstr(s,"PRESETS  Browse"));
    }
    if(ambr.evolve_open && !ambr.help){
        assert(strcmp(s,"AUTO") && strcmp(s,"ALGO Choose action"));
        if(ambr.evolve_role<8)assert(strcmp(s,amb_proposed_sound(ambr.evolve_role,ambr.evolve_patch)));
        assert(strcmp(s,amb_current_sound(&amb.layer[ambr.evolve_layer])));
    }
    if(!strcmp(s,"SELECT TARGET / EDIT / SCL ENSEMBLE") ||
       !strcmp(s,"MASTER controls the selected level."))assert(ambr.help);
    if(!strcmp(s,"EDIT  Timing and reach") || !strcmp(s,"EDIT  Back to Travel") ||
       !strcmp(s,"REC apply / HOME cancel"))assert(b<93);
    if(f&2u){printf("CLIPPED %s %s\n",ar_name,s);ar_bad++;}
    assert(ar_n<100);ar_boxes[ar_n]=(abox){a,b,c,d,{0}};strncpy(ar_boxes[ar_n++].s,s,39);
}
static void ar_blit(int x,int y,unsigned row)
{
    unsigned i,j;(void)row;
    if(y==27 && ar_name && !strncmp(ar_name,"cp_preview_",11)){
        const char *cue=song.playing?"On next 4-bar mark":"Apply now";
        for(i=0;i<ar_n;i++)ar_cue+=!strcmp(ar_boxes[i].s,cue);
    }
    /* The 27-row title strip is sent separately. Preset labels and
     * Counterpoint choices are in the body, in strip coordinates. */
    if(y==27 && ar_name){
        if(!strncmp(ar_name,"cp_preview_",11)){
            unsigned found=0,mode=0,change=0,automatic=0;
            for(i=0;i<ar_n;i++){
                const char *s=ar_boxes[i].s;
                if(*s=='L' && s[1]>='1' && s[1]<='4' && !s[2])found|=1u<<(s[1]-'1');
                mode+=!strcmp(s,"Keeps your pace and memory.");
                change+=!strcmp(s,"Switch to Auto");
                automatic+=!strcmp(s,"Already on Auto");
            }
            unsigned expected=0,eligible=0;
            for(i=0;i<4;i++)if(cp_eligible(i)){
                eligible|=1u<<i;
                if(!amb.layer[i].generated)expected|=1u<<i;
            }
            ar_parts++;
            assert(mode==1 && found==(expected?expected:eligible));
            assert(change==!!expected && automatic==(!expected && !!eligible));
        }
        const char *expected=0;
        if(!strcmp(ar_name,"sound_proposal"))
            expected=amb_sound_group(amb.layer[ambr.edit_layer].role,ambr.proposal);
        else if(!strncmp(ar_name,"preset_",7) && ambr.piece_preview!=255 &&
                (ambr.piece_preview>=AMB_SCENE_LAST_TRAM || ambr.piece_preview==AMB_SCENE_GARDEN ||
                 ambr.piece_preview==AMB_SCENE_INN))
            expected=amb_piece_group(ambr.piece_preview);
        if(expected){
            unsigned found=0;
            for(i=0;i<ar_n;i++){
                const abox *box=&ar_boxes[i];
                if(box->x0>=60 && box->x1<=151 && box->y0+y>=29 && box->y1+y<=60 &&
                   !strcmp(box->s,expected))found++;
            }
            if(found!=1)fprintf(stderr,"%s role %u proposal %u expected label %s, found %u\n",
                ar_name,amb.layer[ambr.edit_layer].role,ambr.proposal,expected,found);
            assert(found==1);
        }
    }
    for(i=0;i<ar_n;i++) {
        abox *a=&ar_boxes[i];if(!a->s[0])continue;
        if(!strcmp(a->s,"EDIT  Timing and reach") || !strcmp(a->s,"EDIT  Back to Travel") ||
           !strcmp(a->s,"REC apply / HOME cancel"))assert(a->y0+y>=219);
        if(a->x0+x<0 || a->y0+y<0 || a->x1+x>240 || a->y1+y>240){printf("BOUNDS %s %s\n",ar_name,a->s);ar_bad++;}
        for(j=0;j<i;j++) {
            abox *b=&ar_boxes[j];if(!b->s[0])continue;
            if(a->x0<b->x1 && a->x1>b->x0 && a->y0<b->y1 && a->y1>b->y0){printf("OVERLAP %s '%s' '%s'\n",ar_name,a->s,b->s);ar_bad++;}
        }
    }
}
static void ar_save(const char *name,const char *dir)
{
    unsigned x,y;FILE *f;char path[256];
    snprintf(path,sizeof path,"%s/%s.ppm",dir,name);f=fopen(path,"wb");assert(f);fprintf(f,"P6\n240 240\n255\n");
    for(y=0;y<240;y++)for(x=0;x<240;x++){
        uint16_t c=swap16(host_screen[y*240+x]);unsigned char rgb[3]={(unsigned char)((c>>11)*255/31),(unsigned char)(((c>>5)&63)*255/63),(unsigned char)((c&31)*255/31)};fwrite(rgb,1,3,f);
    }
    fclose(f);
}
static void ar_frame(const char *name,const char *dir,int save)
{
    ar_cue=ar_parts=0;
    ar_name=name;ambr.dirty=1;amb_draw();ar_frames++;
    if(!strncmp(name,"cp_preview_",11))assert(ar_cue==1 && ar_parts==1);
    if(!ambr.zen || ambr.view || ambr.help){
        assert(swap16(host_screen[6*240+8])==AINK); /* T cap */
        assert(swap16(host_screen[12*240+22])==ABG); /* first o counter */
    }else{
        uint16_t ink=swap16(host_screen[6*240+8]);
        assert(ink==(TE_DARK?0xffff:0));
        assert(!ar_n); /* wordmark geometry only; no HUD text in either strip */
    }
    assert(glyph(&AF_TONO_NAV,'n')==(unsigned)glyph_at(&AF_TONO_NAV,'n'));
    if(!strcmp(name,"sound_proposal") || !strncmp(name,"navigation_",11)){
        unsigned sel=0,cancel=0,group=0;
        for(unsigned i=0;i<ar_n;i++){
            sel|=!strcmp(ar_boxes[i].s,"SEL");
            cancel|=!strcmp(ar_boxes[i].s,"Cancel");
            group|=!strcmp(ar_boxes[i].s,"Group");
        }
        assert(sel && (strcmp(name,"sound_proposal") || (cancel && group)));
        if(strstr(name,"_presets"))assert(group);
    }
    if(!strcmp(name,"home_footer")){
        int target=-1,ensemble=-2,help=-3;
        for(unsigned i=0;i<ar_n;i++){
            if(!strcmp(ar_boxes[i].s,"Mix/layer"))target=ar_boxes[i].y0;
            if(!strcmp(ar_boxes[i].s,"Ensemble"))ensemble=ar_boxes[i].y0;
            if(!strcmp(ar_boxes[i].s,"Help"))help=ar_boxes[i].y0;
        }
        /* The slash extends one pixel above the capital letters. */
        assert(target>=0 && target+1==ensemble && help>ensemble);
    }
    if(ambr.evolve_open || ambr.proposal!=255 || ambr.local_preset || ambr.reset_pending || ambr.piece_preview!=255){
        for(unsigned i=0;i<ar_n;i++)assert(strcmp(ar_boxes[i].s,"WARMTH") && strcmp(ar_boxes[i].s,"DENSITY") && strcmp(ar_boxes[i].s,"SUSTAIN"));
    }
    if(save)ar_save(name,dir);
}
static void ar_splash(const char *dir)
{
    static uint16_t settled[240*240];
    const unsigned index_pixel=64*240+120;
    uint32_t palette=settings.palette,prefs=ui_prefs;
    settings.palette=UI_JIANT_INDEX;
    palette_set(settings.palette);
    ar_name="tono_boot_start";
    spl_anim=1;
    ui_prefs&=~PREF_ANIM_OFF;
    draw_splash();
    assert(ar_version==1);
    ar_save(ar_name,dir);ar_frames++;
    assert(swap16(host_screen[index_pixel])!=TONO_ORANGE);
    assert(swap16(host_screen[0])==TONO_PAPER);

    ar_name="tono_boot_sweep";
    splash_write(SPL_WRITE*3/4);
    ar_save(ar_name,dir);ar_frames++;
    assert(swap16(host_screen[index_pixel])!=TONO_ORANGE);
    memcpy(settled,host_screen,sizeof settled);

    ar_name="tono_boot_final";
    splash_write(SPL_WRITE);
    ar_save(ar_name,dir);ar_frames++;
    assert(memcmp(settled,host_screen,sizeof settled));
    assert(swap16(host_screen[index_pixel])==TONO_ORANGE);
    memcpy(settled,host_screen,sizeof settled);
    {
        uint64_t sent=ui_sent_px;
        splash_write(SPL_WRITE+SPL_HOLD-1);
        assert(ui_sent_px==sent);
        assert(!memcmp(settled,host_screen,sizeof settled));
    }
    ar_name="tono_boot_motion_off";
    ui_prefs|=PREF_ANIM_OFF;
    draw_splash();
    splash_write(0);
    assert(!memcmp(settled,host_screen,sizeof settled));
    ar_frames++;

    ar_name="tono_boot_mono";
    settings.palette=UI_BW_INDEX;
    palette_set(settings.palette);
    draw_splash();
    assert(swap16(host_screen[0])==T_BG && T_BG!=T_TEXT);
    for(unsigned i=0;i<240*240;i++){
        uint16_t c=swap16(host_screen[i]);
        assert((c>>11)==(c&31u) && abs((int)((c>>5)&63u)/2-(int)(c&31u))<=1);
    }
    ar_save(ar_name,dir);ar_frames++;
    settings.palette=UI_JIANT_INDEX;
    palette_set(settings.palette);
    for(unsigned theme=THEME_TE_DARK;theme<=THEME_TE_LIGHT;theme++){
        while(amb_theme()!=theme)amb_theme_turn(1);
        ui_prefs&=~PREF_ANIM_OFF;
        draw_splash();
        assert(swap16(host_screen[0])==ABG);
        memcpy(settled,host_screen,sizeof settled);
        splash_write(SPL_WRITE);
        assert(memcmp(settled,host_screen,sizeof settled));
        for(unsigned lane=0;lane<4;lane++)
            assert(swap16(host_screen[(TONO_ART_Y+88)*240+TONO_ART_X+46+lane*23])==amb_accent(lane));
        ar_save(theme==THEME_TE_DARK?"boot_te_dark":"boot_te_light",dir);
        memcpy(settled,host_screen,sizeof settled);
        ui_prefs|=PREF_ANIM_OFF;draw_splash();
        assert(!memcmp(settled,host_screen,sizeof settled));
    }
    amb_theme_turn(1);
    settings.palette=palette;
    palette_set(settings.palette);
    ui_prefs=prefs;
}
int main(int argc,char **argv)
{
    unsigned role,page,bank,target,fx,style;char name[80];const char *dir=argc>1?argv[1]:".";
    memset(amb_nor,255,sizeof amb_nor);ui_power_on();amb_init();amb_fixture_scene(0);
    ar_splash(dir);
    /* Only show parts the take can actually convert. Check all three
     * Memory captions, including the case where both Roam lanes are off. */
    amb_fixture_scene(AMB_SCENE_DREAM_MOON);
    ambr.view=2;ambr.page=2;ambr.local_preset=1;
    for(unsigned m=0;m<6;m++){
        amb_controls.walk[3]=1<<(m%4);amb_controls.walk[5]=m&1;
        snprintf(name,sizeof name,"cp_preview_memory_%u",m);
        ar_frame(name,dir,1);
    }
    amb.layer[1].generated=1;amb_controls.manual_arp[2].enabled=1;
    ar_frame("cp_preview_mixed",dir,1);
    song.playing=1;ar_frame("cp_preview_playing",dir,1);song.playing=0;
    amb.layer[0].generated=amb.layer[3].generated=1;
    ar_frame("cp_preview_auto",dir,1);
    for(unsigned i=0;i<4;i++){amb.layer[i].generated=0;amb_controls.manual_arp[i].enabled=1;}
    ar_frame("cp_preview_none",dir,1);
    ambr.local_preset=0;amb_fixture_scene(0);
    /* A scale edit changes the corresponding printed key and leaves the
     * other eleven tiles intact. Sample the fill above each note label. */
    ambr.view=2;ambr.page=1;
    unsigned original_pool=amb_pool(),rel=1;
    ar_frame("field_harmony",dir,0);
    uint16_t fills[12];
    for(unsigned j=0;j<12;j++)fills[j]=host_screen[79*240+19+j*17];
    amb_pool_set(original_pool^(1u<<rel));ar_frame("field_harmony_edit",dir,0);
    for(unsigned j=0;j<12;j++)assert((fills[j]!=host_screen[79*240+19+j*17])==(j==rel));
    amb_fixture_scene(0);ambr.view=0;
    for(target=0;target<5;target++){amb_target(target);snprintf(name,sizeof name,"home_%u",target);ar_frame(name,dir,1);}
    amb_target(4);fm1_ms=10000;amb_master(0,0);amb_master(800,0);ar_frame("layer_level_feedback",dir,1);
    fm1_ms+=1200;ar_frame("master_after_level_feedback",dir,1);
    for(role=0;role<NELEM(AMB_ROLE);role++){
        amb_patch(0,role,0);ambr.target=1;ambr.edit_layer=0;ambr.view=1;
        for(page=0;page<7;page++)for(bank=0;bank<(page==1?(role==6?3u:2u):1u);bank++)for(fx=0;fx<(page==5?7u:1u);fx++){
            ambr.page=(uint8_t)page;ambr.bank=(uint8_t)bank;ambr.fx=(uint8_t)fx;
            snprintf(name,sizeof name,"role_%u_page_%u_bank_%u_fx_%u",role,page,bank,fx);ar_frame(name,dir,role==0 || role==6);
        }
    }
    for(role=0;role<6;role++){
        amb_patch(0,role,0);ambr.view=1;ambr.page=1;ambr.bank=1;
        for(bank=0;bank<3;bank++){ambr.detail=(uint8_t)bank;snprintf(name,sizeof name,"details_role_%u_group_%u",role,bank);ar_frame(name,dir,1);}
    }
    amb_patch(0,5,2);ambr.view=1;ambr.page=1;ambr.bank=0;ar_frame("texture_high_air",dir,1);
    ambr.page=4;ambr.recording=0;amb.layer[0].generated=0;amb.layer[0].notes[ambr.cursor]=60;ar_frame("texture_manual_clear",dir,1);
    ambr.view=1;ambr.page=0;ambr.reset_pending=1;ar_frame("track_restore",dir,1);ambr.reset_pending=0;
    ambr.view=1;ambr.page=3;for(style=0;style<5;style++){
        amb.layer[0].base[P_LWAVE]=(int16_t)style;trk[0].p[P_LWAVE]=(int16_t)style;trk[0].lfo_ph=0xc0000000u;
        snprintf(name,sizeof name,"lfo_shape_%u",style);ar_frame(name,dir,1);
    }
    ambr.view=2;for(page=0;page<5;page++)for(fx=0;fx<(page==3?5u:1u);fx++){
        ambr.page=(uint8_t)page;ambr.fx=(uint8_t)fx;snprintf(name,sizeof name,"global_%u_fx_%u",page,fx);ar_frame(name,dir,1);
    }
    ambr.page=2;
    for(page=0;page<3;page++)for(style=0;style<amb_style_count(page);style++){
        amb_policy_choose(&amb.policy,page,style,0);snprintf(name,sizeof name,"generate_%u_%u",page,style);ar_frame(name,dir,style>=7 || style==5);
    }
    for(role=0;role<NELEM(AMB_ROLE);role++){
        amb_patch(0,role,0);ambr.view=1;ambr.page=4;
        for(bank=0;bank<2;bank++){
            amb.layer[0].generated=(uint8_t)bank;snprintf(name,sizeof name,"pattern_role_%u_%s",role,bank?"auto":"manual");ar_frame(name,dir,1);
        }
    }
    amb.layer[0].generated=0;ambr.bank=1;amb_controls.melody[0]=5;
    memset(amb.layer[0].notes,0,16);
    amb.layer[0].notes[0]=60;amb.layer[0].notes[4]=64;amb.layer[0].notes[8]=67;amb.layer[0].notes[12]=64;
    melody_pass[0].offset[12]=-2;
    ar_frame("evolve_melody",dir,1);
    assert(amb_screen_card(&amb.layer[0])==H_evolve_melody);
    assert(amb_knob_card(&amb.layer[0],1)==H_evolve_melody+1);
    ambr.bank=0;amb_controls.melody[0]=0;ambr.view=2;ambr.page=2;ambr.notice[0]=0;fm1_ms=5000;
    ar_frame("generate_guidance",dir,1);
    ambr.view=1;ambr.page=0;ambr.proposal=1;ar_frame("role_proposal",dir,1);ambr.proposal=255;
    ambr.page=4;ambr.recording=1;ar_frame("pattern_recording",dir,1);ambr.recording=0;
    amb_say("MASTER: PICKUP SAVED LEVEL");ar_frame("footer_notice",dir,1);ambr.notice[0]=0;
    ambr.view=1;ambr.page=6;amb.layer_eq[0][0]=6;amb.layer_eq[0][2]=-3;ar_frame("layer_eq",dir,1);
    ambr.handoff[0]=1;ambr.view=1;ambr.page=1;ar_frame("release_pending",dir,1);ambr.handoff[0]=0;
    ambr.view=0;ambr.proposal=2;ar_frame("chord_proposal",dir,1);ambr.proposal=255;
    for(style=0;style<NELEM(AMB_SCENE)+AMB_SLOTS;style++){ambr.piece_preview=(uint8_t)style;snprintf(name,sizeof name,"preset_%u",style);ar_frame(name,dir,style==AMB_SCENE_EVENING_ARRAY || style==AMB_SCENE_FUMAROLE || style==AMB_SCENE_EMBER_MERIDIAN || style==AMB_SCENE_COLD_DESERT || style==AMB_SCENE_303_FELLOWS || style==AMB_SCENE_ANALOG_DAYS || style==AMB_SCENE_ANALOG_WARM);}
    ambr.piece_preview=AMB_SCENE_303_FELLOWS;
    for(style=0;style<NELEM(amb_handoff_names);style++){
        recall_layers=(uint8_t)style;
        snprintf(name,sizeof name,"handoff_%u",style);
        ar_frame(name,dir,1);
    }
    recall_layers=0;
    ambr.piece_preview=255;ambr.view=3;
    for(style=0;style<AMB_SLOTS;style++){
        memset(amb_tags[style].ch,23,7);amb_tags[style].icon=style%8+1;
    }
    amb_slot_state[31]=AMB_SAVED;amb_slot_edit(31);
    for(unsigned page=1;page<=5;page++){
        ambr.help=page;snprintf(name,sizeof name,"slot_man_%u",page);ar_frame(name,dir,1);
    }
    ambr.help=0;amb_knob(3,1);ar_frame("slot_name_only",dir,1);
    amb_save_slot=32;ar_frame("slot_queued",dir,1);amb_save_slot=0;amb_slot_edit(31);
    for(style=0;style<AMB_SLOTS;style++){amb_slot_edit(style);ambr.overwrite=style%2;snprintf(name,sizeof name,"save_%u",style);ar_frame(name,dir,1);}
    /* K3 changes the draft immediately. Check all six families against
     * each actual surface, including inverted selection and Dial's header. */
    unsigned saved_theme=amb_theme();
    for(unsigned theme=0;theme<THEME_COUNT;theme++){
        while(amb_theme()!=theme)amb_theme_turn(1);
        uint16_t symbols[AMB_SLOT_ICONS][9]={0};
        amb_slot_edit(0);ambr.overwrite=0;
        for(unsigned icon=0;icon<AMB_SLOT_ICONS;icon++){
            amb_tags[1].icon=icon+1;
            ar_frame("save_icon",dir,0);
            uint16_t sel=amb_slot_ink(icon,AINK),title=amb_slot_ink(icon,SCOPE_BG);
            uint16_t other=amb_slot_ink(icon,ASEL);
            for(unsigned prev=0;prev<icon;prev++){
                assert((amb_slot_ink(prev,AINK)==sel)==(prev/8==icon/8));
                assert((amb_slot_ink(prev,ASEL)==other)==(prev/8==icon/8));
            }
            for(unsigned y=0;y<9;y++)for(unsigned x=0;x<12;x++){
                int pixel=swap16(host_screen[(64+y)*240+16+x])==sel;
                assert(pixel==(swap16(host_screen[(64+y)*240+44+x])==other));
                assert(pixel==(swap16(host_screen[(33+y)*240+15+x])==title));
                if(pixel)symbols[icon][y]|=1u<<x;
            }
            assert(memcmp(symbols[icon],(uint16_t[9]){0},sizeof symbols[icon]));
            for(unsigned prev=0;prev<icon;prev++)
                assert(memcmp(symbols[icon],symbols[prev],sizeof symbols[icon]));
            amb_knob(2,1);
        }
        assert(!amb_draft.icon);
        for(unsigned i=0;i<AMB_SLOTS;i++){
            amb_slot_state[i]=AMB_SAVED;
            amb_tags[i].icon=(i*7)%AMB_SLOT_ICONS+1;
        }
        memcpy(amb_tags[6].ch,(uint8_t[]){19,21,14,19,5,20,0},7); /* SUNSET */
        amb_slot_edit(6);
        snprintf(name,sizeof name,"slot_colours_%u",theme);ar_frame(name,dir,1);
    }
    while(amb_theme()!=saved_theme)amb_theme_turn(1);
    amb_fixture_scene(7);ambr.view=4;ar_frame("ensemble",dir,1);
    ambr.view=0;ambr.help=1;
    assert(amb_screen_card(&amb.layer[0])==H_home+!!ambr.target);
    ar_frame("home_help",dir,1);
    ambr.view=1;ambr.page=1;ambr.help=1;ar_frame("vowel_help",dir,1);
    for(role=0;role<NELEM(AMB_ROLE);role++){
        amb_patch(0,role,role==0?10:0);
        for(page=0;page<7;page++)for(bank=0;bank<(page==1?(role==6?3u:2u):1u);bank++){
            ambr.page=page;ambr.bank=bank;
            for(fx=0;fx<(page==5?7u:1u);fx++){ambr.fx=fx;ar_frame("layer_help",dir,0);}
        }
    }
    ambr.view=2;for(page=0;page<5;page++){
        ambr.page=page;for(fx=0;fx<(page==3?5u:1u);fx++){ambr.fx=fx;ar_frame("global_help",dir,0);}
    }
    for(unsigned view=0;view<=2;view++){
        ambr.view=view;ambr.bank=0;
        unsigned pages=view==1?7:view==2?8:1;
        for(page=0;page<pages;page++){
            ambr.page=page;
            unsigned variants=view==0?2:view==2 && page==3?4:1;
            for(unsigned v=0;v<variants;v++){
                if(!view)amb_target(v);else ambr.fx=v;
                unsigned leaves=amb_help_pages(0);
                if(view==2 && page==2)assert(leaves==18); /* Counterpoint and Orchestra have dedicated leaves. */
                for(ambr.help=1;ambr.help<=leaves;ambr.help++){
                    snprintf(name,sizeof name,"manual_%u_%u_%u_%u",view,page,v,ambr.help);
                    ar_frame(name,dir,!view || (view==2 && page==2) || (view==1 && (page==3 || page==0)));
                }
            }
        }
    }
    ambr.help=0;amb_fixture_scene(0);
    for(unsigned theme=0;theme<THEME_COUNT;theme++){
        ambr.view=2;ambr.page=5;if(theme)turn(EN_SELECT,1);
        for(unsigned k=0;k<4;k++)turn(EN_K1+k,1);
        assert(amb_theme()==theme);
        ambr.view=0;
        song.cpu_q8=320;
        song.batt_raw=565;
        amb.global[G_BPM]=140;
        amb_target(0);
        amb.layer[3].reserved=0xa1;
        for(unsigned layer=0;layer<4;layer++)amb_bar_octave[layer]=-3;
        snprintf(name,sizeof name,"home_status_%u",theme);ar_frame(name,dir,1);
        memset(amb_bar_octave,0,sizeof amb_bar_octave);
        assert(swap16(host_screen[95*240+98])==AQUEUE);
        amb.layer[3].reserved=0;
        assert(swap16(host_screen[12*240+218])==AINK);
        assert(swap16(host_screen[12*240+221])==AINK);
        assert(swap16(host_screen[12*240+224])==ABG);
        assert(swap16(host_screen[12*240+235])==ABG);
        usb.config=1;
        snprintf(name,sizeof name,"home_usb_power_%u",theme);ar_frame(name,dir,1);
        assert(swap16(host_screen[12*240+235])==AQUEUE);
        usb.suspended=1;
        ar_frame("home_usb_suspended",dir,0);
        assert(swap16(host_screen[12*240+235])==ABG);
        usb.config=usb.suspended=0;
        song.batt_raw=0;
        ar_frame("home_battery_unread",dir,0);
        assert(swap16(host_screen[12*240+218])==ABG);
        song.cpu_q8=0;
        amb.global[G_BPM]=72;
        ambr.view=2;ambr.page=7;
        for(timing_tab=0;timing_tab<NELEM(timing_names);timing_tab++){
            snprintf(name,sizeof name,"timing_%u_%u",theme,timing_tab);
            ar_frame(name,dir,1);
        }
        timing_tab=0;
        ambr.view=0;ambr.zen=1;
        for(unsigned sample=0;sample<11;sample++){
            ambr.zen_scene=sample>=4;ambr.step=2+(sample<4?sample*32:(sample-4)*64);
            snprintf(name,sizeof name,"zen_%u_%u",theme,sample);ar_frame(name,dir,1);
        }
        ambr.zen=ambr.zen_scene=0;
        for(unsigned view=0;view<5;view++){
            ambr.view=view;
            unsigned pages=view==1?NELEM(AMB_EDIT):view==2?NELEM(AMB_GLO):1;
            for(ambr.page=0;ambr.page<pages;ambr.page++){
                snprintf(name,sizeof name,"theme_%u_view_%u_page_%u",theme,view,ambr.page);
                ar_frame(name,dir,1);
                for(unsigned module=0;module<(view==1 && ambr.page==5?NELEM(amb_layer_fx_names):view==2 && ambr.page==3?5u:1u);module++){
                    ambr.fx=module;
                    if(!amb_local_count())continue;
                    for(unsigned choice=1;choice<=amb_local_count();choice++){
                        ambr.local_preset=choice;ar_frame("page_variation",dir,0);
                    }
                    ambr.local_preset=0;
                }
            }
        }
    }
    ambr.view=1;ambr.page=1;ambr.bank=0;ambr.edit_layer=0;
    for(role=0;role<NELEM(AMB_ROLE);role++){
        amb_patch(0,role,0);
        unsigned count=amb_sound_count(role);
        amb_auto_sound=amb_sound_from_browser(role,0);
        for(unsigned pos=0;pos<=count;pos++){
            ambr.proposal=pos;
            ar_frame("sound_proposal",dir,role==0 && pos==amb_browser_position(role,AMB_UTA_SLOT));
        }
    }
    ambr.proposal=255;
    for(unsigned theme=0;theme<THEME_COUNT;theme++){
        while(amb_theme()!=theme)amb_theme_turn(1);
        ambr.view=0;ambr.target=0;ambr.help=0;
        uint16_t ring[36*36];
        for(unsigned frame=0;frame<3;frame++){
            song.playing=frame==1;ambr.step=16;
            ar_frame("ring_motion",dir,0);
            int changed=0;
            for(unsigned y=0;y<36;y++)for(unsigned x=0;x<36;x++){
                uint16_t px=host_screen[(34+y)*240+185+x];
                if(frame==0)ring[y*36+x]=px;else changed|=ring[y*36+x]!=px;
            }
            if(frame)assert(changed==(frame==1 && theme!=THEME_DIETER));
        }
        ambr.notice[0]=0;
        unsigned original_target=ambr.target;
        btn_down(B_HOME);
        amb_target(0);ar_frame("held_home_master",dir,theme==0);
        amb_target(1);ar_frame("held_home_layer",dir,theme==0);
        btn_up(B_HOME);amb_target(original_target);
        ar_frame("home_footer",dir,theme==0);
        static uint16_t home[240*240];
        memcpy(home,host_screen,sizeof home);
        amb_say("Crossfade");
        snprintf(name,sizeof name,"toast_%u",theme);
        ar_frame(name,dir,1);
        for(unsigned y=0;y<240;y++)for(unsigned x=0;x<240;x++)
            if(y<223 || y>=236 || x<4 || x>=236)
                assert(home[y*240+x]==host_screen[y*240+x]);
        assert(home[229*240+220]!=host_screen[229*240+220]);
        ambr.notice_ms=fm1_ms-2500u;
        ar_frame("toast_expired",dir,0);
        assert(!memcmp(home,host_screen,sizeof home));
        ambr.evolve_open=1;ambr.evolve_layer=0;ambr.evolve_role=0;ambr.evolve_patch=1;
        ar_frame("evolution_keep",dir,theme==0);
        ambr.evolve_mode=1;ambr.evolve_role=255;
        ar_frame("evolution_no_role",dir,theme==0);
        ambr.evolve_mode=ambr.evolve_open=0;
        amb_patch(0,0,0);ambr.view=1;ambr.page=1;ambr.bank=1;ambr.detail=1;ambr.help=0;ambr.control_activity=0;ambr.notice[0]=0;ambr.level_feedback_active=0;
        snprintf(name,sizeof name,"navigation_%u_idle",theme);ar_frame(name,dir,1);
        uint16_t orange=host_screen[166*240+12];
        assert(orange==host_screen[31*240+9] && orange==host_screen[210*240+10]);
        amb_control_activity(1u<<(NB+EN_SELECT));
        snprintf(name,sizeof name,"navigation_%u_turn",theme);ar_frame(name,dir,1);
        assert(amb_nav_active(NC_SELECT) && !amb_nav_active(B_SCL));
        fm1_in.buttons=1u<<panel.btn[B_SCL];
        fm1_ms+=250;ambr.dirty=0;amb_draw();
        assert(!ambr.control_activity && !amb_nav_active(NC_SELECT) && amb_nav_active(B_SCL));
        fm1_in.buttons=0;
        host_released=1u<<panel.btn[B_SCL];
        amb_input();
        assert(amb_nav_active(B_SCL) && !amb_nav_active(NC_SELECT));
        fm1_ms+=250;amb_draw();assert(!amb_nav_active(B_SCL));
        ambr.view=0;ambr.bank=0;
        turn(EN_PRESET,1);
        assert(ambr.piece_preview!=255 && amb_nav_active(NC_PRESETS));
        snprintf(name,sizeof name,"navigation_%u_presets",theme);ar_frame(name,dir,1);
        press(B_HOME);
        assert(ambr.piece_preview==255 && amb_nav_active(B_HOME));
        ambr.view=1;ambr.page=0;
        turn(EN_ALGO,1);
        assert(ambr.proposal!=255 && amb_nav_active(NC_ALGO));
        snprintf(name,sizeof name,"navigation_%u_algo",theme);ar_frame(name,dir,1);
        press(B_HOME);
        assert(ambr.proposal==255);
        for(unsigned knob=EN_K1;knob<=EN_K4;knob++){
            turn(knob,1);
            assert(amb_nav_active(NB+knob));
        }
        amb_master(512,1);amb_master(768,0);
        assert(amb_nav_active(AMB_MASTER_CONTROL));
        ambr.notice[0]=0;
        for(role=0;role<NELEM(AMB_ROLE);role++){
            amb_patch(0,role,0);ambr.view=1;
            for(page=0;page<7;page++){
                ambr.page=page;ambr.bank=(page==1 || page==3);
                unsigned pages=amb_help_pages(0);
                for(unsigned h=1;h<=pages;h++){ambr.help=h;ar_frame("control_guide",dir,0);}
                ambr.help=0;
            }
        }
    }
    /* The edit layer may differ from the last HOME target. */
    ambr.view=1;ambr.bank=0;ambr.edit_layer=2;ambr.target=1;
    unsigned master=amb.master,home_gain=amb.layer[0].level;
    for(unsigned page=0;page<7;page++){
        ambr.page=page;
        amb.layer[2].level=64;
        amb_master(512,1);
        amb_master(1023,0);
        assert(amb.master==master && amb.layer[0].level==home_gain && amb.layer[2].level==127);
        snprintf(name,sizeof name,"edit_gain_%u",page);
        ar_frame(name,dir,1);
        int shown=0;
        for(unsigned i=0;i<ar_n;i++)shown|=!strcmp(ar_boxes[i].s,"LAYER GAIN 100%");
        assert(shown);
    }
    /* Exercise the busiest real-time readouts, including the longest
     * pitch spellings and two LFOs sharing a single destination. */
    for(unsigned theme=0;theme<THEME_COUNT;theme++){
        song.playing=0;amb_fixture_scene(AMB_SCENE_GARDEN);
        amb_theme_turn((int)theme-(int)amb_theme());ambr.notice[0]=0;
        ambr.view=2;ambr.page=6;ambr.bank=0;ambr.help=0;
        travel.ready=1;travel.paused=0;song.playing=1;
        reprise.cell.count=3;reprise.player=4;
        for(unsigned i=0;i<3;i++)reprise.cell.notes[i]=61+12*i;
        for(unsigned i=0;i<NELEM(reprise_names);i++){
            reprise.stage=i;ar_frame("memory_phrase",dir,0);
        }
        /* Check the maximum wait and both the draft and queued handoff. */
        amb_walk_adjust(2,999);amb_walk_adjust(1,120);ambr.step=160024;
        reprise.next=reprise.stage;auto_walk.armed=1;
        auto_walk.started=ambr.step;auto_walk.due=ambr.step+512*16;
        ar_frame("set_list_range",dir,0);
        amb_compass_browse(1);assert(ambr.proposal!=255);
        ar_frame("set_list_proposal",dir,0);
        amb_rec();ar_frame("set_list_queued",dir,0);
        amb_landscape_bar();ar_frame("set_list_result",dir,0);
        ambr.proposal=EXPLORE_PICK;
        for(int i=-100;i<=100;i+=50)for(int j=-100;j<=100;j+=50){
            travel.aim.x=i;travel.aim.y=j;
            ar_frame("explore_aim",dir,0);
        }
        travel.aim.left=EXPLORE_WAIT;ar_frame("explore_wait",dir,0);
        travel.aim.length=32;travel.aim.left=16;ar_frame("explore_go",dir,0);
        travel.aim.left=0;travel.aim.arrived=1;ar_frame("explore_live",dir,0);
        for(unsigned h=1;h<=amb_help_pages(0);h++){
            ambr.help=h;ar_frame("explore_help",dir,0);
        }
        ambr.help=0;ambr.proposal=255;travel.aim=(explore_t){0};
        ambr.page=0;amb.auto_index=7;
        ar_frame("drift_interval",dir,0);
        amb_turn_proposal(1,0);ar_frame("drift_chord",dir,0);
        ambr.proposal=255;
        ambr.view=0;ambr.page=0;amb_target(1);ambr.edit_layer=0;
        amb.layer[0].lfo_dest=amb_controls.second[0].dest=ROUTE_HOME_DENSITY;
        amb.layer[0].lfo_depth=amb_controls.second[0].depth=96;
        ar_frame("dual_link",dir,0);
        ambr.view=1;ambr.page=3;ar_frame("linked_range",dir,0);
        ambr.page=4;ambr.bank=2;amb.layer[0].generated=0;
        amb_controls.manual_arp[0].enabled=2;amb_controls.melody[0]=0x7d;
        ar_frame("arp_evolve",dir,0);
        for(unsigned h=1;h<=amb_help_pages(0);h++){
            ambr.help=h;ar_frame("arp_source_guide",dir,0);
        }
        ambr.help=0;
    }
    printf("Tono native bitmap audit: %u frames, %u clipping/bounds/overlap findings\n",ar_frames,ar_bad);return ar_bad?1:0;
}
