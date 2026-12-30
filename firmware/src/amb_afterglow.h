/* SPDX-License-Identifier: GPL-3.0-only
 * Afterglow. One bar of gate history, three bars of pencil marks.
 * The quarter-width lights come solely from allocated synth voices.
 * Keep the history and forecast in the unused tail of the LCD strip.
 * Only the display thread touches it, only while this view owns the LCD. */
typedef struct {int16_t a,b;uint8_t pitch;} glow_span_t;
typedef struct {uint32_t start,age,ms;uint8_t pitch;} glow_voice_t;
typedef struct {
    glow_voice_t live[NVOICE];
    struct {uint32_t start,end;uint8_t pitch;} past[48];
    glow_span_t plan[196];
    unsigned count,head;
    int low,range;
    uint8_t enabled,role,mono;
} glow_lane_t;
typedef struct __attribute__((may_alias)){
    uint32_t step,seed;
    glow_lane_t lane[4];
    garden_layer_t shadow;
    uint8_t running,level;
} glow_state_t;
_Static_assert(sizeof(glow_state_t)<=sizeof(cv_px)-240*60*sizeof(*cv_px),"Zen strip scratch");
static uint8_t glow_fresh=1;

static void glow_add(glow_lane_t *r,int start,int end,unsigned note)
{
    if(!note || end<=0 || start>=800 || r->count>=NELEM(r->plan))return;
    if(r->mono && r->count){
        glow_span_t *last=r->plan+r->count-1;
        if(last->pitch==note && last->b==start){last->b=end;return;}
    }
    r->plan[r->count++]=(glow_span_t){clamp(start,-256,800),clamp(end,1,800),note};
}

/* Render Garden's independent loops from a private scheduler, including
 * their pending off-grid hits. No audio callback runs on the copy. */
static void glow_garden(glow_lane_t *r,garden_layer_t *g,unsigned k,unsigned step,unsigned unit)
{
    *g=garden_layer[k];
    uint32_t origin=g->ready?g->now-ambr.phase:0;
    for(unsigned i=0;i<=48;i++){
        g->now=origin+i*unit;
        for(unsigned j=0;j<NELEM(g->event);j++){
            garden_event_t *e=g->event+j;
            if(e->velocity && (int32_t)(g->now-e->off)>=0)e->velocity=0;
        }
        if(i || !g->ready){
            uint8_t hit[4]={0};
            garden_plan(g,k,step+i,hit);
            for(unsigned j=0;j<4;j++)if(hit[j])glow_add(r,16*i,16*i+10,hit[j]);
        }
        for(unsigned j=0;j<NELEM(g->event);j++){
            garden_event_t *e=g->event+j;
            if(!e->velocity || (i && e->playing))continue;
            int a=(int32_t)(e->due-origin),b=(int32_t)(e->off-origin);
            glow_add(r, a*16/(int)unit,b*16/(int)unit,e->note);
            e->playing=1;
        }
    }
}
static void glow_plan(glow_state_t *state,unsigned k,unsigned step,unsigned unit,int movement)
{
    const amb_piece_t *score=amb_layer_score(k);
    const amb_layer_t *l=amb.layer+k;
    glow_lane_t *r=&state->lane[k];
    r->count=0;
    int arp=l->generated && amb_play_mode(k)==AMB_ARP;
    int line=l->generated && !arp && score->policy.active[1]==AMB_COUNTERPOINT && cp.length && cp_line(k);
    r->mono=(line || !l->generated || arp) && l->role!=4;
    if(l->generated && !arp && !line && score->policy.active[0]==8 && l->role!=5 && !amb_acid_phrase(score,l)){
        /* Coherence can suspend this loop. Restarting it at every
         * step would make Movement show hits forever receding. */
        if(!movement || !song.playing || garden_layer[k].ready)
            glow_garden(r,&state->shadow,k,step,unit);
        return;
    }
    static const uint8_t drum[]={36,38,42,50};
    unsigned speed=amb_routed(k,ROUTE_SPEED,l->speed,0,3);
    unsigned stride=1u<<(line?cp_speed(k,speed):speed);
    amb_grid_cue_t cue=ambr.grid_cue[k];
    unsigned pos=melody_pass[k].arp.position;
    uint8_t keys[24];
    unsigned nkeys=arp?amb_arp_pitches(k,keys,1):0;
    const amb_arp_t *a=amb_controls.arp+k;
    int timing=arp && amb_arp_switch(k,ROUTE_ARP_TIMING,a->layer_time);
    if(timing)stride=1;
    amb_participation_t parts[4];
    for(unsigned i=ambr.step?1:0;i<=48;i++){
        unsigned t=step+i,at=i*16,mask=0;
        if(l->generated){
            if(i<=1 || !(t&15))amb_participation(parts,t);
            mask=amb_policy_events(&score->policy,t,parts);
        }
        if(arp){
            if(nkeys && !(t%stride) && (!timing || (mask&(1u<<k))) && amb_keep_onset(k,t)){
                unsigned order=amb_routed(k,ROUTE_ARP_ORDER,a->order,0,ARP_ORDERS-1);
                unsigned gate=amb_routed(k,ROUTE_ARP_GATE,amb_arp_gate(a),10,100);
                unsigned n=amb_arp_index(order,pos++,nkeys,score->policy.seed+t*13u+k);
                glow_add(r,at,at+16*stride*gate/100,keys[n]);
            }
        }else if(l->role==4){
            if(!amb_keep_onset(k,t))continue;
            if(l->generated){
                unsigned m=amb_routed(k,ROUTE_MUTATE,l->mutation,0,100);
                if(mask&(1u<<k))glow_add(r,at,at+10,drum[amb_hash(score->policy.seed+t+k*53+t/16*m)%4]);
            }else for(unsigned j=0;j<4;j++)
                if(amb_routed(k,ROUTE_HIT+j,(l->drums[j]>>(t&15))&1,0,1))glow_add(r,at,at+10,drum[j]);
        }else if(!l->generated || line){
            if(t%stride || !amb_keep_onset(k,t))continue;
            unsigned slot=t/stride%16,note;
            if(line)note=cp_note(&score->policy,k,t,mask);
            else{
                unsigned mode=amb_melody_mode(k);
                note=mode && mode<4?amb_melody_note(k,slot):l->notes[slot];
                if(note)note=amb_routed(k,ROUTE_NOTE,note,1,127);
            }
            glow_add(r,at,at+stride*(stride>=4?16:12),note);
        }else{
            unsigned gate=unit;
            uint8_t notes[2];
            unsigned aligned=amb_align_cue(l,k,t,mask,&cue);
            unsigned n=amb_generated_notes(k,t,aligned,notes,&gate);
            if(amb_keep_onset(k,t))for(unsigned j=0;j<n;j++)glow_add(r,at,at+gate*16/unit,notes[j]);
        }
    }
}
static void glow_update(glow_state_t *s,unsigned step,unsigned unit,unsigned tick)
{
    int reset=glow_fresh || s->seed!=amb.policy.seed || s->step>step || s->running!=song.playing;
    if(reset)memset(s,0,sizeof *s);
    for(unsigned k=0;k<4;k++){
        glow_lane_t *r=s->lane+k;
        unsigned role=amb.layer[k].role;
        if(!amb_chair_on(k) || !amb.layer[k].level || trk[k].p[P_MUTE]){
            r->enabled=0;continue;
        }
        int init=!r->enabled || r->role!=role;
        if(init){memset(r,0,sizeof *r);r->enabled=1;r->role=role;}
        if(init || step!=s->step)glow_plan(s,k,step,unit,0);
        for(unsigned i=0;i<NVOICE;i++){
            const voice_t *v=&trk[k].v[i];
            glow_voice_t *p=r->live+i;
            int hit=v->active && v->stage<4 && (v->gate || (role==4 && !init && (p->age!=v->age || fm1_ms-p->ms<160)));
            int change=p->age!=v->age || p->pitch!=v->note;
            if(p->pitch && (!hit || change || (role==4 && fm1_ms-p->ms>160))){
                unsigned j=r->head++%NELEM(r->past);
                r->past[j].start=p->start;r->past[j].end=tick;r->past[j].pitch=p->pitch;
                p->pitch=0;
            }
            if(hit && (p->age!=v->age || (p->pitch && change) || init)){
                *p=(glow_voice_t){tick,v->age,fm1_ms,v->note};
                if(init && role!=4)for(unsigned j=0;j<r->count;j++){
                    const glow_span_t *n=r->plan+j;
                    if(n->pitch==p->pitch && n->a<0)p->start+=n->a;
                }
            }
        }
        /* Frame the opening phrase, then keep its pitch scale stable. */
        if(!r->range){
            int lo=128,hi=0;
            for(unsigned i=0;i<r->count+NVOICE;i++){
                int n=i<NVOICE?r->live[i].pitch:r->plan[i-NVOICE].pitch;
                if(n && n<lo)lo=n;
                if(n>hi)hi=n;
            }
            if(hi){
                r->range=clamp(hi-lo,12,72);
                r->low=(lo+hi-r->range)/2;
            }
        }
    }
    s->step=step;s->seed=amb.policy.seed;s->running=song.playing;glow_fresh=0;
}

static int glow_x(int ticks){return 60+((clamp(ticks,-300,820)*15)>>6);}
static int glow_y(const glow_lane_t *r,int note)
{
    if(r->role==4)return note<=36?48:note<=42?31:13;
    return r->range?clamp(49-(note-r->low)*38/r->range,10,50):30;
}
static void glow_ribbon(int x,int end,int y,int half,uint16_t ink)
{
    int w=clamp(end-x,2,260),cut=w>=6 && half>=3?2:1;
    cv_rect(x,y-half+cut,w,2*(half-cut)+1,ink);
    if(w>2*cut)cv_rect(x+cut,y-half,w-2*cut,2*half+1,ink);
}
/* A sustained note can span many steps. Join the forecast as soon as
 * its first note touches the live gate. Rounding phase and gate down
 * separately can leave one tick between two touching ends. */
static int glow_gate_end(const glow_lane_t *r,int pitch,int phase,int remaining)
{
    int b=remaining?glow_x(remaining):63;
    if(r->mono && r->count){
        const glow_span_t *n=r->plan;
        int join=n->pitch==pitch && n->a<=phase+remaining+1;
        int edge=glow_x((join?n->b:n->a)-phase)-1;
        if(join || edge<b)b=edge;
    }else for(unsigned j=0;j<r->count;j++){
        const glow_span_t *n=r->plan+j;
        if(n->pitch==pitch && n->a<=phase && n->b>phase)b=glow_x(n->b-phase);
    }
    return clamp(b,63,240);
}
/* Bloom over the ribbon without punching dark rings through it. */
static void glow_star(int y,uint16_t ink,unsigned age)
{
    int radius=age<190?11:8;
    uint16_t white=RGB(255,249,221);
    for(int j=-radius;j<=radius;j++){
        int row=y+cv_oy+j;
        if(row<0 || row>=60)continue;
        uint16_t *pixel=cv_px+row*240+60;
        for(int i=-radius;i<=radius;i++){
            int d=i*i+j*j;
            if(d>=radius*radius)continue;
            unsigned a=(radius*radius-d)*100/(radius*radius);
            pixel[i]=swap16(ux_mix(swap16(pixel[i]),d<12?white:ink,a*a/(d<12?185:460)));
        }
    }
    cv_rect(60,y-3,1,7,white);cv_rect(57,y,7,1,white);
}
static void glow_draw_lane(const glow_lane_t *r,int k,unsigned tick,unsigned phase,uint16_t bg)
{
    static const uint16_t colours[]={RGB(247,137,84),RGB(130,202,226),RGB(230,152,193),RGB(241,203,107)};
    uint16_t ink=colours[k];
    uint16_t next=ux_mix(bg,ink,78),past=ux_mix(bg,ink,39);
    int drum=r->role==4,half=drum?2:r->role==3?6:r->role==0?4:2;
    for(unsigned i=0;i<r->count;i++){
        const glow_span_t *n=r->plan+i;
        int x=glow_x(n->a-(int)phase),y=glow_y(r,n->pitch);
        if(x<60 || x>=240)continue;
        int b=glow_x(n->b-(int)phase);
        if(!drum && i+1<r->count && r->plan[i+1].a>n->a && r->plan[i+1].a<n->b && r->role!=0 && r->role!=2)
            b=glow_x(r->plan[i+1].a-(int)phase)-1;
        glow_ribbon(x,drum?x+4:b-1,y,half,next);
        if(drum && y==13)cv_rect(x+1,y-1,2,3,bg);
    }
    for(unsigned i=0;i<NELEM(r->past);i++){
        if(!r->past[i].pitch || tick-r->past[i].end>265)continue;
        int x=glow_x((int32_t)(r->past[i].start-tick));
        int b=glow_x((int32_t)(r->past[i].end-tick));
        glow_ribbon(x,drum?x+4:b,glow_y(r,r->past[i].pitch),half,past);
    }
    for(unsigned i=0;i<NVOICE;i++){
        const glow_voice_t *v=r->live+i;
        if(!v->pitch)continue;
        int x=glow_x((int32_t)(v->start-tick)),b=63,y=glow_y(r,v->pitch);
        if(!drum){
            b=glow_gate_end(r,v->pitch,phase,ambr.off[k]*16/amb_unit());
            glow_ribbon(x-3,b+3,y,half+3,ux_mix(bg,ink,10));
            glow_ribbon(x-1,b+1,y,half+1,ux_mix(bg,ink,28));
            glow_ribbon(x,b,y,half,ink);
        }
    }
    for(unsigned i=0;i<NVOICE;i++)if(r->live[i].pitch)
        glow_star(glow_y(r,r->live[i].pitch),ink,fm1_ms-r->live[i].ms);
}
static void zen_afterglow(void)
{
    uint16_t bg=RGB(16,20,23);
    unsigned unit=amb_unit(),step=ambr.step?ambr.step-1:0;
    unsigned phase=ambr.step?ambr.phase*16/unit:0,tick=step*16+phase;
    glow_state_t *s=(glow_state_t *)(void *)(cv_px+240*60);
    /* One lane per strip, so the display state still has 60 rows of
     * private scratch, even on builds with just a half-screen canvas. */
    for(int k=0;k<4;k++){
        cv_begin(240,60,bg);
        if(!k)glow_update(s,step,unit,tick);
        if(s->lane[k].enabled)glow_draw_lane(s->lane+k,k,tick,phase,bg);
        cv_blit_cells(0,k*60);
    }
}
