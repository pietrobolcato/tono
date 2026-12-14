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
    for(unsigned t=0;t<=5;t++){
        amb_dialogue_flush(t);
        if(!(t&1))amb_listen(0,60+t,90);
    }
    assert(reply_due[1].cell.count==3 && reply_due[1].start==16);
    unsigned heard=0;
    for(unsigned t=6;t<100;t++){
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
    amb_cell_t motif={.count=3,.notes={60,65,67},.offset={0,3,7},.accent={96,72,84},.visited=1};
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
    assert(reply_due[1].cell.notes[1]==first+10);
    /* Density can omit the first onset without cancelling the rest. */
    amb_controls.thinning=100;
    assert(amb_reply_step(1,4));
    assert(reply_due[1].cursor==1 && reply_due[1].cell.count==3);
    amb_controls.thinning=0;
    assert(amb_reply_step(1,7));
    assert(ambr.recent[1][7]==first+10 && reply_due[1].lit);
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
        if(bar<4)assert(hits[bar]==3);
    }
    for(unsigned t=0;t<16;t++){
        amb_orchestra_seats(64+128+t);
        assert(orch_seats[0]==1);
        ambr.recent[1][t]=0;
        assert(amb_orchestra_step(1,64+128+t));
        assert(!!ambr.recent[1][t]==(t==0 || t==6 || t==10));
    }
    amb.layer[2].generated=0;amb.layer[3].mode=AMB_ARP;
    amb_controls.reply[0]=2|REPLY_ECHO;
    amb_orchestra_seats(64+144);
    assert(orch_count==1 && !amb_orchestra_step(1,64+144));
    puts("Reply controls, slot round trip, four-chair ring and manual eligibility passed");
    return 0;
}
