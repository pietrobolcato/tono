/* SPDX-License-Identifier: GPL-3.0-only */
static const char *const amb_arp_sources[]={"Song","Held","Latch"};
static unsigned amb_arp_gate(const amb_arp_t *a)
{return a->gate?a->gate*10:60;}

/* Materialise the current voicing at an onset. For sorted orders octaves
 * interleave correctly even if the source chord spans more than an octave. */
static unsigned amb_arp_pitches(unsigned k,uint8_t *out,int expand)
{
    const amb_arp_t *a=&amb_controls.arp[k];
    unsigned n=0;
    for(unsigned oct=0;oct<=(expand?a->spread:0);oct++){
        for(unsigned i=0;i<(a->source?8u:4u);i++){
            int note;
            if(!a->source)note=ambr.voicing[i];
            else if(a->source==2)note=a->latched[i];
            else{
                unsigned key=melody_pass[k].arp.held[i];
                note=key?52+(int)key+12*song.octave:0;
            }
            if(!note)continue;
            note+=12*(int)oct;
            if(note>127)continue;
            unsigned p=0;
            while(p<n && out[p]!=note && (a->order==ARP_PLAYED || out[p]<note))p++;
            if(p<n && out[p]==note)continue;
            for(unsigned j=n;j>p;j--)out[j]=out[j-1];
            out[p]=note;n++;
        }
    }
    return n;
}

/* The keyboard belongs to the selected Pattern page. Press edges carry
 * playing order. A second overlapping key extends the same latched chord. */
static void amb_arp_keyboard(uint32_t edges)
{
    for(unsigned k=0;k<4;k++){
        if(!amb_arp_active(&amb.layer[k]))continue;
        amb_arp_t *a=&amb_controls.arp[k];
        if(!a->source)continue;
        struct amb_melody_pass *p=&melody_pass[k];
        int editing=ambr.view==1 && ambr.page==4 && ambr.edit_layer==k && !ambr.help &&
            !ambr.local_preset && ambr.proposal==255 && ambr.piece_preview==255;
        uint32_t down=editing?edges:0,held=editing?(fm1_in.notes&p->arp.keys&~down):0;
        if(!down && held==p->arp.keys)continue;
        ambr.loading=1;
        uint8_t *keys=a->source==2?a->latched:p->arp.held;
        unsigned n=0;
        for(unsigned i=0;i<8 && keys[i];i++){
            if(a->source==2?(!down || held):((held>>(keys[i]-1))&1u))keys[n++]=keys[i];
        }
        for(unsigned i=0;i<27 && n<8;i++)if((down>>i)&1u){
            unsigned note=a->source==2?53+(int)i+12*song.octave:1+i;
            unsigned j=0;while(j<n && keys[j]!=note)j++;
            if(j==n && (a->source==2 || ((fm1_in.notes>>i)&1u)))keys[n++]=note;
        }
        memset(keys+n,0,8-n);
        p->arp.keys=(held|down)&fm1_in.notes;
        if(down && !held)p->arp.position=0;
        if(a->source==1 && !n)amb_release(k);
        ambr.dirty=1;ambr.loading=0;
    }
}
