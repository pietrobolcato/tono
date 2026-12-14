/* SPDX-License-Identifier: GPL-3.0-only */
#define AMB_MAIN amb_original_main
#include "amb_native_test.c"

int main(void)
{
    assert(H_role_jobs-H_generate_options==amb_style_count(0)+amb_style_count(1)+amb_style_count(2));
    memset(amb_nor, 255, sizeof amb_nor);
    ui_power_on();
    amb_init();
    amb_fixture_scene(AMB_SCENE_WINDOW_LIGHT);
    for(unsigned k=0;k<4;k++) assert(!amb_controls.reply[k]);
    press(B_SCL);
    press(B_EDIT);
    assert(amb_reply_page());
    ensemble_row=1;
    amb_knob(0,1);
    amb_knob(1,1);
    amb_knob(2,1);
    assert(amb_controls.reply[1]==(1|REPLY_ECHO|REPLY_BAR));
    press(B_EDIT);
    assert(ambr.view==4);
    amb_controls.reply[2]=2;
    amb_controls.reply[3]=3;
    amb_controls.reply[0]=4;
    for(unsigned k=0;k<4;k++){
        amb_patch(k,2,0);
        amb.layer[k].generated=1;
        amb.layer[k].base[P_MUTE]=0;
    }
    ambr.slot=0;
    amb_save();
    amb_fixture_scene(AMB_SCENE_WINDOW_LIGHT);
    assert(!amb_controls.reply[0] && amb_recall(0) && amb_controls.reply[3]==3);
    song.playing=1;
    for(unsigned t=0;t<=10;t++){
        amb_dialogue_flush(t);
        if(t<=4 && !(t&1))amb_listen(0,60+t,90);
    }
    assert(reply_due[1].cell.count==3 && reply_due[1].start==16);
    unsigned heard=0;
    for(unsigned t=11;t<100;t++){
        amb_dialogue_flush(t);
        for(unsigned k=0;k<4;k++){
            unsigned i=reply_due[k].cursor;
            int queued=reply_due[k].cell.count!=0;
            amb_reply_step(k,t);
            if(queued && reply_due[k].cursor!=i)heard|=1u<<k;
        }
    }
    assert(heard==14); /* The originating chair cannot answer the same ticket. */
    memset(amb_controls.reply,0,4);
    amb_dialogue_clear();
    amb.policy.active[2]=AMB_ORCHESTRA;
    amb_orchestra_seats(0);
    assert(orch_count==4);
    amb.layer[1].generated=0;
    amb_orchestra_seats(1);
    assert(orch_count==3 && !amb_orchestra_step(1,4));
    /* A saved link into a Manual or stopped part must leave its own note path alone. */
    amb_controls.reply[1]=1;
    assert(!amb_reply_step(1,2));
    amb.layer[1].generated=1;
    assert(amb_reply_step(1,2));
    ensemble_stop_mask=2;
    assert(!amb_reply_step(1,2));
    ensemble_stop_mask=0;
    /* Removing a route cancels a queued response. */
    amb_dialogue_flush(2);
    reply_due[1].cell.count=2;
    amb_controls.reply[1]=0;
    amb_dialogue_flush(3);
    assert(!reply_due[1].cell.count);
    /* The last controls layout shipped before Reply Links still recalls. */
    song.playing=0;
    ambr.slot=1;
    amb_controls.manual_arp[3].amount=1;
    amb_save();
    assert(st_load(amb_object(1),&amb_pending_song,sizeof amb_pending_song)==(int)(sizeof(amb_piece_t)+164));
    amb_controls.reply[0]=3;
    assert(amb_recall(1) && !amb_controls.reply[0] && amb_controls.manual_arp[3].amount==1);
    /* A closed ring has natural entrances outside its queued answers. */
    memset(ambr.handoff,0,sizeof ambr.handoff); /* Discard recall tails in this graph-only check. */
    for(unsigned k=0;k<4;k++){
        amb.layer[k].generated=1;
        amb.layer[k].mode=0;
        amb_controls.reply[k]=1+((k+3)&3);
    }
    for(unsigned k=0;k<4;k++)assert(!amb_waits_for_caller(k));
    amb_motif_t motif={.count=3,.notes={60,65,67},.offset={0,3,7},.accent={96,72,84},.visited=1};
    memset(amb_controls.reply,0,4);
    amb_controls.reply[1]=1;
    amb_dialogue_clear();
    amb_send_cell(0,&motif,64); /* busier middle */
    assert(reply_due[1].cell.count==3 && reply_due[1].cell.offset[2]<7);
    unsigned forte=reply_due[1].cell.accent[0];
    amb_dialogue_clear();
    amb_send_cell(0,&motif,96); /* released ending */
    assert(reply_due[1].cell.count==2 && reply_due[1].cell.offset[1]>7 && reply_due[1].cell.accent[0]<forte);
    amb_dialogue_clear();
    amb_controls.reply[1]|=REPLY_ECHO;
    amb_send_cell(0,&motif,96);
    assert(reply_due[1].cell.count==3 && reply_due[1].cell.offset[2]==7 && reply_due[1].cell.accent[0]==96);
    /* Echo keeps a normal-sized cell. Answer takes its middle in the
     * other direction. A held note can still elicit a two-note reply. */
    unsigned first=reply_due[1].cell.notes[0];
    assert(reply_due[1].cell.notes[1]==first+5 && reply_due[1].cell.notes[2]==first+7);
    amb_dialogue_clear();
    amb_controls.reply[1]=1;
    amb_send_cell(0,&motif,0);
    assert(reply_due[1].cell.notes[1]<first);
    amb_dialogue_clear();
    motif.count=1;
    amb_send_cell(0,&motif,0);
    assert(reply_due[1].cell.count==2 && reply_due[1].cell.offset[1]>0);
    amb_dialogue_clear();
    motif.count=3;motif.notes[1]=82;
    amb_controls.reply[1]|=REPLY_ECHO;
    amb_send_cell(0,&motif,0);
    first=reply_due[1].cell.notes[0];
    assert(reply_due[1].cell.notes[1]==first+22);
    /* Density can omit the first onset without cancelling the rest. */
    amb_controls.thinning=100;
    assert(amb_reply_step(1,4));
    assert(reply_due[1].cursor==1 && reply_due[1].cell.count==3);
    amb_controls.thinning=0;
    assert(amb_reply_step(1,7));
    assert(ambr.recent[1][7]==first+22 && reply_due[1].lit);
    /* A downstream Echo repeats the actual ending, including a new chord
     * chosen after the Answer was queued. */
    amb_dialogue_clear();
    amb_controls.reply[1]=1;
    amb_controls.reply[2]=2|REPLY_ECHO;
    motif.count=1;
    amb_send_cell(0,&motif,0);
    assert(amb_reply_step(1,4));
    amb.chord=2;
    assert(amb_reply_step(1,8));
    assert(reply_due[2].cell.count==2);
    assert(ambr.recent[1][8]%12==reply_due[2].cell.notes[1]%12);
    memset(amb_controls.reply,0,4);
    amb_dialogue_clear();
    amb.policy.active[2]=AMB_ORCHESTRA;
    song.playing=1;
    for(unsigned k=0;k<4;k++){
        amb.layer[k].generated=1;
        amb.layer[k].role=2;
        amb.layer[k].mode=0;
        amb.layer[k].level=80;
    }
    /* A queued entry may land on the second four-bar boundary.
     * Hear four distinct calls, then two shorter turns per bar and
     * a shared chord. Nothing interrupts a solo in its own bar. */
    for(unsigned bar=0;bar<8;bar++){
        unsigned hits[4]={0};
        for(unsigned t=0;t<16;t++){
            unsigned step=64+bar*16+t;
            amb_orchestra_seats(step);
            assert(orch_count==4);
            for(unsigned i=0;i<4;i++){
                ambr.recent[i][t]=0;
                assert(amb_orchestra_step(i,step));
                hits[i]+=ambr.recent[i][t]!=0;
            }
        }
        unsigned voices=0;
        for(int i=0;i<4;i++)voices+=!!hits[i];
        assert(voices==(bar<4?1:bar<7?2:4));
        if(bar<4)assert(hits[bar]>=3 && hits[bar]<=5);
    }
    for(unsigned t=0;t<16;t++){
        amb_orchestra_seats(64+128+t);
        assert(orch_seats[0]==1);
        ambr.recent[1][t]=0;
        assert(amb_orchestra_step(1,64+128+t));
        int onset=0;
        for(unsigned j=0;j<orch_line.count;j++)onset|=t==orch_line.offset[j];
        assert(!!ambr.recent[1][t]==onset);
    }
    amb.layer[2].generated=0;amb.layer[3].mode=AMB_ARP;
    amb_controls.reply[0]=2|REPLY_ECHO;
    amb_orchestra_seats(64+144);
    assert(orch_count==1 && !amb_orchestra_step(1,64+144));
    /* Rotate only occupied seats, always use the sounding chord for
     * the cadence, and vary the length of the exposition. */
    amb.layer[3].mode=0;
    trk[1].p[P_TRANS]=5;trk[3].p[P_TRANS]=-3;
    unsigned lengths=0;
    for(unsigned cycle=0;cycle<15;cycle++){
        unsigned step=64+cycle*128;
        amb_orchestra_seats(step);
        assert(orch_count==2 && orch_seats[0]==(cycle&1?3:1));
        lengths|=1u<<(orch_split/16);
        int pcs[4];amb_chord_tones(amb_pool(),amb.key,amb.chord,pcs);
        for(unsigned j=0;j<2;j++){
            unsigned k=orch_seats[j],d=((orch_shape>>4)&3)*j;
            ambr.recent[k][d]=0;
            assert(amb_orchestra_step(k,step+112+d));
            assert(ambr.recent[k][d] && (ambr.recent[k][d]+trk_trans(&trk[k]))%12==pcs[j]);
        }
    }
    assert(lengths & (lengths-1));
    /* An eight-onset melody, including uneven gaps of three and four
     * steps, still fits the second pass while the first echo is playing. */
    amb_fixture_scene(AMB_SCENE_FIRST_FERRY);
    song.playing=1;
    amb.layer[0].generated=0;amb.layer[0].speed=0;
    static const uint8_t times[]={0,1,2,6,8,11,13,15};
    static const uint8_t pitches[]={62,64,67,69,65,64,67,71};
    memset(amb.layer[0].notes,0,16);
    for(int i=0;i<8;i++)amb.layer[0].notes[times[i]]=pitches[i];
    for(unsigned on_bar=0;on_bar<2;on_bar++){
        amb_dialogue_clear();
        amb_controls.reply[1]=1|REPLY_ECHO|(on_bar?REPLY_BAR:0);
        unsigned offset=on_bar?16:20,heard=0;
        for(unsigned t=0;t<offset+16*3;t++){
            amb_dialogue_flush(t);
            unsigned n=amb.layer[0].notes[t&15];
            if(n)amb_listen(0,n,70+(t&15));
            if(t==16)assert(reply_due[1].cell.count==8 && reply_due[1].start==offset);
            ambr.recent[1][t&15]=0;
            assert(amb_reply_step(1,t));
            unsigned note=ambr.recent[1][t&15];
            if(t<offset){assert(!note);continue;}
            unsigned slot=(t-offset)&15;
            assert(!!note==!!amb.layer[0].notes[slot]);
            if(note){
                assert(note%12==amb.layer[0].notes[slot]%12);
                assert(ambr.recent_vel[1][t&15]==70+slot);
                heard++;
            }
        }
        assert(heard==24);
    }
    /* A written player can lead two free Auto players. Orchestra takes
     * its next opening from the performed contour but never rewrites it. */
    amb_dialogue_clear();amb_controls.reply[1]=0;
    amb.policy.active[2]=AMB_ORCHESTRA;
    amb_layer_t source=amb.layer[0];
    for(unsigned t=0;t<=32;t++){
        amb_dialogue_flush(t);amb_orchestra_seats(t);
        if(t<16 && source.notes[t])amb_listen(0,source.notes[t],80);
        assert(!amb_orchestra_step(0,t));
    }
    assert(orch_count>=2 && orch_line.count>=6 && orch_line.offset[3]==6);
    assert(orch_line.notes[3]-orch_line.notes[0]==7);
    assert(!memcmp(&source,&amb.layer[0],sizeof source));
    amb.policy.active[2]=0;amb_orchestra_seats(33);
    amb_controls.reply[1]=1|REPLY_ECHO;
    /* A split-register call is transposed as a whole. The two patch
     * transpositions must not detune an Echo against its caller. */
    amb_dialogue_clear();
    trk[0].p[P_TRANS]=5;trk[1].p[P_TRANS]=-3;
    motif.count=3;motif.notes[0]=50;motif.notes[1]=76;motif.notes[2]=64;
    amb_send_cell(0,&motif,3);
    for(unsigned i=0;i<3;i++){
        int a=motif.notes[i]+trk_trans(&trk[0]);
        int b=reply_due[1].cell.notes[i]+trk_trans(&trk[1]);
        assert(a%12==b%12);
        assert((int)reply_due[1].cell.notes[i]-reply_due[1].cell.notes[0]==
            (int)motif.notes[i]-motif.notes[0]);
    }
    /* A short figure leaves a real opening for an earlier Beat answer. */
    memset(amb.layer[0].notes,0,16);
    amb_dialogue_clear();amb_controls.reply[1]=1|REPLY_ECHO;
    for(unsigned t=0;t<8;t++){
        amb_dialogue_flush(t);
        if(!(t%3))amb_listen(0,62+t,80);
    }
    assert(reply_due[1].cell.count==3 && reply_due[1].start==8);
    assert(amb_reply_step(1,8));
    assert(dialogue_trim[1]>0 && !dialogue_trim[0]);
    amb_controls.reply[1]=0;
    amb_dialogue_flush(9);
    assert(!dialogue_trim[1] && !reply_next[1].cell.count);
    amb.layer[1].level=12;amb_dialogue_focus(1,92);
    assert(!dialogue_trim[1]);
    /* A silent receiver must not pull down its caller. */
    amb.layer[0].generated=1;amb.layer[1].level=0;
    amb_controls.reply[1]=1;
    amb_dialogue_clear();amb_send_cell(0,&motif,0);
    assert(amb_reply_step(1,4) && !dialogue_trim[0] && !dialogue_trim[1]);
    for(unsigned engine=0;engine<2;engine++){
        amb.layer[1].engine=engine?ENGI_SINEFM:ENGI_AMB_SAMPLE;
        int previous=0;
        for(int gain=0;gain<=127;gain++){
            amb.layer[1].level=gain;
            amb_dialogue_focus(1,88);
            int mixed=gain+dialogue_trim[1];
            assert(mixed>=previous && mixed<=127);
            if(gain<=42)assert(mixed==gain);
            previous=mixed;
        }
    }
    puts("Reply controls, ring, eight-note handoffs, rotating soloists and chord tuning passed");
    return 0;
}
