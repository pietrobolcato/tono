/* SPDX-License-Identifier: GPL-3.0-only
 * Record staged factory data before any session-specific seed is applied. */
#define AMB_MAIN unused_amb_main
#define AMB_TEST_PRODUCTION_LIBRARY 1
#include "amb_native_test.c"
int main(void){
    memset(amb_nor,255,sizeof amb_nor);
    ui_power_on();fm6_init();amb_init();
    for(unsigned i=0;i<AMB_PICKER_SONGS;i++){
        unsigned scene=i<2?AMB_SCENE_GARDEN+i:i-2+AMB_SCENE_LAST_TRAM;
        amb_stage_factory(scene);
        assert(amb_valid(&amb_pending));
        assert(!amb_load_take && amb_load_controls);
        assert(fwrite(&amb_pending_song,1,sizeof amb_pending+sizeof amb_pending_song.compact,stdout)==sizeof amb_pending+sizeof amb_pending_song.compact);
        assert(fwrite(uta_pending,1,sizeof uta_pending,stdout)==sizeof uta_pending);
    }
    fprintf(stderr,"%d songs %zu + %zu bytes\n",AMB_PICKER_SONGS,sizeof amb_pending+sizeof amb_pending_song.compact,sizeof uta_pending);
}
