/* SPDX-License-Identifier: GPL-3.0-only */
static const char *const amb_arp_sources[]={"Song","Held","Latch"};
static const char *const amb_order_names[]={"Up","Down","Up/Dn","As played","Dn/Up","Random"};
static unsigned amb_arp_period(unsigned order,unsigned count)
{return (order==ARP_UP_DOWN || order==ARP_DOWN_UP) && count>1?2*count-2:count;}
static unsigned amb_arp_index(unsigned order,unsigned pos,unsigned count,unsigned seed)
{
    unsigned period=amb_arp_period(order,count);
    pos%=period;
    if(pos>=count)pos=period-pos;
    if(order==ARP_DOWN || order==ARP_DOWN_UP)return count-1-pos;
    if(order==ARP_RANDOM)return amb_hash(seed)%count;
    return pos;
}
static void amb_pitch_insert(uint8_t *out,unsigned *count,unsigned note,unsigned order)
{
    if(!note || note>127)return;
    unsigned n=*count,p=0;
    while(p<n && out[p]!=note && (order==ARP_PLAYED || out[p]<note))p++;
    if(p<n && out[p]==note)return;
    for(unsigned j=n;j>p;j--)out[j]=out[j-1];
    out[p]=note;*count=n+1;
}
static unsigned amb_arp_source(unsigned k)
{return amb_routed(k,ROUTE_ARP_SOURCE,amb_controls.arp[k].source,0,2);}
static unsigned amb_arp_gate(const amb_arp_t *a)
{return a->gate?a->gate*10:60;}

/* Materialise the current voicing at an onset. For sorted orders octaves
 * interleave correctly even if the source chord spans more than an octave. */
static unsigned amb_arp_pitches(unsigned k,uint8_t *out,int expand)
{
    const amb_arp_t *a=&amb_controls.arp[k];
    unsigned n=0,source=amb_arp_source(k);
    unsigned spread=expand?amb_routed(k,ROUTE_ARP_RANGE,a->spread,0,2):0;
    unsigned order=amb_routed(k,ROUTE_ARP_ORDER,a->order,0,ARP_ORDERS-1);
    for(unsigned oct=0;oct<=spread;oct++){
        for(unsigned i=0;i<(source?8u:4u);i++){
            int note;
            if(!source)note=ambr.voicing[i];
            else if(source==2)note=a->latched[i];
            else{
                unsigned key=melody_pass[k].arp.held[i];
                note=key?52+(int)key+12*song.octave:0;
            }
            if(!note)continue;
            note+=12*(int)oct;
            amb_pitch_insert(out,&n,note,order);
        }
    }
    return n;
}

/* The keyboard belongs to the selected Pattern page. Press edges carry
 * playing order. A second overlapping key extends the same latched chord. */
static void amb_arp_keyboard(uint32_t edges)
{
    for(unsigned k=0;k<4;k++){
        if(!amb.layer[k].generated || !(amb_arp_active(&amb.layer[k]) || amb_play_mode(k)==AMB_ARP))continue;
        amb_arp_t *a=&amb_controls.arp[k];
        unsigned source=amb_arp_source(k);
        struct amb_melody_pass *p=&melody_pass[k];
        int editing=ambr.view==1 && ambr.page==4 && ambr.edit_layer==k && !ambr.help &&
            !ambr.local_preset && ambr.proposal==255 && ambr.piece_preview==255;
        uint32_t down=editing?edges:0,held=editing?(fm1_in.notes&p->arp.keys&~down):0;
        if(!down && held==p->arp.keys)continue;
        ambr.loading=1;
        /* Always track the actual fingers, even when an LFO selects Song or
         * Latch. A future Held interval cannot replay a released key. */
        uint8_t *keys=p->arp.held;
        unsigned n=0;
        for(unsigned i=0;i<8 && keys[i];i++)
            if((held>>(keys[i]-1))&1u)keys[n++]=keys[i];
        if(down && !held && source==2)memset(a->latched,0,sizeof a->latched);
        for(unsigned i=0;i<27;i++)if((down>>i)&1u){
            if(n<8 && ((fm1_in.notes>>i)&1u))keys[n++]=1+i;
            if(source==2){
                unsigned note=53+(int)i+12*song.octave,j=0;
                while(j<8 && a->latched[j] && a->latched[j]!=note)j++;
                if(j<8)a->latched[j]=note;
            }
        }
        memset(keys+n,0,8-n);
        p->arp.keys=(held|down)&fm1_in.notes;
        if(down && !held)p->arp.position=0;
        if(source==1 && !n)amb_release(k);
        ambr.dirty=1;ambr.loading=0;
    }
}
