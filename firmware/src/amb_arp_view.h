/* SPDX-License-Identifier: GPL-3.0-only */
static void amb_draw_arp(unsigned k)
{
    const amb_arp_t *a=&amb_controls.arp[k];
    static const char *const captions[]={"SONG CHORD","HELD NOTES","LATCHED NOTES"};
    uint8_t pitches[8];unsigned n=amb_arp_pitches(k,pitches,0);
    amb_text(12,56,captions[amb_arp_source(k)],ADIM,18);
    if(!n)amb_text(12,75,"Play a chord",AINK,16);
    for(unsigned i=0;i<n;i++){
        char name[8];note_name(name,pitches[i]);
        int active=ambr.held_n[k] && ambr.held[k][0]%12==pitches[i]%12;
        amb_text(12+27*i,74,name,active?TONO_ORANGE:AINK,4);
    }
    if(ambr.bank){
        static const char *const hints[]={"Follows the current song chord.","Hold keys to play a chord.","A new chord replaces the last."};
        amb_text(12,98,hints[amb_arp_source(k)],AINK,38);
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

static void amb_draw_melody(unsigned k)
{
    const amb_layer_t *l=&amb.layer[k];
    unsigned arp=amb_manual_arp_page();
    unsigned chord=arp && amb_manual_style(k),amount=amb_manual_amount(k,chord);
    unsigned hits=chord?amount+2:1,order=amb_manual_order(k);
    unsigned speed=amb_routed(k,ROUTE_SPEED,l->speed,0,3);
    unsigned loop=((ambr.step?ambr.step-1:0)>>speed)&~15u;
    amb_phrase_pool_t pool;
    if(arp && !chord)amb_phrase_pool(k,order,amount,&pool);
    uint8_t heard[16][4];int lo=127,hi=0,changed=0;
    for(unsigned i=0;i<16;i++)if(l->notes[i]){
        int base=l->notes[i];
        if(base<lo)lo=base;
        if(base>hi)hi=base;
        for(unsigned j=0;j<hits;j++){
            int pitch=!arp?amb_melody_note(k,i):chord?amb_chord_pitch(k,amb_manual_note(k,i),j,hits,order,i):
                amb_phrase_pitch(&pool,loop+i,order,k);
            heard[i][j]=pitch;changed+=pitch!=base;
            if(pitch<lo)lo=pitch;
            if(pitch>hi)hi=pitch;
        }
    }
    amb_text(12,52,arp?(chord?"CHORD REPLIES":"PHRASE ARP"):changed?"VARIATION":"ORIGINAL PHRASE",AINK,18);
    if(arp){
        unsigned mode=amb_source_mode(k);
        amb_text(145,52,mode?melody_modes[mode]:"Fixed",mode?TONO_ORANGE:ADIM,12);
    }
    else if(changed){amb_number(145,52,changed,TONO_ORANGE);amb_text(162,52,"CHANGED",ADIM,8);}
    int range=hi-lo<8?8:hi-lo;
    uint16_t color=arp?amb_accent(k):TONO_ORANGE;
    for(unsigned i=0;i<16;i++){
        int x=12+i*13;
        if(!(i%4))cv_rect(x-2,68,1,49,ALINE);
        if(!l->notes[i]){cv_rect(x+3,115,3,1,ADIM);continue;}
        int base=110-(l->notes[i]-lo)*38/range;
        cv_rect(x,base,11,2,ADIM);
        for(unsigned j=0;j<hits;j++){
            int y=110-(heard[i][j]-lo)*38/range;
            if(!arp && y!=base)cv_line(x+5,base,x+5,y,ADIM);
            cv_rect(x+j*12/hits,y,12/hits-1,4,arp || y!=base?color:AINK);
        }
    }
    if(song.playing && ambr.playhead_valid[k])cv_rect(12+13*ambr.playhead[k],119,10,2,AQUEUE);
    amb_text(12,131,"Written",ADIM,8);amb_text(68,131,arp?"Arp":"Changed",color,8);
}
