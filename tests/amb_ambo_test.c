/* SPDX-License-Identifier: GPL-3.0-only */
#define AMB_MAIN unused_amb_main
#include "amb_native_test.c"

static void check_browser(unsigned role)
{
    unsigned first=amb_bank[role].count;
    assert(amb_sound_count(role)==first+1+(role==0));
    for(unsigned pos=0;pos<amb_sound_count(role);pos++){
        unsigned patch=amb_sound_from_browser(role,pos);
        assert(amb_playable_position(role,patch)==pos);
        assert((amb_recipe(role,patch)->engine==ENGI_AMBO)==(pos==first));
    }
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
    if(offset>=AMBO_OLD_SLOTS){assert(!amb_loadable(&amb_pending,n));return;}
    assert(amb_loadable(&amb_pending,n));
    amb_piece_t expected=original;
    expected.layer[0].patch=first+AMBO_PRIS_SLOT;
    assert(!memcmp(&expected,&amb_pending,sizeof expected));
    amb_piece_t stored;
    assert(st_load(amb_object(0),&stored,sizeof stored)==(int)sizeof stored);
    assert(!memcmp(&original,&stored,sizeof stored));
}

int main(void)
{
    memset(amb_nor,255,sizeof amb_nor);
    ui_power_on();amb_init();amb_fixture_scene(AMB_SCENE_GARDEN);
    assert(ENG_AMBO.npresets==1);
    for(unsigned role=0;role<2;role++){
        check_browser(role);
        for(unsigned old=0;old<=AMBO_OLD_SLOTS;old++)check_old_song(role,old);
    }
    puts("One AMBO browser choice per role. Old trial songs migrate in RAM and their stored data stays intact.");
    return 0;
}
