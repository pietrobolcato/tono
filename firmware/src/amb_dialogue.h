/* SPDX-License-Identifier: GPL-3.0-only */
/* One player listens to at most one caller. Fan-out is allowed. The visited
 * mask travels with a phrase, so a four-player ring has a definite ending. */
enum { REPLY_ECHO=8, REPLY_BAR=16 };
enum { AMB_REPLY_NOTES=8 };
typedef struct {
    uint8_t count,notes[AMB_REPLY_NOTES],offset[AMB_REPLY_NOTES],accent[AMB_REPLY_NOTES],visited;
} amb_motif_t;
typedef struct {
    amb_motif_t cell;
    uint32_t start;
    uint8_t cursor,route,lit;
} amb_reply_t;
static amb_reply_t reply_due[4] __attribute__((section(".pool")));
static amb_reply_t reply_next[4] __attribute__((section(".pool")));
static amb_reply_t reply_capture[4] __attribute__((section(".pool")));
static amb_motif_t orch_quote __attribute__((section(".pool")));
static uint32_t orch_start;
static uint8_t dialogue_sources,inside_reply,route_snapshot[4];
static uint8_t orch_seats[4],orch_count,orch_root,orch_split,orch_shape;
static amb_motif_t orch_line __attribute__((section(".pool")));
static struct {
    amb_motif_t heard[4],theme;
    uint8_t age[4],offset,joined;
    uint8_t lead,partner,play,from,rest,left,emitting,guest;
} coh;

static void amb_routes_clear(void)
{
    memset(reply_due,0,sizeof reply_due);
    memset(reply_next,0,sizeof reply_next);
    memset(reply_capture,0,sizeof reply_capture);
    dialogue_sources=0;
    memset(dialogue_trim,0,sizeof dialogue_trim);
}
static void amb_dialogue_clear(void)
{
    memset(&coh,0,sizeof coh);
    amb_routes_clear();orch_count=orch_root=orch_quote.count=0;
}
/* Keep intentional low fader positions quiet. One unit is half a dB.
 * This trim acts only on a played line, upstream of travel and LFOs. */
static void amb_dialogue_focus(unsigned k,int target)
{
    const amb_layer_t *l=&amb.layer[k];
    int level=l->level;
    /* High FM bells need less help than a tine pitched an octave down.
     * The correction is partial so turning a fader always has a say. */
    if(l->role==2 && l->engine==ENGI_SINEFM)
        target=74-clamp(l->base[P_TRANS],-12,0);
    int limit=clamp((level-42)*3/2,0,l->engine==ENGI_AMB_SAMPLE?21:16);
    dialogue_trim[k]=clamp((target-level)*7/8,-17,limit);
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
static void amb_send_cell(unsigned src,const amb_motif_t *cell,unsigned now)
{
    for(unsigned k=0;k<4;k++){
        unsigned r=amb_controls.reply[k];
        if((r&7)!=src+1 || (cell->visited&(1u<<k)) || !amb_reply_auto(k))continue;
        amb_reply_t *to=&reply_due[k];
        if(to->cell.count){
            /* A full-bar answer often overlaps the end of the next call.
             * Keep the next entrance and let an arriving chain take
             * priority over a local phrase that has yet to start. */
            if(to->cursor || cell->visited==(1u<<src))to=&reply_next[k];
            if(to->cell.count && cell->visited==(1u<<src))continue;
        }else if(to->route && (int32_t)(now-to->start)<0)continue;
        unsigned grid=(r&REPLY_BAR)?16:4;
        to->cell=*cell;to->cell.visited|=1u<<k;
        to->start=(now+grid)&~(grid-1u);to->cursor=0;to->route=r;
        /* Beat replies leave the downbeat for a repeating written line.
         * Bar entrances remain on the requested downbeat. */
        if(grid==4 && !amb.layer[src].generated &&
           !((to->start-reply_capture[src].start)&15))to->start+=4;
        int centre=amb_chair_register(k);
        /* A low-transposed answering bell can otherwise play in exact
         * unison with a still-ringing caller. Separate their registers. */
        int shift=trk_trans(&trk[k])%12;
        int caller=cell->notes[0]+trk_trans(&trk[src]);
        int root=nearest(centre+shift,(caller+120)%12,27,101);
        int sounding=root+trk_trans(&trk[k])-shift-caller;
        if(amb.layer[k].role==2 && !sounding && root<=78)root+=12;
        /* Echo quotes the caller. Answer mirrors its motion, resolves
         * against the chord, and gives even a lone note a two-note turn. */
        unsigned phrase=(now>>5)&3;
        int echo=r&REPLY_ECHO;
        if(echo){
            /* Fit a wide tune as a whole, keeping interval direction and
             * size. Only fold individual outliers beyond the usable keys. */
            int lo=0,hi=0;
            for(unsigned i=1;i<cell->count;i++){
                int d=(int)cell->notes[i]-cell->notes[0];
                if(d<lo)lo=d;
                if(d>hi)hi=d;
            }
            if(hi-lo>12)root=nearest((int)centre+shift-(lo+hi)/2,(caller+120)%12,
                24+shift-lo,96+shift-hi);
        }
        if(!echo && cell->count==1)to->cell.count=2;
        if(!echo && phrase==3 && cell->count>2)to->cell.count=(cell->count+1)/2;
        for(unsigned i=0;i<to->cell.count;i++){
            int last=i+1==to->cell.count;
            unsigned j=last?cell->count-1:i;
            int rise=(int)cell->notes[j]-cell->notes[0];
            if(!echo && (rise>12 || rise< -12))rise%=12;
            int note=root+rise;
            if(amb.layer[src].role==4){
                unsigned drum=cell->notes[j];
                note=amb_chord_landing(centre+(drum==36?-4:drum==38?2:7));
            }else if(!echo && i){
                /* Invert the question, keep its opening, or answer higher.
                 * Make the departure unmistakable on a repeated pitch. */
                int delta=phrase==1 && i<3?rise:phrase==2?rise+3:-rise;
                if(delta>7)delta-=12;
                if(delta< -7)delta+=12;
                note=amb_pool_nearest(root+(delta?delta:i&1?3:-2));
            }
            if(!echo && last)note=root+((const int8_t[]){-5,4,7,-3})[phrase];
            if(amb.layer[k].role==4)note=echo && amb.layer[src].role==4?
                cell->notes[j]:((const uint8_t[]){36,42,38,42})[i&3];
            note-=shift;
            if(note<24 || note>96)note=nearest(centre,(note+360)%12,24,96);
            to->cell.notes[i]=note;
            unsigned timing=i && !j?4:cell->offset[j];
            if(!echo){
                if(phrase==2)timing-=timing/3;
                if(phrase==3)timing+=timing/2;
                to->cell.accent[i]=clamp(cell->accent[j]+(int8_t[]){-8,0,13,-18}[phrase],32,123);
            }
            to->cell.offset[i]=i?clamp(timing,to->cell.offset[i-1]+1,96):0;
        }
    }
}
#include "amb_coherence.h"
/* Observe real note-ons separately from the Reply Links queue. A slow
 * caller can take up to four bars. Preserve the ratios of its rests when
 * fitting a longer opening into the guest’s one-bar reply. */
static void reprise_capture(unsigned k,unsigned note,unsigned velocity,unsigned tick)
{
    amb_cell_t *c=&reprise.opening[k];
    unsigned n=c->count,t=tick-reprise.first[k];
    if(n && t==c->offset[n-1])return;
    if(!n || t>60){n=t=0;reprise.first[k]=tick;}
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
static void reprise_listen(unsigned k,unsigned note,unsigned velocity)
{
    unsigned role=amb.layer[k].role;
    if((role!=0 && role!=2 && role!=3 && role!=7) || !amb.layer[k].level ||
        !amb_chair_on(k) || recall_bar || inside_reply || !song.playing)return;
    reprise_capture(k,note,velocity,dialogue_tick);
}
/* One writer (note-ons), one reader (panel). A single aligned halfword
 * publishes one complete hit. Keep chords, flams and off-grid notes.
 * Bits 0..6 sounding pitch, 7..8 lane, 9..10 phrase role, 12..15 phase. */
static volatile uint16_t movement_hits[32][12] __attribute__((section(".pool")));
static uint8_t movement_memory;
static void amb_listen(unsigned k,unsigned note,unsigned velocity)
{
    if(k<4 && song.playing){
        volatile uint16_t *p=movement_hits[dialogue_tick&31];
        unsigned tag=movement_memory?3:coh.emitting;
        for(unsigned i=0;i<NELEM(movement_hits[0]);i++)if(!p[i]){
            p[i]=clamp((int)note+trk_trans(trk+k),1,127)|(k<<7)|(tag<<9)|(ambr.phase*16/amb_unit()<<12);
            break;
        }
    }
    coh_hear(k,note,velocity);
    if(travel.ready && !reprise.cell.count && !travel.paused && !coh.emitting)
        reprise_listen(k,note,velocity);
    if(!(dialogue_sources&(1u<<k)) || inside_reply || !song.playing || !amb_chair_on(k))return;
    amb_reply_t *c=&reply_capture[k];unsigned count=c->cell.count;
    if(count>=AMB_REPLY_NOTES || (count && c->start+c->cell.offset[count-1]==dialogue_tick))return;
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
       journey.recall && (amb_memory_amount() || reprise.back)){
        /* Give a whole movement one phrasing. A pair, a regular echo,
         * or one statement with room for the ensemble between answers. */
        unsigned shape=amb_hash(amb.policy.seed+travel.chapter*43u)&3;
        unsigned repeat=shape==0?3:shape==1?4:shape==2?6:8;
        if(age==0 || (age==repeat && repeat<8) || (age==1 && !reprise.answered)){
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
        amb_routes_clear();memcpy(route_snapshot,amb_controls.reply,4);
    }
    dialogue_sources=0;
    for(unsigned k=0;k<4;k++){
        if(!ambr.off[k] || orch_count<2){
            if(dialogue_trim[k]>0)dialogue_trim[k]--;
            if(dialogue_trim[k]<0)dialogue_trim[k]++;
        }
        if(reply_due[k].lit)reply_due[k].lit--;
        unsigned caller=amb_controls.reply[k]&7;
        unsigned role=amb.layer[k].role;
        if(amb.policy.active[2]==AMB_ORCHESTRA && !amb.layer[k].generated && (role<4 || role==7))
            dialogue_sources|=1u<<k;
        int ready=amb_reply_auto(k);
        if(caller && ready)dialogue_sources|=1u<<(caller-1);
        if(!ready || (caller && !amb_chair_on(caller-1))){
            reply_due[k].cell.count=reply_next[k].cell.count=reply_due[k].lit=0;
            dialogue_trim[k]=0;
        }
    }
    for(unsigned k=0;k<4;k++){
        amb_reply_t *c=&reply_capture[k];unsigned n=c->cell.count;
        if(!n)continue;
        if(!(dialogue_sources&(1u<<k)) || !amb_chair_on(k)){c->cell.count=0;continue;}
        unsigned last=c->start+c->cell.offset[n-1];
        /* Close a phrase on a rest, on eight attacks or at its natural
         * pattern bound. Keep every played gap inside it. */
        const amb_layer_t *l=&amb.layer[k];
        unsigned slow=!l->generated && l->speed;
        int space=n>=3 && !l->generated && !slow && l->role!=4 && !amb_melody_mode(k);
        for(unsigned d=0;space && d<5;d++)if(l->notes[(step+d)&15])space=0;
        if(n==AMB_REPLY_NOTES || space || step-c->start>=(16u<<slow) ||
           step-last>=((l->role==4 || n>=3?6u:7u)<<slow)){
            if(n>=3 && !amb.layer[k].generated && amb.policy.active[2]==AMB_ORCHESTRA &&
               amb.layer[k].role!=4){
                orch_quote=c->cell;
                for(unsigned j=0;j<n;j++)
                    orch_quote.notes[j]=clamp(c->cell.notes[j]+trk_trans(&trk[k]),1,127);
            }
            amb_send_cell(k,&c->cell,step-1);c->cell.count=0;
        }
    }
}
static int amb_dialogue_hit(unsigned k,unsigned step,unsigned note,unsigned velocity,unsigned gate)
{
    if(!amb_keep_onset(k,step))return 0;
    if(amb.layer[k].role==4)trk_note_on(&trk[k],note,velocity);
    else{
        amb_release(k);
        amb_note(k,note,velocity,amb_unit()*gate);
    }
    ambr.recent[k][step&15]=note;ambr.recent_vel[k][step&15]=velocity;
    ambr.playhead[k]=step&15;ambr.recent_valid[k]=ambr.playhead_valid[k]=1;
    return 1;
}
/* A guest borrows the contour and the gaps of three played notes. Give
 * explicit routes, written patterns and Orchestra first refusal. */
static int reprise_answer(unsigned k,unsigned step)
{
    if(reprise.player!=k+1 || !travel.ready || travel.paused ||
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
        movement_memory=1;
        int played=amb_dialogue_hit(k,step,clamp(note,32,94),velocity,i==2?6:4);
        movement_memory=0;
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
        int last=i+1==r->cell.count;
        int note=r->cell.notes[i],accent=r->cell.accent[i];
        if(!(r->route&REPLY_ECHO)){
            if(last && amb.layer[k].role!=4){
                int shift=trk_trans(&trk[k])%12;
                note=r->cell.notes[i]=amb_chord_landing(note+shift)-shift;
            }
            accent=r->cell.accent[i]=clamp(accent+(i==1?-6:10),32,122);
        }
        int played=amb_dialogue_hit(k,step,note,accent,last?7:4);
        inside_reply=0;
        if(played){
            r->lit=4;
            unsigned src=(r->route&7)-1;
            if(amb.layer[k].role!=4){
                int diff=(int)amb.layer[src].level-amb.layer[k].level;
                amb_dialogue_focus(k,clamp(amb.layer[src].level,72,86));
                if(diff>8 && amb.layer[k].level>42 && amb.layer[src].generated && amb.layer[src].role!=4)
                    dialogue_trim[src]=-5;
            }
        }
        if(++r->cursor==r->cell.count){
            if(played)amb_send_cell(k,&r->cell,step+2);
            r->cell.count=0;
            /* Leave the kit audible between complete sung or played answers. */
            r->start=step+(amb.layer[(r->route&7)-1].role==4?12:0);
            amb_reply_t *next=&reply_next[k];
            if(next->cell.count){
                unsigned grid=(r->route&REPLY_BAR)?16:4;
                r->cell=next->cell;next->cell.count=0;
                if((int32_t)(next->start-r->start)>0)r->start=next->start;
                else r->start=(r->start+grid)&~(grid-1u);
                r->cursor=0;
            }
        }
    }
    return 1;
}
/* The eight-bar score begins when Orchestra enters, including a queued
 * change four bars into playback. The same turns drive the grid and notes. */
static const uint8_t orch_time[4][5]={{0,3,6,10,14},{0,4,7,12,14},{1,3,8,11,14},{0,5,7,10,13}};
static void amb_orchestra_seats(unsigned step)
{
    orch_count=0;
    if(amb.policy.active[2]!=AMB_ORCHESTRA){
        if(orch_root)memset(dialogue_trim,0,sizeof dialogue_trim);
        orch_root=orch_quote.count=0;return;
    }
    if(!orch_root)orch_start=step;
    unsigned tick=step-orch_start;
    for(unsigned k=0;k<4;k++){
        if(amb_reply_auto(k) && amb.layer[k].role!=4 && !(amb_controls.reply[k]&7))
            orch_seats[orch_count++]=k;
    }
    /* Rotate the available players, including a two-player ensemble with
     * non-adjacent seats. No absent layer ever gets a turn. */
    if(orch_count>1)for(unsigned n=(tick>>7)%orch_count;n;n--){
        uint8_t first=orch_seats[0];
        for(unsigned j=1;j<orch_count;j++)orch_seats[j-1]=orch_seats[j];
        orch_seats[orch_count-1]=first;
    }
    if(!(tick&127)){
        unsigned seed=amb_hash(amb.policy.seed+tick/128);
        orch_root=(uint8_t)(ambr.voicing[0]%12+48);
        orch_shape=seed>>8;
        /* The first exposition lasts four bars. Later statements can
         * tighten early or stretch the solo exchange for a bar. */
        orch_split=tick?48+16*(seed%3):64;
    }
    if(!(tick&31)){
        if(orch_quote.count){
            orch_line=orch_quote;orch_quote.count=0;
            while(orch_line.count>2 && orch_line.offset[orch_line.count-1]>14)orch_line.count--;
        }else{
            /* Use the harmony as the anchor. Choose contour independently
             * of the rhythm, then let the next player complete the thought. */
            static const int8_t pitch[4][5]={{0,3,7,5,2},{0,-2,-5,2,3},{0,5,3,7,10},{0,7,5,-2,2}};
            orch_line.count=3+((orch_shape+(tick>>5))%3);
            for(unsigned i=0;i<orch_line.count;i++){
                orch_line.offset[i]=orch_time[(orch_shape>>2)&3][i];
                orch_line.notes[i]=amb_pool_nearest(orch_root+pitch[orch_shape&3][i]);
                orch_line.accent[i]=((const uint8_t[]){93,74,86,80,68})[i];
            }
        }
    }
}
static unsigned amb_orchestra_turn(unsigned t,unsigned split)
{
    return t<split?t>>4:(t>>3)-(split>>4);
}
static int amb_orchestra_step(unsigned k,unsigned step)
{
    if(orch_count<2)return 0;
    unsigned chair=0;
    while(chair<orch_count && orch_seats[chair]!=k)chair++;
    if(chair==orch_count)return 0;
    unsigned t=(step-orch_start)&127;
    int centre=amb_chair_register(k);
    int v=amb.layer[k].engine==ENGI_AMB_SAMPLE?104:amb.layer[k].role==2?61:90;
    if(t>=112){
        unsigned roll=chair*((orch_shape>>4)&3);
        if(t==112+roll){
            /* Pitch classes come from the live chord. A patch transpose
             * must not pull a player out of the final harmony. */
            int pcs[4],n=amb_chord_tones(amb_pool(),amb.key,amb.chord,pcs);
            int note=nearest(centre,(pcs[chair%n]+120-trk_trans(&trk[k]))%12,30,96);
            if(amb_dialogue_hit(k,step,note,v-6,19-roll))amb_dialogue_focus(k,82);
        }
        return 1;
    }
    unsigned turn=amb_orchestra_turn(t,orch_split);
    if(turn%orch_count!=chair)return 1;
    unsigned fast=t>=orch_split,d=fast?(t&7):t&15;
    unsigned count=orch_line.count;
    int answer=turn&1;
    if(fast && count>2)count=2+((turn+orch_shape)&1);
    int root=nearest(centre,orch_line.notes[0]%12,30,95);
    for(unsigned j=0;j<count;j++){
        int last=j+1==count;
        unsigned at=orch_line.offset[j]>>fast;
        if(fast && at<2*j)at=2*j;
        if(d!=at || (amb.layer[k].role==1 && j && (fast || !last)))continue;
        int rise=(int)orch_line.notes[j]-orch_line.notes[0];
        if(rise>12 || rise< -12)rise%=12;
        if(turn&2)rise=-rise;
        int note=answer && last?amb_chord_landing(root+(rise>0?2:-3)):amb_pool_nearest(root+rise);
        int gate=amb.layer[k].role==1?27:last?14:6;
        int velocity=clamp(v+orch_line.accent[j]-88+(fast?4:0),36,118);
        note=nearest(note,(note+120-trk_trans(&trk[k]))%12,24,96);
        if(amb_dialogue_hit(k,step,note,velocity,gate>>fast))
            amb_dialogue_focus(k,amb.layer[k].role==2?88:92);
        break;
    }
    return 1;
}
