/* SPDX-License-Identifier: GPL-3.0-only */
/* A mark is a new attack, a hairline is a held gate. Only the part ahead
 * of the playhead is a projection. Keep the live cue queues, seats, random
 * streams and sound engines out of the drawing path. */
static void amb_score(unsigned interplay)
{
    amb_policy_t p=amb.policy;
    unsigned pending=0;
    for(unsigned i=0;i<3;i++){
        p.active[i]=amb_gen_style(i);
        pending|=p.active[i]!=amb.policy.active[i];
    }
    /* Show six bars of comparable density, even with written or muted
     * parts. Only Orchestra uses a moving score. */
    if(interplay==5){
        cv_rect(18,128,204,1,DISPLAY_GRID);
        for(unsigned i=0;i<16;i++){
            int h=1+amb_triangle(i*2,48)*16/100;
            cv_rect(18+i*8,129-h,6,h,DISPLAY_TRACE);
        }
        amb_text(18,133,"SWELL",SCOPE_INK,6);
        amb_text(152,133,"SHARED REST",SCOPE_INK,12);
        return;
    }
    if(interplay!=AMB_ORCHESTRA){
        const amb_participation_t parts[4]={{1,40},{1,35},{1,48},{1,25}};
        for(unsigned k=0;k<4;k++){
            char number[2]={'1'+k,0};
            cv_text(18,110+k*8,&AF_TONO_NAV,number,SCOPE_INK);
        }
        for(unsigned i=0;i<24;i++){
            unsigned mask=0;
            for(unsigned step=0;step<4;step++)mask|=amb_policy_events(&p,i*4+step,parts);
            for(unsigned k=0;k<4;k++){
                int active=(mask>>k)&1;
                cv_rect(30+i*8,114+k*8,6,active?3:1,
                        active?(amb_theme()?amb_accent(k):DISPLAY_TRACE):DISPLAY_GRID);
            }
        }
        return;
    }
    unsigned count=orch_count;
    unsigned mock=pending || !song.playing || count<2;
    unsigned size=128,now=dialogue_tick;
    unsigned pos=(now-orch_start)%size,start=now-pos;
    const char *msg=!song.playing?"PLAY to start":pending?"Next 4-bar mark":mock?"Need 2 Auto layers":0;
    if(mock)count=4;
    uint16_t ink[4];
    unsigned stride[4];
    amb_grid_cue_t cue[4];
    memcpy(cue,ambr.grid_cue,sizeof cue);
    for(unsigned k=0;k<4;k++){
        char number[2]={'1'+k,0};
        ink[k]=amb_accent_text(k);
        cv_text(18,110+k*8,&AF_TONO_NAV,number,ink[k]);
        cv_rect(30,114+k*8,193,1,DISPLAY_GRID);
        stride[k]=1u<<amb_routed(k,ROUTE_SPEED,amb.layer[k].speed,0,3);
    }
    for(unsigned t=0;t<=size;t+=16)cv_rect(30+t*192/size,111,1,31,DISPLAY_GRID);
    amb_participation_t part[4];
    unsigned last[4]={0};
    unsigned seats=0;
    for(unsigned i=0;i<count;i++)seats|=1u<<(mock?i:orch_seats[i]);
    for(unsigned t=0;t<size;t++){
        unsigned step=start+t,bits=0,x=30+192*t/size,w=30+192*(t+1)/size-x;
        int played=!msg && t<=pos;
        if(played)bits=amb_played[step%192];
        else{
            unsigned split=mock?64:orch_split,shape=mock?0:orch_shape;
            unsigned turn=amb_orchestra_turn(t,split),fast=t>=split;
            for(unsigned i=0;i<count;i++){
                unsigned k=mock?i:orch_seats[i];
                if(t>=112){
                    unsigned at=112+i*((shape>>4)&3);
                    if(t>=at)bits|=(t==at?1u:16u)<<k;
                }else if(turn%count==i){
                    unsigned d=t&(fast?7:15),n=3+((shape+((step-orch_start)>>5))%3);
                    if(fast)n=2+((turn+shape)&1);
                    bits|=16u<<k;
                    for(unsigned j=0;j<n;j++){
                        unsigned at=orch_time[(shape>>2)&3][j]>>fast;
                        if(fast && at<2*j)at=2*j;
                        if(d==at && (mock || amb.layer[k].role!=1 || !j || (!fast && j+1==n)))bits|=1u<<k;
                    }
                }
            }
        }
        if(!played && seats!=15){
            if(!(t&15) || (!msg && t==pos+1))amb_participation(part,step);
            unsigned mask=amb_policy_events(&p,step,part);
            for(unsigned k=0;k<4;k++){
                const amb_layer_t *l=amb.layer+k;
                if((seats&(1u<<k)) || !amb_chair_on(k))continue;
                unsigned bit=1u<<k,hit=mask&bit,s=stride[k],slot=(step/s)&15;
                if(l->generated && p.active[0]==8 && p.active[1]<AMB_ACID_PHRASE && l->role!=5 && amb_play_mode(k)!=AMB_ARP){
                    const garden_layer_t *g=&garden_layer[k];
                    if(!garden_allow(&p,step,k))continue;
                    if(g->ready && l->role==4){
                        hit=0;
                        for(unsigned j=0;j<3;j++)if(!g->pulse_rest)
                            hit|=(g->pulse_pattern[j]>>(step%garden_pulse_len[j]))&1;
                    }else if(g->ready && (l->role==2 || l->role>=6)){
                        hit=0;
                        if(!(step%s))for(unsigned j=0;j<4;j++){
                            const garden_loop_t *loop=g->loop+j;
                            unsigned ix=(loop->position+(step-1-now)/s)%garden_length[j];
                            if(!loop->rest && loop->offset[ix]>=0)hit=1;
                        }
                    }else{
                        hit=!(step%16);
                        bits|=bit<<4;
                    }
                }else if(l->role==4){
                    if(!l->generated)hit=((l->drums[0]|l->drums[1]|l->drums[2]|l->drums[3])>>(step&15))&1;
                }else if(!l->generated || (p.active[1]==AMB_COUNTERPOINT && cp.length && cp_line(k) && amb_play_mode(k)!=AMB_ARP)){
                    if(t==pos+1 && !msg && ambr.held_n[k])last[k]=ambr.held[k][0];
                    if(!(step%s)){
                        unsigned n=l->generated?cp_note(&p,k,step,mask):l->notes[slot];
                        hit=n && (s<4 || n!=last[k]);last[k]=n;
                    }else hit=0;
                    if(last[k])bits|=bit<<4;
                }else if(amb_play_mode(k)==AMB_ARP)hit=amb_controls.arp[k].layer_time?hit:!(step%s);
                else{
                    uint8_t notes[2];unsigned gate;
                    unsigned aligned=amb_align_cue(l,k,step,mask,&cue[k]);
                    hit=amb_generated_notes(k,step,aligned,notes,&gate);
                    if(hit)last[k]=step+(gate/(FS*15/amb.global[G_BPM]));
                    if(last[k]>step)bits|=bit<<4;
                }
                if(hit && amb_keep_onset(k,step))bits|=bit;
            }
        }
        for(unsigned k=0;k<4;k++){
            unsigned y=114+8*k;
            if(bits&(16u<<k))cv_rect(x,y,w,1,ink[k]);
            if(bits&(1u<<k))cv_rect(x,y-2,3,5,ink[k]);
        }
    }
    if(msg){
        int width=text_w(&AF_TONO_LABEL,msg),x=126-width/2;
        cv_rect(x-5,118,width+10,16,SCOPE_BG);
        amb_text(x,122,msg,SCOPE_INK,22);
    }else{
        int x=30+pos*192/size;
        cv_rect(x,110,1,33,SCOPE_INK);cv_rect(x-1,110,3,2,SCOPE_INK);
    }
}
