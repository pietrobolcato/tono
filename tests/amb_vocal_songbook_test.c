/* SPDX-License-Identifier: GPL-3.0-only */
/* Exercise the vocal arrangements through PRESETS, REC and PLAY. Optional
 * file output captures exactly the same factory playback for listening. */
#define AMB_MAIN unused_amb_main
#define AMB_TEST_PRODUCTION_LIBRARY 1
#include "amb_native_test.c"

static void render_piece(unsigned index,unsigned alternate,unsigned solo,unsigned seconds,const char *path)
{
    unsigned scene=AMB_SCENE_TONI+index;
    memset(amb_nor,255,sizeof amb_nor);ui_power_on();fm6_init();amb_init();
    do { turn(EN_PRESET,1); } while(ambr.piece_preview!=scene);
    assert(ambr.view==0 && ambr.preset_position==AMB_SCENE_GARDEN);
    if(getenv("TONO_PRESET_SCREEN")){
        fm1_ms=3500;ambr.dirty=1;amb_draw();
        FILE *pic=fopen(getenv("TONO_PRESET_SCREEN"),"wb");assert(pic);
        fprintf(pic,"P6\n240 240\n255\n");
        for(unsigned i=0;i<240*240;i++){
            uint16_t c=swap16(host_screen[i]);unsigned char rgb[]={(c>>11)*255/31,((c>>5)&63)*255/63,(c&31)*255/31};
            fwrite(rgb,1,3,pic);
        }
        fclose(pic);
    }
    press(B_REC);
    assert(amb_valid(&amb) && ambr.preset_position==scene && amb_controls.walk[0]==WALK_BARS);
    for(unsigned k=0;k<4;k++){
        amb_layer_t *l=&amb.layer[k];
        if(index<=1)assert(amb_uta(l) && !strcmp(uta_line(k),amb_vocal_text[index][k]));
        if(((scene>=AMB_SCENE_LOGGIA && scene<=AMB_SCENE_COMPLINE) || scene==AMB_SCENE_WARM_ORBIT) && (k==0 || scene==AMB_SCENE_COMPLINE))
            assert(l->role==0 && (l->patch==AMB_ARIA_SLOT || l->patch==AMB_MEZZO_SLOT));
        if(scene==AMB_SCENE_TRABALENGUAS){
            assert(amb_uta(l));
            if(k==3)assert(l->speed==0 && amb_controls.manual_arp[k].enabled &&
                           !strcmp(uta_line(k),"tsi ki te ke chi ki tu ku"));
        }else if(scene>=AMB_SCENE_SUELA && k<2){
            assert(amb_uta(l) && l->base[P_VLANG]==(scene==AMB_SCENE_SUELA?LG_ES:LG_JA));
            assert(*uta_line(k) && amb_controls.manual_arp[k].enabled);
        }
        if(amb_melody_layer(l))assert(amb_controls.melody[k]==(AMB_MELODY_DRIFT|(2u<<2)));
        if(l->generated)for(unsigned j=0;j<16;j++)assert(!l->notes[j]);
        printf("layer %u %s, %s\n",k+1,amb_patch_name(l),l->generated?"auto":amb_controls.manual_arp[k].enabled?"manual phrase arp":"manual drift");
    }
    if(alternate)amb.policy.seed^=0x563aa751u;
    if(solo)ambr.solo=(int8_t)(solo-1);
    amb_prepare();amb_render(FS/8);
    press(B_PLAY);assert(transport_req==1);
    FILE *f=path?fopen(path,"wb"):NULL;assert(!path || f);
    int32_t out[2*CTL];
    unsigned frames=(seconds+3)*FS,end=seconds*FS,peak=0,max_layers=0,coherent=0,missing[4]={0},max_gate[4]={0};
    unsigned killed_at_start=voice_kills;
    unsigned starts[4]={0};uint32_t ages[4][NVOICE]={{0}};
    if(f)wav_hdr(f,frames);
    for(unsigned at=0;at<frames;at+=CTL){
        fm1_ms=4000+(uint64_t)at*1000/FS;
        if(at>=end && at-CTL<end)press(B_PLAY);
        mix_block(out,CTL);amb_output(out,CTL);
        assert(song.playing==(at<end));
        unsigned sounding=0;
        for(unsigned k=0;k<4;k++){
            unsigned gated=0;
            for(unsigned v=0;v<NVOICE;v++)if(trk[k].v[v].active && trk[k].v[v].gate && trk[k].v[v].stage<4)gated++;
            sounding+=!!gated;
            if(ambr.held_n[k] && !gated && !solo)missing[k]++;
            if(ambr.off[k]>max_gate[k])max_gate[k]=ambr.off[k];
        }
        if(sounding>max_layers)max_layers=sounding;
        if(sounding==4)coherent+=CTL;
        for(unsigned k=0;k<4;k++)for(unsigned v=0;v<NVOICE;v++)
            if(trk[k].v[v].age!=ages[k][v]){
                ages[k][v]=trk[k].v[v].age;
                if(ages[k][v]){
                    starts[k]++;
                    if(f)printf("note %.3f %u %u\n",at/(double)FS,k+1,trk[k].v[v].note);
                }
            }
        for(unsigned j=0;j<CTL && at+j<frames;j++){
            unsigned p=abs(out[2*j])>abs(out[2*j+1])?abs(out[2*j]):abs(out[2*j+1]);
            if(p>peak)peak=p;
            if(f)wav_put(f,out[2*j],out[2*j+1]);
        }
    }
    printf("%s: onsets %u %u %u %u; peak %u\n",amb_scene_text(scene),starts[0],starts[1],starts[2],starts[3],peak);
    printf("max simultaneous layers %u; four-gate seconds %.3f; mismatched blocks %u %u %u %u; max gate ms %u %u %u %u; voice kills %u\n",max_layers,coherent/(double)FS,missing[0],missing[1],missing[2],missing[3],(unsigned)((uint64_t)max_gate[0]*1000/FS),(unsigned)((uint64_t)max_gate[1]*1000/FS),(unsigned)((uint64_t)max_gate[2]*1000/FS),(unsigned)((uint64_t)max_gate[3]*1000/FS),voice_kills-killed_at_start);
    if(!solo && (index==0 || index==1 || index==5)){
        assert(max_layers==4 && voice_kills==killed_at_start);
        for(unsigned k=0;k<4;k++)assert(!missing[k]);
        if(index<2){
            assert(max_gate[1] <= FS*60u*2u/(4u*amb.global[G_BPM]));
            if(index==1)assert(max_gate[2] <= FS*60u/(4u*amb.global[G_BPM]));
        }
    }
    if(!solo && scene>=AMB_SCENE_TRABALENGUAS){
        assert(voice_kills==killed_at_start);
        for(unsigned k=0;k<4;k++)assert(!missing[k]);
    }
    assert(peak>32 && peak<32767);
    for(unsigned k=0;k<4;k++)if(!solo || solo==k+1)assert(starts[k]>0);
    if(f)fclose(f);
}
/* Select both additions on an arbitrary pad in a song which did not ship
 * with either voice. Look at every proposal and its cue, commit the last
 * variation, then round-trip the patch and variation in a normal USER slot. */
static void check_opera_slots(void)
{
    memset(amb_nor,255,sizeof amb_nor);ui_power_on();fm6_init();amb_init();
    amb_factory(AMB_SCENE_GARDEN);
    const unsigned k=2;
    amb_patch(k,0,0);amb_prepare();amb_render(FS/4);
    for(unsigned id=AMB_MEZZO_SLOT;id<=AMB_ARIA_SLOT;id++){
        ambr.view=1;ambr.page=1;ambr.bank=0;ambr.edit_layer=k;
        unsigned target=amb_browser_position(0,id),count=amb_sound_count(0);
        assert(target<count && amb_sound_from_browser(0,target)==id);
        for(unsigned n=0;ambr.proposal!=target;n++){assert(n<=count);turn(EN_ALGO,1);}
        assert(amb_rec_action());amb_draw();press(B_REC);amb_prepare();amb_render(FS/2);
        assert(amb.layer[k].patch==id && !strcmp(amb_current_sound(&amb.layer[k]),amb_recipe(0,id)->name));
        unsigned choices=amb_local_count();assert(choices>0);
        for(unsigned n=1;n<=choices;n++){
            turn(EN_PRESET,1);assert(ambr.local_preset==n && amb_rec_action());
            assert(amb_sound_preset_name(&amb.layer[k],n-1)[0]);
            unsigned cue=amb_sound_cue_card(0,id,n-1);
            assert(cue<HELP_COUNT);
            char line[HELP_TEXT_CAP],card[HELP_TEXT_CAP];
            amb_help_read(line,card,cue,cue);assert(line[0] && card[0]);
            ambr.dirty=1;amb_draw();
        }
        press(B_REC);assert(!ambr.local_preset && amb.layer[k].patch==id);
        amb_layer_t saved=amb.layer[k];
        ambr.slot=id-AMB_MEZZO_SLOT;ambr.view=3;amb_save();
        assert(amb_slot_state[ambr.slot]==AMB_SAVED);
        amb_factory(AMB_SCENE_GARDEN);assert(amb.layer[k].patch!=id);
        assert(amb_recall(id-AMB_MEZZO_SLOT) && amb_valid(&amb));
        assert(!memcmp(&saved,&amb.layer[k],sizeof saved));
    }
    puts("Patch chooser, all SOUND presets and cues, USER storage and recall passed for both opera voices.");
}
int main(int argc,char **argv)
{
    if(argc==2 && !strcmp(argv[1],"storage")){check_opera_slots();return 0;}
    if(argc==1){
        /* Each song should start at a fresh power-on with no shared tail
         * or UI state left by the preceding check. */
        for(unsigned i=0;i<AMB_SCENE_SOLAR_BLUE_HOUR-AMB_SCENE_TONI;i++){
            pid_t pid=fork();assert(pid>=0);
            if(!pid){render_piece(i,0,0,20,NULL);fflush(stdout);_exit(0);}
            int status=0;assert(waitpid(pid,&status,0)==pid && WIFEXITED(status) && !WEXITSTATUS(status));
        }
        return 0;
    }
    if(argc!=6 && argc!=2){fprintf(stderr,"usage: %s index [alternate solo seconds WAV]\n",argv[0]);return 2;}
    unsigned index=(unsigned)atoi(argv[1]);assert(index<AMB_SCENE_SOLAR_BLUE_HOUR-AMB_SCENE_TONI);
    render_piece(index,argc==6?atoi(argv[2]):0,argc==6?atoi(argv[3]):0,argc==6?atoi(argv[4]):20,argc==6?argv[5]:NULL);
    return 0;
}
