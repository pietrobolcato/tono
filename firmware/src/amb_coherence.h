/* SPDX-License-Identifier: GPL-3.0-only */
/* Listen for one bar, never read the next bar or draw from the Auto RNG.
 * The player hears its rhythm again before another part joins the ending.
 * All notes use existing seats, gates and the normal admission limit. */
#define TONO_COHERENCE 1
static int coh_free(unsigned k)
{
    const amb_layer_t *l=amb.layer+k;
    return amb_reply_auto(k) && !amb_controls.reply[k] && l->level>=28 &&
        !(amb_travel_guard()&(1u<<k)) && l->role!=4 && l->role!=1 &&
        !amb_opera(l) && !amb_uta(l) && !amb_acid(l);
}

static int coh_on(void)
{
#ifdef SYM_DEVICE
    if(sy_hold)return 0;
#endif
    return coh_level() && amb_walk_value(0) && !recall_bar && !ambr.loading &&
        ambr.solo<0 && amb.policy.active[2]!=AMB_ORCHESTRA;
}
static void coh_hear(unsigned k,unsigned n,unsigned v)
{
    if(coh.emitting || inside_reply || !coh_on() || !coh_free(k))return;
    amb_motif_t *c=coh.heard+k;
    unsigned i=c->count,t=dialogue_tick&15;
    if(i>=5 || (i && t<=c->offset[i-1]))return;
    c->offset[i]=t;c->accent[i]=v;
#ifdef SYM_DEVICE
    if(duet.note){
        c->notes[i]=duet.note;c->visited=1;
    }else
#endif
    c->notes[i]=clamp((int)n+trk_trans(&trk[k]),12,115);
    /* Discard a third consecutive copy. Leave the rest of the bar
     * available for a change of pitch, including a late pickup. */
    if(i<2 || c->notes[i]!=c->notes[i-1] || c->notes[i]!=c->notes[i-2])c->count++;
}
