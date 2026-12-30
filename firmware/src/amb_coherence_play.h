/* SPDX-License-Identifier: GPL-3.0-only */
/* A quick riff fills the cell in one bar. Let a spacious line carry over
 * until it has a contour, with a bounded wait even at one onset per bar. */
static unsigned coh_choose(void)
{
    unsigned best=0;
    for(unsigned k=0;k<4;k++){
        amb_motif_t *c=coh.heard+k;
        unsigned n=c->count;
        if(n && coh_source(k)){
            if(!c->visited && n<3 && coh.age[k]<32){
                coh.age[k]+=16;continue;
            }
            unsigned turns=0;
            for(unsigned i=1;i<n;i++)turns+=c->notes[i]!=c->notes[i-1];
            const amb_layer_t *l=amb.layer+k;
            unsigned score=turns*2+n+(l->level>>4)+32*c->visited;
            if(turns && score>best &&
               (c->visited || (!coh.guest && !coh.rest && !coh.left))){
                best=score;coh.theme=*c;coh.lead=k;
            }
        }
        coh.age[k]=c->count=c->visited=0;
    }
    return best;
}
static void coh_bar(unsigned bar)
{
    /* Two, three or four complete statements, even across bar lines.
     * Mid preserves the old High, including the wait between phrases. */
    unsigned passes=coh_level()+1;
    if(!bar || !coh_on()){memset(&coh,0,sizeof coh);return;}
    amb_motif_t *c=&coh.theme;
    unsigned prev=coh.play;
    coh.play=0;
    /* Finish a multi-bar pass before collecting a new subject. */
    unsigned more=prev && coh.offset+16<=c->offset[c->count-1];
    if(more)coh.left++;
    unsigned best=coh_choose();
#ifdef SYM_DEVICE
    if(duet.seat){coh.guest=best>=32;coh.left=0;return;}
    if(!duet.ready && c->visited){memset(&coh,0,sizeof coh);return;}
#endif
    if(best || coh.guest){
        unsigned gap=amb_hash(bar+amb.policy.seed);
        coh.left=passes;
        coh.rest=passes==4?1+(gap&1):(passes==2?5:3)+(gap&3);
        coh.guest=0;coh.partner=4;coh.joined=0;
        for(unsigned j=1;j<4;j++){
            unsigned k=(coh.lead+j)&3;
            if(amb.layer[k].generated && coh_source(k) && amb.layer[k].role!=3 && !amb_acid(amb.layer+k) &&
               (coh.partner==4 || amb.layer[k].role==2))coh.partner=k;
        }
    }
    if(!amb.layer[coh.lead].generated && coh.partner==4)coh.left=coh.rest=0;
    if(!coh.left){if(coh.rest)coh.rest--;return;}
    if(!coh_source(coh.lead)){coh.left=0;return;}
    if(coh.left>passes)coh.left=passes;
    coh.play=passes+1-coh.left--;
    /* High pairs the voices straight away. On the final pass the second
     * voice returns to its own part until the shared ending. */
    if(passes==4)coh.play=coh.play==4?2:3;
    coh.offset=more && !best?coh.offset+16:0;
    unsigned n=c->count;
    coh.from=coh.play==3?0:coh.play==2?(n>3?n-3:1):n;
}
/* Prefer a phrase that actually sounded on two parts. Fit its final
 * three attacks to Memory's one-bar reply without storing a new score. */
static void coh_remember(void)
{
    amb_motif_t *c=&coh.theme;
    if(c->visited || journey.recall || c->count<3 || ++coh.joined!=2)return;
    reprise.opening[coh.lead].count=0;
    for(unsigned i=c->count-3;i<c->count;i++)
        reprise_capture(coh.lead,c->notes[i],c->accent[i]&127,c->offset[i]);
}
/* Shared with the panel forecast. A negative result skips a pickup. */
static int coh_pitch(const amb_motif_t *c,unsigned k,unsigned i,unsigned first,int together)
{
    int pitch=c->notes[i];
    if(together){
        if(i>first && i+1<c->count && c->offset[i]-c->offset[i-1]<2 && (c->accent[i]&127)<96 && (i&1))return -1;
        int centre=amb_chair_register(k);
        int anchor=c->notes[first];
        pitch+=nearest(centre,anchor%12,centre-7,centre+7)-anchor;
        while(pitch>centre+10)pitch-=12;
        while(pitch<centre-10)pitch+=12;
    }
    return amb_pool_nearest(pitch);
}
static int coh_step(unsigned k,unsigned step)
{
    if(!coh.play || !amb.layer[k].generated || !coh_on() || !coh_source(k) || !coh_source(coh.lead))return 0;
    amb_motif_t *c=&coh.theme;
    int together=coh.partner==k;
    unsigned first=together?coh.from:0, tick=coh.offset+(step&15);
    if((!together && coh.lead!=k) || first>=c->count || tick<c->offset[first])return 0;
#ifdef SYM_DEVICE
    if(c->visited && !duet.ready)return 0;
#endif
    /* A full cell leaves space after the last note for a new pickup. */
    if(c->count==AMB_REPLY_NOTES && tick>c->offset[c->count-1])return 0;
    for(unsigned i=first;i<c->count;i++)if(tick==c->offset[i]){
        int pitch=coh_pitch(c,k,i,first,together);
        if(pitch<0)break;
        int v=c->accent[i]&127;
        int note=clamp(pitch-trk_trans(&trk[k]),20,100);
        unsigned gate=i+1<c->count?c->offset[i+1]-tick:4;
        if(i==first)garden_cancel(k);
        if(together && (tick&1) && voice_budget_used(trk+k)>=voice_cap())break;
        coh.emitting=together?2:1;
#ifdef SYM_DEVICE
        if(c->visited)duet.note=pitch;
#endif
        if(!together && amb_acid_phrase(amb_layer_score(k),amb.layer+k)){
            unsigned speed=amb.layer[k].speed;
            unsigned slot=(step>>speed)&15;
            ambr.recent[k][slot]=note;ambr.recent_vel[k][slot]=v;
            if(amb_keep_onset(k,step))amb_acid_step(k,note,v,speed,(c->accent[i]>>7));
        }else{
            v=clamp(v,44,92);
            v=together?v:v-coh.play*2;
            if(amb_dialogue_hit(k,step,note,v,clamp(gate,1,12)) && together)coh_remember();
        }
#ifdef SYM_DEVICE
        duet.note=0;
#endif
        coh.emitting=0;
    }
    return 1;
}
