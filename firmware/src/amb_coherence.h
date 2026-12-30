/* SPDX-License-Identifier: GPL-3.0-only */
/* Listen across up to three bars, never read the next bar or draw from the Auto RNG.
 * The player hears its rhythm again before another part joins the ending.
 * All notes use existing seats, gates and the normal admission limit. */
#define TONO_COHERENCE 1
static int coh_source(unsigned k)
{
    const amb_layer_t *l=amb.layer+k;
    /* A fixed one-bar line may teach a free player. Only generated
     * parts are ever written to, even when the caller changes mode. */
    return (l->generated ? amb_reply_auto(k) :
        amb_chair_on(k) && amb_melody_layer(l) && !l->speed && !amb_controls.melody[k]) &&
        !amb_controls.reply[k] && l->level>=28 && !(amb_travel_guard()&(1u<<k)) &&
        l->role!=4 && l->role!=1 && l->role!=AMB_SAMPLE_ROLE &&
        !amb_opera(l) && !amb_uta(l);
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
    if(coh.emitting || inside_reply || !coh_on() || !coh_source(k))return;
    amb_motif_t *c=coh.heard+k;
    unsigned i=c->count,t=coh.age[k]+(dialogue_tick&15);
    if(i && t<=c->offset[i-1])return;
    /* In a busy riff it is often the pickup at the end that changes.
     * Roll the window forward, keeping its original time within the bar. */
    if(i==AMB_REPLY_NOTES){
        c->count=--i;
        for(unsigned j=0;j<i;j++){
            c->notes[j]=c->notes[j+1];
            c->offset[j]=c->offset[j+1];
            c->accent[j]=c->accent[j+1];
        }
    }
    /* The top bit is free in a MIDI velocity. Carry each slide with
     * its attack, even if the phrase crosses a bar or the window rolls. */
    unsigned slot=(dialogue_tick>>amb.layer[k].speed)&15;
    c->offset[i]=t;c->accent[i]=v|((ambr.recent_slide[k]>>slot&1)<<7);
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
