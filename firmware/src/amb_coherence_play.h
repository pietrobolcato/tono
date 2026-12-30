/* SPDX-License-Identifier: GPL-3.0-only */
static void coh_bar(unsigned bar)
{
    unsigned level=coh_level();
    coh.play=0;
    if(!bar || !coh_on()){memset(&coh,0,sizeof coh);return;}
    unsigned best=0;
    for(unsigned k=0;k<4;k++){
        amb_motif_t *c=coh.heard+k;
        unsigned n=c->count;
        if(n<2 || !coh_free(k) || amb.layer[k].role==3)continue;
        unsigned turns=0;
        for(unsigned i=1;i<n;i++)turns+=c->notes[i]!=c->notes[i-1];
        if(!turns || (turns==1 && n>3))continue;
        unsigned score=turns*2+n+32*c->visited+(amb.layer[k].role==2?3:0);
        if(score>best && (c->visited || (!coh.guest && !coh.rest && !coh.left))){
            best=score;coh.theme=*c;coh.lead=k;
        }
    }
    memset(coh.heard,0,sizeof coh.heard);
#ifdef SYM_DEVICE
    /* An incoming line has precedence. Reprise it once the original
     * player rests, only while the conductor still owns the offer. */
    if(duet.seat){coh.guest=best>=32;coh.left=0;return;}
    if(!duet.ready && coh.theme.visited){memset(&coh,0,sizeof coh);return;}
#endif
    if(best || coh.guest){
        coh.left=level;coh.rest=(level==1?8:level==2?5:3)+(amb_hash(bar+amb.policy.seed)&3);
        coh.guest=0;coh.partner=4;
        for(unsigned j=1;j<4;j++){
            unsigned k=(coh.lead+j)&3;
            if(coh_free(k) && (coh.partner==4 || amb.layer[k].role==2))coh.partner=k;
        }
    }
    if(!coh.left){if(coh.rest)coh.rest--;return;}
    if(!coh_free(coh.lead)){coh.left=0;return;}
    if(coh.left>level)coh.left=level;
    coh.play=level+1-coh.left--;
    unsigned n=coh.theme.count;
    coh.from=coh.play==3?0:coh.play==2?(n>3?n-3:1):level==1?n-1:n;
}
static int coh_step(unsigned k,unsigned step)
{
    if(!coh.play || !coh_on() || !coh_free(k) || !coh_free(coh.lead))return 0;
    amb_motif_t *c=&coh.theme;
    int together=coh.partner==k;
    unsigned first=together?coh.from:0, tick=step&15;
    if((!together && coh.lead!=k) || first>=c->count || tick<c->offset[first])return 0;
#ifdef SYM_DEVICE
    if(c->visited && !duet.ready)return 0;
#endif
    for(unsigned i=first;i<c->count;i++)if(tick==c->offset[i]){
        int pitch=c->notes[i];
        if(together){
            int centre=amb_chair_register(k);
            /* One octave shift for the line, not a fresh inversion on
             * every note. Keep a wide leap in the listener's register. */
            int anchor=c->notes[first];
            pitch+=nearest(centre,anchor%12,centre-7,centre+7)-anchor;
            while(pitch>centre+10)pitch-=12;
            while(pitch<centre-10)pitch+=12;
        }
        pitch=amb_pool_nearest(pitch);
        int v=clamp(c->accent[i],44,92);
        if(together)v=v*3/4;else v-=coh.play*2;
        unsigned gate=i+1<c->count?c->offset[i+1]-tick:4;
        if(i==first)garden_cancel(k);
        if(together && (tick&1) && voice_budget_used(trk+k)>=voice_cap())break;
        coh.emitting=together?2:1;
#ifdef SYM_DEVICE
        if(c->visited)duet.note=pitch;
#endif
        amb_dialogue_hit(k,step,clamp(pitch-trk_trans(&trk[k]),20,100),v,clamp(gate,1,5));
#ifdef SYM_DEVICE
        duet.note=0;
#endif
        coh.emitting=0;
    }
    return 1;
}
