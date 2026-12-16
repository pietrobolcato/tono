/* SPDX-License-Identifier: GPL-3.0-only */
/* ALGORITHM on Set List is a proposal. Unlike a live HOME turn it can
 * stay open while Auto keeps playing. Never let an old choice overwrite
 * a new player or write into the real recent-sound cache on browse. */
static struct {
    uint8_t role,patch,from,from_role;
} list_pick;
static int amb_list_free(unsigned k,int back)
{
    const amb_layer_t *l=amb.layer+k;
    return reprise_available(k) && l->generated && l->role!=6 &&
        !amb_uta(l) && !amb_opera(l) && !(l->role==5 && l->patch>=22) &&
        (!back || (travel.ready && (reprise.away&(1u<<k))));
}
static void amb_list_browse(int delta)
{
    /* Centre is live. Left recalls the most recently replaced sound
     * first, right offers the least recently changed player first. */
    unsigned order[8],n=0,centre=0,cursor=0;
    for(int back=1;back>=0;back--){
        unsigned used=0;
        for(int i=0;i<4;i++){
            unsigned seat=4;
            for(unsigned k=0;k<4;k++)if(!(used&(1u<<k)) && amb_list_free(k,back) &&
                (seat==4 || journey.last[k]<journey.last[seat]))seat=k;
            if(seat==4)break;
            order[n++]=seat+4*back;
            used|=1u<<seat;
        }
        if(back)centre=n;
    }
    cursor=centre;
    for(unsigned i=0;i<n;i++)if(ambr.proposal==order[i])cursor=i+(i>=centre);
    unsigned pos=clamp((int)cursor+delta,0,(int)n);
    if(pos==centre){
        if(cursor==centre)amb_say(delta<0?"No earlier sound":"No free Auto layer");
        ambr.proposal=255;return;
    }
    unsigned pick=order[pos-(pos>centre)],k=pick&3;
    const amb_layer_t *l=amb.layer+k,*v=pick>=4?travel.origin+k:l;
    through_seat_t seat=travel.ready?through_seats[k]:(through_seat_t){0};
    unsigned patch=pick>=4?v->patch:through_choose(k,travel.direction<0?-1:1,travel.chapter+1,l,&seat);
    if(pick<4 && patch==l->patch){amb_say("No new sound");ambr.proposal=255;return;}
    list_pick.role=v->role;list_pick.patch=patch;
    list_pick.from_role=l->role;list_pick.from=l->patch;
    ambr.proposal=pick;
}
static void amb_list_apply(void)
{
    unsigned k=ambr.proposal&3,back=ambr.proposal>=4;
    const amb_layer_t *l=amb.layer+k;
    if(!amb_list_free(k,back) || l->role!=list_pick.from_role || l->patch!=list_pick.from ||
       (back && (travel.origin[k].role!=list_pick.role || travel.origin[k].patch!=list_pick.patch))){
        amb_say("Layer changed / try again");ambr.proposal=255;return;
    }
    if(travel.pending_layers || amb_pending_ready || recall_bar || (song.playing && !travel.paused && reprise.next!=reprise.stage)){amb_say("Change still pending");return;}
    ambr.loading=1;
    if(!travel.ready)amb_landscape_start();
    if(travel.paused){reprise.next=reprise.stage;travel.wanted=travel.harmony;}
    /* Queue just this instrument. No extra chord or scene change. */
    through_seat_t *s=&through_seats[k];
    if(!back)through_prepare(l,s);
    s->from_role=l->role;s->from_patch=l->patch;s->next=list_pick.patch;
    travel.guarded_layers=amb_travel_guard();
    travel.pending_layers=1u<<k;travel.paused=0;travel.turn_layer=k+1;
    travel.indicator=0;amb_notices.travel=0;
    reprise.back=back;
    amb_auto_reset();
    if(!song.playing)reprise_commit(0);
    ambr.proposal=255;ambr.loading=0;
}
