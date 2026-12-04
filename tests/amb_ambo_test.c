/* SPDX-License-Identifier: GPL-3.0-only */
#define AMB_MAIN unused_amb_main
#include "amb_native_test.c"

static void check_browser(unsigned role)
{
    unsigned first=amb_bank[role].count;
    assert(amb_sound_count(role)==first+16+(role==0));
    for(unsigned pos=0;pos<amb_sound_count(role);pos++){
        unsigned patch=amb_sound_from_browser(role,pos);
        assert(amb_playable_position(role,patch)==pos);
        assert((amb_recipe(role,patch)->engine==ENGI_AMBO)==(pos>=first && !(role==0 && pos==first+1)));
    }
    char overview[HELP_TEXT_CAP],cue[HELP_TEXT_CAP],prior[16][HELP_TEXT_CAP];
    unsigned voices=0;
    for(unsigned pos=first;pos<amb_sound_count(role);pos++){
        unsigned patch=amb_sound_from_browser(role,pos);
        if(amb_recipe(role,patch)->engine!=ENGI_AMBO)continue;
        unsigned card=amb_sound_cue_card(role,patch,0);
        amb_help_read(overview,cue,card,card);
        assert(*cue && !strstr(cue,"Hold a note"));
        for(unsigned i=0;i<voices;i++)assert(strcmp(prior[i],cue));
        strcpy(prior[voices++],cue);
        card=amb_sound_cue_card(role,patch,1);
        amb_help_read(overview,cue,card,card);
        assert(!strcmp(cue,"A brighter octave above the original"));
    }
    assert(voices==16);
    amb_patch(0,role,first-1);
    amb_target(1);
    ambr.view=1;ambr.page=1;ambr.bank=0;
    turn(EN_ALGO,1);
    assert(ambr.proposal==first);
    press(B_REC);
    assert(amb.layer[0].engine==ENGI_AMBO && amb.layer[0].patch==first+AMBO_PRIS_SLOT);
    assert(!strcmp(amb_recipe(role,amb.layer[0].patch)->name,"AMBO PRIS"));
}

static void check_old_song(unsigned role,unsigned offset)
{
    unsigned first=amb_bank[role].count;
    amb_patch(0,role,first+AMBO_PRIS_SLOT);
    amb_piece_t original=amb;
    original.layer[0].patch=first+offset;
    original.layer[0].notes[6]=65;
    original.layer[0].velocity[6]=88;
    assert(!st_save(amb_object(0),&original,sizeof original));
    int n=amb_read_slot(0);

    assert(amb_loadable(&amb_pending,n));
    amb_piece_t expected=original;
    if(offset<AMBO_OLD_SLOTS)expected.layer[0].patch=first+AMBO_PRIS_SLOT;
    assert(!memcmp(&expected,&amb_pending,sizeof expected));
    amb_piece_t stored;
    assert(st_load(amb_object(0),&stored,sizeof stored)==(int)sizeof stored);
    assert(!memcmp(&original,&stored,sizeof stored));
}

static void check_factory_songbook(void)
{
    static const uint8_t bpm[]={88,70,80,64,82,76};
    static const char *const titles[]={"The Blue Platform","Ame no Oto","Copper Dial",
                                      "Yoru ga Akeru","Last Bus East","Lamps on the Water"};
    unsigned previous=AMB_SCENE_NIGHT_BUS, writes=amb_writes;
    for(unsigned i=0;i<NELEM(bpm);i++){
        unsigned id=amb_next_piece(previous,1);
        assert(id==AMB_SCENE_BLUE_PLATFORM+i && !strcmp(amb_scene_text(id),titles[i]));
        amb_factory(id);
        assert(amb_valid(&amb) && amb.global[G_BPM]==bpm[i] && !amb_controls.walk[0]);
        if(id==AMB_SCENE_AME)assert(!strcmp(uta_line(0),"ame no oto"));
        if(id==AMB_SCENE_YORU)assert(!strcmp(uta_line(3),"yoru ga akeru"));
        for(unsigned k=0;k<4;k++){
            int manual_lead=i<4 && k==(i==3?3u:0u);
            assert(amb_melody_layer(&amb.layer[k])==manual_lead);
            assert(amb_controls.melody[k]==(manual_lead?AMB_MELODY_DRIFT:0));
            if(manual_lead){
                uint8_t original[16];memcpy(original,amb.layer[k].notes,sizeof original);
                amb_melody_advance(k);
                for(unsigned j=0;j<16;j++)assert(amb_melody_note(k,j)==original[j]);
                amb_melody_advance(k);
                unsigned changed=0;
                for(unsigned j=0;j<16;j++)changed+=amb_melody_note(k,j)!=original[j];
                assert(changed==1 && !memcmp(amb.layer[k].notes,original,sizeof original));
            }
        }
        previous=id;
    }
    assert(amb_writes==writes);
}

int main(void)
{
    memset(amb_nor,255,sizeof amb_nor);
    ui_power_on();amb_init();amb_fixture_scene(AMB_SCENE_GARDEN);
    assert(ENG_AMBO.npresets==16);
    check_factory_songbook();
    for(unsigned role=0;role<2;role++){
        check_browser(role);
        for(unsigned old=0;old<AMBO_OLD_SLOTS+15;old++)check_old_song(role,old);
    }
    static const uint8_t retired[]={0,1,13,15,17,18},replacement[]={4,19,14,14,7,14};
    for(unsigned i=0;i<NELEM(retired);i++){
        assert(amb_sample_source(retired[i])==replacement[i]);
        assert(amb_sample_choices[amb_sample_position(retired[i])]==replacement[i]);
    }
    for(unsigned i=0;i<NELEM(amb_sample_choices);i++)
        assert(amb_sample_source(amb_sample_choices[i])==amb_sample_choices[i]);
    puts("Sixteen named AMBO choices per role. Old trial songs migrate in RAM and their stored data stays intact.");
    return 0;
}
