/* SPDX-License-Identifier: GPL-3.0-only */
#define AMB_MAIN unused_tono_main
#define AMB_TEST_PRODUCTION_LIBRARY
#include "amb_native_test.c"

int main(void)
{
    memset(amb_nor,255,sizeof amb_nor);ui_power_on();amb_init();
    amb_fixture_scene(AMB_SCENE_GARDEN);ambr.view=0;
    assert(AMB_SLOTS==32 && amb_object(32)==OBJ_COUNT);
    press(B_SAVE);turn(EN_SELECT,-1);assert(ambr.slot==31);
    turn(EN_SELECT,1);assert(!ambr.slot);
    for(unsigned i=0;i<AMB_SLOTS;i++){
        uint32_t obj=amb_object(i),off=i<4?0x97000+i*8192:0xa0000+(i-4)*8192;
        assert(obj==(i<4?1+i:11+i-4));
        assert(st_sector(obj,0)==off && st_sector(obj,1)==off+4096);
        assert(ambr.slot==i && amb_slot_state[i]==AMB_EMPTY);
        amb.master=500+i;amb_controls.walk[4]=i%4;
        press(B_REC);assert(amb_slot_state[i]==AMB_SAVED);
        turn(EN_SELECT,1);
    }
    /* Rescan from flash and browse through the boundary between banks. */
    memset(amb_slot_state,0,sizeof amb_slot_state);amb_scan_slots();
    unsigned prev=AMB_SCENE_GARDEN;
    for(unsigned i=AMB_SLOTS;i-->0;){
        prev=amb_next_piece(prev,-1);assert(prev==AMB_SCENE_COUNT+i);
        assert(amb_recall(i) && amb.master==500+i && amb_journey_style()==i%4);
    }
    press(B_HOME);press(B_SAVE);turn(EN_SELECT,-1);
    unsigned before=amb_writes;
    amb.master=800;press(B_REC);assert(ambr.overwrite && amb_writes==before);
    turn(EN_SELECT,-1);assert(!ambr.overwrite);
    turn(EN_SELECT,1);press(B_REC);press(B_HOME);
    assert(amb_writes==before && amb_recall(31) && amb.master==531);
    /* Commit slot 32 only after STOP. A later interrupted write keeps it. */
    press(B_SAVE);turn(EN_SELECT,-1);song.playing=1;amb.master=805;
    press(B_REC);press(B_REC);assert(amb_save_slot==32 && amb_writes==before);
    turn(EN_SELECT,1);amb.master=901;song.playing=0;amb_input();
    assert(!amb_save_slot && amb_writes==before+1 && amb_recall(31) && amb.master==805);
    ambr.slot=31;ambr.overwrite=1;amb_flash_fail=2;amb.master=909;
    amb_save();amb_flash_fail=-1;
    assert(amb_recall(31) && amb.master==805);
    for(unsigned i=0;i<31;i++)assert(amb_recall(i) && amb.master==500+i);
    puts("32 songs: sector pairs, IDs, browse, cancel, stop-time write and recovery PASS");
    return 0;
}
