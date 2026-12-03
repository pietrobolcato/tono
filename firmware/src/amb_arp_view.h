/* SPDX-License-Identifier: GPL-3.0-only */
static void amb_draw_arp(unsigned k)
{
    const amb_arp_t *a=&amb_controls.arp[k];
    static const char *const captions[]={"SONG CHORD","HELD NOTES","LATCHED NOTES"};
    uint8_t pitches[8];unsigned n=amb_arp_pitches(k,pitches,0);
    amb_text(12,56,captions[a->source],ADIM,18);
    if(!n)amb_text(12,75,"Play a chord",AINK,16);
    for(unsigned i=0;i<n;i++){
        char name[8];note_name(name,pitches[i]);
        int active=ambr.held_n[k] && ambr.held[k][0]%12==pitches[i]%12;
        amb_text(12+27*i,74,name,active?TONO_ORANGE:AINK,4);
    }
    if(ambr.bank){
        static const char *const hints[]={"Follows the current song chord.","Hold keys to play a chord.","A new chord replaces the last."};
        amb_text(12,98,hints[a->source],AINK,38);
        amb_text(12,121,a->layer_time?"Each rhythm hit advances one note.":"Each speed interval advances one note.",ADIM,40);
    }else{
        int lo=127,hi=0;
        const uint8_t *trace=ambr.recent[k];
        for(unsigned i=0;i<16;i++)if(trace[i]){
            if(trace[i]<lo)lo=trace[i];
            if(trace[i]>hi)hi=trace[i];
        }
        int span=hi-lo;if(span<7)span=7;
        for(unsigned i=0;i<16;i++){
            int x=12+13*i,active=trace[i]!=0;
            int play=song.playing && ambr.playhead_valid[k] && ambr.playhead[k]==i;
            int y=active?118-(trace[i]-lo)*27/span:118;
            cv_rect(x,y,active?9:5,active?3:1,play?TONO_ORANGE:active?amb_accent(k):ALINE);
            if(play)cv_rect(x,124,9,2,TONO_ORANGE);
        }
        amb_text(12,134,a->layer_time?"LAYER RHYTHM":"STEADY",ADIM,16);
        amb_text(119,134,amb_current_sound(&amb.layer[k]),AINK,18);
    }
}
