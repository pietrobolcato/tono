/* SPDX-License-Identifier: GPL-3.0-only */
/* One player listens to at most one caller. Fan-out is allowed. The visited
 * mask travels with a phrase, so a four-player ring has a definite ending. */
enum { REPLY_ECHO=8, REPLY_BAR=16 };
typedef struct {
    amb_cell_t cell;
    uint32_t start;
    uint8_t cursor,route;
} amb_reply_t;
static amb_reply_t reply_due[4],reply_capture[4];
static uint32_t dialogue_tick;
static uint8_t dialogue_sources,inside_reply,route_snapshot[4];
static uint8_t orch_seats[4],orch_count,orch_root;
static void amb_dialogue_clear(void)
{
    memset(reply_due,0,sizeof reply_due);
    memset(reply_capture,0,sizeof reply_capture);
    dialogue_sources=orch_count=orch_root=0;
}
static int amb_chair_on(unsigned k)
{
    return !(ensemble_stop_mask & (1u<<k)) && !ambr.handoff[k] &&
        !amb.layer[k].base[P_MUTE] && (ambr.solo<0 || ambr.solo==(int)k);
}
static int amb_reply_auto(unsigned k)
{
    return amb_chair_on(k) && amb.layer[k].generated && amb.layer[k].role!=5 &&
        amb.layer[k].role!=AMB_SAMPLE_ROLE && amb_play_mode(k)!=AMB_ARP;
}
static unsigned amb_chair_register(unsigned k)
{
    static const uint8_t centre[]={60,52,73,43,60,60,60,68};
    return centre[amb.layer[k].role];
}
static unsigned amb_chord_landing(int target)
{
    int pcs[4],n=amb_chord_tones(amb_pool(),amb.key,amb.chord,pcs);
    for(unsigned d=0;d<=6;d++) for(int i=0;i<n;i++){
        if((target+d)%12u==(unsigned)pcs[i])return target+d;
        if((target-d)%12u==(unsigned)pcs[i])return target-d;
    }
    return target;
}
static void amb_send_cell(unsigned src,const amb_cell_t *cell,unsigned now)
{
    for(unsigned k=0;k<4;k++){
        unsigned r=amb_controls.reply[k];
        if((r&7)!=src+1 || (cell->visited&(1u<<k)) || !amb_reply_auto(k))continue;
        amb_reply_t *to=&reply_due[k];
        if(to->cell.count){
            /* A reply already travelling through the ensemble gets first
             * choice of the next free entrance over an unplayed local cue. */
            if(to->cursor || cell->visited==(1u<<src))continue;
        }else if(to->route && (int32_t)(now-to->start)<0)continue;
        unsigned grid=(r&REPLY_BAR)?16:4;
        to->cell=*cell;to->cell.visited|=1u<<k;
        to->start=(now+grid)&~(grid-1u);to->cursor=0;to->route=r;
        unsigned centre=amb_chair_register(k);
        int shift=nearest(centre,cell->notes[0]%12,27,101)-(int)cell->notes[0];
        /* Echo carries the written cell. Answer turns it over across eight
         * bars, with a rising reply, a busier middle and a softer cadence. */
        unsigned phrase=(now>>5)&3;
        int echo=r&REPLY_ECHO;
        if(!echo && phrase==3 && cell->count==3)to->cell.count=2;
        for(unsigned i=0;i<to->cell.count;i++){
            unsigned j=(i+1==to->cell.count)?cell->count-1:i;
            int note=cell->notes[j]+shift;
            if(amb.layer[src].role==4){
                /* Give each drum lane a place in the current harmony. */
                unsigned drum=cell->notes[j];
                note=amb_chord_landing(centre+(drum==36?-4:drum==38?2:7));
            }
            if(!echo && i+1==to->cell.count)
                note=amb_chord_landing(clamp(note+(phrase==1?4:phrase==2?7:-3),24,103));
            if(amb.layer[k].role==4)note=((const uint8_t[]){36,42,38})[i];
            to->cell.notes[i]=clamp(note,24,108);
            unsigned timing=cell->offset[j];
            if(!echo){
                if(phrase==2)timing-=timing/3;
                if(phrase==3)timing+=timing/2;
                to->cell.accent[i]=clamp(cell->accent[j]+(int[]){-8,0,13,-18}[phrase],32,123);
            }
            to->cell.offset[i]=i?clamp(timing,to->cell.offset[i-1]+1,24):0;
        }
    }
}
/* Observe real note-ons separately from the Reply Links queue. A slow
 * caller can take up to four bars. Preserve the ratios of its rests when
 * fitting a longer opening into the guest’s one-bar reply. */
static void reprise_listen(unsigned k,unsigned note,unsigned velocity)
{
    unsigned role=amb.layer[k].role;
    if((role!=0 && role!=2 && role!=3 && role!=7) || !amb.layer[k].level ||
        !amb_chair_on(k) || recall_bar || inside_reply || !song.playing)return;
    amb_cell_t *c=&reprise.opening[k];
    unsigned n=c->count,t=dialogue_tick-reprise.first[k];
    if(n && t==c->offset[n-1])return;
    if(!n || t>60){n=t=0;reprise.first[k]=dialogue_tick;}
    c->notes[n]=note;c->accent[n]=velocity;c->offset[n]=t;c->count=n+1;
    if(n<2)return;
    c->count=0;
    if(c->notes[0]==c->notes[1] && c->notes[1]==note)return;
    if(t>=16){
        c->offset[1]=clamp(14*c->offset[1]/t,1,13);
        c->offset[2]=14;
    }
    reprise.cell=*c;reprise.cell.count=3;reprise.cell.visited=1u<<k;
}
static void amb_listen(unsigned k,unsigned note,unsigned velocity)
{
    if(travel.ready && !reprise.cell.count && !travel.paused && amb_journey_style()==WALK_REPRISE)
        reprise_listen(k,note,velocity);
    if(!(dialogue_sources&(1u<<k)) || inside_reply || !song.playing || !amb_chair_on(k))return;
    amb_reply_t *c=&reply_capture[k];unsigned count=c->cell.count;
    if(count>=3 || (count && c->start+c->cell.offset[count-1]==dialogue_tick))return;
    if(!count){c->start=dialogue_tick;c->cell.visited=1u<<k;}
    c->cell.notes[count]=(uint8_t)note;c->cell.accent[count]=(uint8_t)velocity;
    c->cell.offset[count]=(uint8_t)(dialogue_tick-c->start);c->cell.count++;
}
static void amb_dialogue_flush(unsigned step)
{
    dialogue_tick=step;
    if(!(step&15))reprise.player=0;
    unsigned age=step/16-reprise.bar;
    if(!(step&15) && reprise.cell.count && travel.ready && !travel.paused &&
       !recall_bar && amb.policy.active[2]!=AMB_ORCHESTRA &&
       amb_journey_style()==WALK_REPRISE && (reprise.stage==RP_ANSWER || reprise.stage==RP_SPACE)){
        /* Give a whole movement one phrasing. A pair, a regular echo,
         * or one statement with room for the ensemble between answers. */
        unsigned shape=amb_hash(amb.policy.seed+travel.chapter*43u)&3;
        unsigned repeat=shape==0?3:shape==1?4:shape==2?6:8;
        if(!(age&7) || (age&7)==repeat || (age==1 && !reprise.answered)){
            for(unsigned j=0;j<4;j++){
                unsigned i=(j+travel.chapter+(step>>5))&3;
                unsigned role=amb.layer[i].role;
                if(!(reprise.cell.visited&(1u<<i)) && !amb_controls.reply[i] && !amb_uta(&amb.layer[i]) && !amb_opera(&amb.layer[i]) && amb_reply_auto(i) &&
                    reprise_available(i) && (role==2 || role==7 || !role)){
                    reprise.player=i+1;reprise.answered=1;break;
                }
            }
        }
    }

    if(memcmp(route_snapshot,amb_controls.reply,4)){
        amb_dialogue_clear();memcpy(route_snapshot,amb_controls.reply,4);
    }
    dialogue_sources=0;
    if(!(route_snapshot[0]|route_snapshot[1]|route_snapshot[2]|route_snapshot[3]))return;
    for(unsigned k=0;k<4;k++){
        unsigned caller=amb_controls.reply[k]&7;
        if(caller && amb_reply_auto(k))dialogue_sources|=1u<<(caller-1);
        if(!amb_reply_auto(k) || (caller && !amb_chair_on(caller-1)))reply_due[k].cell.count=0;
    }
    for(unsigned k=0;k<4;k++){
        amb_reply_t *c=&reply_capture[k];unsigned n=c->cell.count;
        if(!n)continue;
        if(!(dialogue_sources&(1u<<k)) || !amb_chair_on(k)){c->cell.count=0;continue;}
        unsigned last=c->start+c->cell.offset[n-1];
        if(n==3 || step-last>=(amb.layer[k].role==4?3u:7u)){
            amb_send_cell(k,&c->cell,step);c->cell.count=0;
        }
    }
}
static int amb_dialogue_hit(unsigned k,unsigned step,unsigned note,unsigned velocity,unsigned gate)
{
    if(!amb_keep_onset(k,step))return 0;
    if(amb.layer[k].role==4)trk_note_on(&trk[k],note,velocity);
    else{
        amb_release(k);
        amb_note(k,note,velocity,FS*60u/(4u*amb.global[G_BPM])*gate);
    }
    ambr.recent[k][step&15]=note;ambr.recent_vel[k][step&15]=velocity;
    ambr.playhead[k]=step&15;ambr.recent_valid[k]=ambr.playhead_valid[k]=1;
    return 1;
}
/* A guest borrows the contour and the gaps of three played notes. Give
 * explicit routes, written patterns and Orchestra first refusal. */
static int reprise_answer(unsigned k,unsigned step)
{
    if(reprise.player!=k+1 || !travel.ready || travel.paused || amb_journey_style()!=WALK_REPRISE ||
       recall_bar || !reprise.cell.count)return 0;
    unsigned tick=step&15;
    if(!amb_reply_auto(k) ||
       amb_controls.reply[k] || !reprise_available(k))return 0;
    for(unsigned i=0;i<3;i++)if(tick==reprise.cell.offset[i]){
        int centre=amb_chair_register(k);
        int note=nearest(centre,reprise.cell.notes[0]%12,centre-8,centre+8)
            +reprise.cell.notes[i]-reprise.cell.notes[0];
        if(through_abs(note-centre)>10)note=nearest(centre,reprise.cell.notes[i]%12,centre-8,centre+8);
        /* Keep the first statement intact. On a later echo occasionally
         * let the middle note follow the harmony or answer a third away. */
        unsigned age=(step>>4)-reprise.bar;
        unsigned turn=age<2?0:(amb_hash(amb.policy.seed+travel.chapter*43u+age)&3);
        if(i==1 && turn==3)return 1; /* Let the opening note ring. */
        if(i==2 && turn==1)note+=travel.direction*3;
        if((i==2 && (reprise.stage==RP_SPACE || turn==1)) || (i==1 && turn==2))
            note=amb_chord_landing(note);
        int velocity=amb.layer[k].engine==ENGI_AMB_SAMPLE?94:clamp(reprise.cell.accent[i],42,72);
        if(turn==3 && i)velocity=velocity*3/4;
        int played=amb_dialogue_hit(k,step,clamp(note,32,94),velocity,i==2?6:4);
#ifdef REPRISE_PREVIEW
        reprise.answers+=played;
#else
        (void)played;
#endif
    }
    return 1;
}
/* A chain leaves room for its caller. In a closed ring anyone may ask a
 * new question during a gap. The visited mask still ends each exchange. */
static int amb_waits_for_caller(unsigned k)
{
    unsigned player=k,seen=0;
    while(!(seen&(1u<<player))){
        seen|=1u<<player;
        unsigned caller=amb_controls.reply[player]&7;
        if(!caller || !amb_reply_auto(player) || !amb_chair_on(caller-1))return player!=k;
        player=caller-1;
    }
    return player!=k;
}
static int amb_reply_step(unsigned k,unsigned step)
{
    amb_reply_t *r=&reply_due[k];
    unsigned i=r->cursor;
    if(!(amb_controls.reply[k]&7))return 0;
    if(!r->cell.count)return amb_waits_for_caller(k);
    if(!amb_reply_auto(k) || r->route!=amb_controls.reply[k])return 0;
    if((int32_t)(step-r->start)<0)return amb_waits_for_caller(k);
    if(step-r->start>=r->cell.offset[i]){
        inside_reply=1;
        int played=amb_dialogue_hit(k,step,r->cell.notes[i],
            clamp(r->cell.accent[i]+(i==1?-10:12),32,122),i+1==r->cell.count?5:2);
        inside_reply=0;
        if(!played){r->cell.count=0;return 1;}
        if(++r->cursor==r->cell.count){
            amb_send_cell(k,&r->cell,step+2);r->cell.count=0;
            /* Leave the kit audible between complete sung or played answers. */
            r->start=step+(amb.layer[(r->route&7)-1].role==4?12:0);
        }
    }
    return 1;
}
/* Eight bars: two pairs of soloists, shorter overlapping answers, a common
 * arrival. Chair order rotates with the phrase; harmony remains the song's. */
static void amb_orchestra_seats(unsigned step)
{
    orch_count=0;
    if(amb.policy.active[2]!=AMB_ORCHESTRA){orch_root=0;return;}
    for(unsigned i=0;i<4;i++){
        unsigned k=(i+step/128)&3;
        if(amb_reply_auto(k) && amb.layer[k].role!=4 && !(amb_controls.reply[k]&7))
            orch_seats[orch_count++]=k;
    }
    if(!(step&127) || !orch_root)orch_root=(uint8_t)(ambr.voicing[0]%12+48);
}
static int amb_orchestra_step(unsigned k,unsigned step)
{
    if(orch_count<2)return 0;
    unsigned chair=0;
    while(chair<orch_count && orch_seats[chair]!=k)chair++;
    if(chair==orch_count)return 0;
    unsigned t=step&127;
    int centre=amb_chair_register(k);
    if(amb.layer[k].role!=3)centre+=((int)chair-1)*5;
    int root=nearest(centre,orch_root%12,30,95);
    unsigned seed=amb_hash(amb.policy.seed+step/128);
    int note=0,v=0,gate=1;
    if(t>=112){
        if(t==112+chair || t==118){
            int pcs[4],n=amb_chord_tones(amb_pool(),amb.key,amb.chord,pcs);
            note=nearest(centre,pcs[((const uint8_t[]){0,2,1,0})[chair]%n],26,98);
            if(t!=118)note=amb_pool_nearest(note+(chair%2?2:-2));
            v=t==118?99:82;gate=t==118?9:2;
        }
    }else{
        /* Entries in the first four bars each keep their own space. In the
         * next three bars the previous instrument can still be answering. */
        static const uint8_t starts[]={0,15,32,49,64,71,80,89,96,102,108};
        static const uint8_t seats[]={0,1,2,3,0,2,1,3,0,1,2};
        for(unsigned p=0;p<NELEM(starts);p++){
            if(seats[p]%orch_count!=chair || t<starts[p])continue;
            unsigned d=t-starts[p],answer=p&1,shorter=p>=4 && p!=8;
            unsigned ix=d==0?0:d==(answer?3u:2u)?1:d==(answer?6u:7u)?2:d==10?3:4;
            if(ix>=4 || (shorter && ix>1))continue;
            static const int8_t contour[2][4]={{0,5,2,7},{0,2,7,5}};
            int rise=contour[seed&1][ix];
            if(p==2 || p==3)rise=ix<2?rise:-rise;
            note=amb_pool_nearest(root+rise);
            if(answer && ix==(shorter?1u:3u))note=amb_chord_landing(root+(p==3?-2:0));
            v=72+(int)p*2+(answer?10:0)+((const int8_t[]){3,-16,6,-4})[ix];
            gate=ix==(shorter?1u:3u)?(answer?5:3):ix==1?3:2;
            break;
        }
        if(!note && chair==0 && t>=66 && t<110 && (t%8==3 || (t>90 && t%4==3))){
            note=amb_chord_landing(centre-5);v=46+(t-66);gate=1;
        }
        if(!note && chair==(t/16+2)%orch_count && t%16==1 && t<93){
            note=amb_chord_landing(centre-4);v=47;gate=10;
        }
    }
    if(note)amb_dialogue_hit(k,step,note,v,gate);
    return 1;
}
