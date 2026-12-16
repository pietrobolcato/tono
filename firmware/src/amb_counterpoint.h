/* SPDX-License-Identifier: GPL-3.0-only
 * One theme, shared by four lines. The audio clock owns the cell and changes
 * it at the next journey. The LCD only reads the current four-bar plan. */
enum { CP_LATE, CP_TWIN, CP_ROUND, CP_SUSPEND, CP_HOCKET, CP_CLOCK };
static struct cp_session {
    unsigned seed, epoch, type, pool, source, last[4];
    int bass, scale[12], count, entry, line, dual, air;
    uint8_t speed[4], key, stage;
    int8_t tune[6], pulse[6];
    uint8_t length, first, second, written;
    uint32_t entered;
    uint8_t anchor[4],seat[4],role[4],pace[4];
    uint8_t mixed;
} cp __attribute__((section(".pool")));
static unsigned cp_roll(unsigned slot){
    return amb_hash(cp.seed+slot*32573u);
}
static int cp_pitch(int d){
    int o=(d+7*8)/7-8;
    return cp.bass+o*12+cp.scale[(d-o*7)*cp.count/7];
}
static void cp_cell(unsigned cycle){
    cp.epoch=cycle;
    /* A call has a small range and one characteristic wider leap.
       Its last two degrees relax towards a third, root or fifth. */
    /* The current motif remains intact when K4 moves. The next cell
     * draws a different contour from the same set of intervals. */
    unsigned v=cp_roll(19+cycle*601+(amb.policy.variation-53u)*71u);
    int dir=(v&1)?1:-1;
    int previous=cp.tune[cp.length?cp.length-1:0];
    int origin=(const int8_t[]){0,2,4,1,4,2,0,6}[(v>>1)&7];
    if(cycle && cycle%3)origin=previous; /* retain a landmark across adjacent themes */
    int steps=4+(v>>6)%3;
    cp.length=steps;
    cp.tune[0]=origin;
    for(int i=1;i<steps;i++){
        unsigned pick=cp_roll(cycle*601+51+i);
        if(i==2 || (pick&3)==2)dir=-dir;
        int stride=i==2?2+((v>>5)&1):1+((pick>>5)&1);
        if(cp.tune[i-1]+dir*stride>7 || cp.tune[i-1]+dir*stride< -2)dir=-dir;
        int n=cp.tune[i-1]+dir*stride;
        if(i==steps-1)n=n<=1?0:n<=3?2:n<=5?4:7;
        if(n==cp.tune[i-1])n+=dir;
        cp.tune[i]=clamp(n,-2,7);
    }
    cp.pulse[0]=0;
    for(int i=1;i<steps;i++){
        int gap=1+cp_roll(cycle*601+82+i)%3;
        cp.pulse[i]=clamp(cp.pulse[i-1]+gap,0,15-cp.entry-(steps-i));
    }
    if(cp.air>=2 && cp.length>4 && cp.pulse[cp.length-1]+cp.entry>12)cp.length--;
    cp.first=cp_roll(250+cycle*601)%3;
    cp.second=cp_roll(251+cycle*601)%4;
}
static int cp_line(unsigned k);
static unsigned cp_rank(unsigned k)
{
    const amb_layer_t *l=amb.layer+k;
    if(!cp_line(k) || amb_arp_active(l) || (!l->generated && amb_controls.manual_arp[k].enabled))return 5;
    return l->role==3?0:l->role==1?1:l->role==0?2:3;
}
static unsigned cp_speed(unsigned k,unsigned speed)
{
    /* An Auto layer's grid can be much faster than its audible notes.
     * Let soft foundations ring and give plucked parts room to release. */
    unsigned role=amb.layer[k].role;
    if(travel.ready && !travel.paused && amb_walk_value(0) && amb_change()==3 &&
       journey.energy>=2 && (role==2 || role==7) && speed>1)return 1;
    if(cp.mixed && speed<2 && role!=3 && role!=7)return 2;
    return speed;
}
static void cp_begin(void){
    memset(&cp,0,sizeof cp);
    cp.key=amb.key;
    cp.source=cp.seed=amb.policy.seed;
    cp.pool=amb_pool();
    cp.count=amb_scale(cp.pool,cp.scale);
    cp.bass=24+amb.key;if(cp.bass<26)cp.bass+=12;
    /* Stable order for like instruments. Pitch roles only affect the
     * writing, never the layer number, signal path or pattern speed. */
    for(unsigned k=0;k<4;k++){
        cp.role[k]=amb.layer[k].role;
        cp.mixed|=cp.role[k]!=cp.role[0];
        for(unsigned j=0;j<4;j++)
            cp.seat[k]+=cp_rank(j)*4+j<cp_rank(k)*4+k;
    }
    int maxatk=0,fast=0,spread=0;
    for(unsigned k=0;k<4;k++){
        const amb_layer_t*l=&amb.layer[k];
        cp.last[k]=~0u;
        cp.speed[k]=l->speed;
        cp.pace[cp.seat[k]]=cp_speed(k,l->speed);
        fast+=cp.pace[cp.seat[k]]<2 && cp_line(k);
        if(l->base[P_ATK]>maxatk)maxatk=l->base[P_ATK];
        spread+=l->base[P_GLIDE];
        cp.seed=amb_hash(cp.seed+103u*l->base[P_ATK]+13u*l->base[P_GLIDE]+173u*l->base[P_E4]+k*97u);
    }
    const amb_layer_t *p=amb.layer;
    cp.dual=p[1].base[P_E4]<84;
    cp.line=(p[3].base[P_REL]>88 || maxatk>55)?1:0;
    cp.air=clamp((int)p[3].base[P_REV]/30,0,3);
    cp.type=fast?CP_CLOCK:cp.line && maxatk<=55?CP_LATE:
        spread>=215 || maxatk>54?CP_SUSPEND:
        p[2].base[P_ATK]<13 || p[3].base[P_ATK]<18?CP_HOCKET:
        through_abs(p[3].base[P_ATK]-p[2].base[P_ATK])<10?CP_TWIN:CP_ROUND;
    cp.entry=cp.type==CP_LATE?(p[1].base[P_GLIDE]<40?8:3+(int)(cp_roll(2)%3)):
        cp.type==CP_ROUND?4:cp.type==CP_SUSPEND?5:0;
    cp_cell(0);
}
/* Resolve one degree against the underlying triad; prefer small motions. */
static int cp_close(int d,int root){
    int interval=(d-root+28)%7;
    return d+((const int8_t[]){0,-1,0,1,0,-1,1})[interval];
}
static int cp_motion(int beat,int st,int change){
    int lo=(const int8_t[]){4,6,5}[cp.first];
    int away=(const int8_t[]){3,5,2,6}[cp.second];
    if(st==RP_HOME || st==RP_RETURN){
        if(st==RP_RETURN && beat>=14)return 0;
        if(cp.type==CP_SUSPEND || cp.type==CP_ROUND)return 0;
        if(cp.type==CP_TWIN)return beat<4?0:beat<12?lo:away;
        int pivot=cp.entry>=8?13:8+cp_roll(77+cp.epoch)%5;
        return beat<pivot?0:lo;
    }
    if(st==RP_CALL){
        int entrance=4+(cp_roll(131+cp.epoch)%5);
        return beat<entrance?0:beat<14?away:lo;
    }
    if(st==RP_ANSWER)return beat<9?away:change?3:0;
    if(st==RP_LIFT){
        if(cp.epoch%3==1)return beat<6?3:beat<13?0:4;
        if(cp.epoch%3==2)return beat<9?lo:beat<12?2:0;
        return beat<4?5:beat<11?2:beat<14?3:4;
    }
    return beat<8?lo:4;
}
static int cp_mel(int beat,int stage,int change,int offset){
    int t=beat-offset;
    int n=0;
    while(n+1<cp.length && t>=cp.pulse[n+1])n++;
    int d=cp.tune[n];
    if(stage==RP_CALL && n>=cp.length-2)d+=n==cp.length-2?2:-1;
    if(stage==RP_LIFT && t>=8){
        int j=(t-8)/2;
        d=cp.tune[(j+cp.length-1)%cp.length]+((cp.epoch&1)?-1:1);
        if(d>6)d=6;
    }
    if(change && n==cp.length-2)d+=change&1?1:-1;
    return d;
}
/* One shared clock for the anchor, inner counterline and delayed motif.
   Clock lanes take a separate subdivision without speeding the bass up. */
static int cp_event(int k,unsigned step){
    int stage=cp.stage,t=step%64,beat=t/4;
    int change=(step/16-reprise.bar)/4;
    int root=cp_motion(beat,stage,change);
    int delta=root>4?root-7:root;
    if(cp.type==CP_SUSPEND && (stage==RP_ANSWER || stage==RP_HOME) && k==0)delta=0;
    int upper=cp.bass<33?28:21;
    if(cp_pitch(delta)<26)delta+=7;
    if(k==0)return cp_pitch(delta);
    if(k==1){
        int register2=cp.dual?7:14;
        if(cp.type==CP_SUSPEND) return cp_pitch(register2+(beat<7?0:beat<12?1:2)+(stage==RP_SPACE?2:0));
        if(cp.dual && (stage==RP_LIFT || stage==RP_CALL) && beat>=8 && beat<12)
            return cp_pitch(register2+delta+4);
        if(!cp.dual)return cp_pitch(register2+cp_close(beat<5?4:beat<10?2:4,root));
        if(cp.type==CP_ROUND && stage!=RP_LIFT)return cp_pitch(register2+4);
        return cp_pitch(register2+delta);
    }
    if(cp.pace[k]<2){
        int n=t>>cp.pace[k],phrase=n%16,j=n%cp.length;
        unsigned accent=cp_roll(111+n%16);
        if(stage==RP_SPACE && ((n%4)!=0 || k==3))return 0;
        if(n%8==7 || (!(accent%5) && n%4>0 && k==3))return 0;
        int cell=cp.tune[j]+(stage==RP_ANSWER && k==2?2:0);
        if(stage==RP_CALL && phrase>=12)cell-=2;
        if(stage==RP_LIFT && n%4==3)cell+=2;
        if(!(n%4) || k==2)cell=cp_close(cell,root);
        if(k==3 && n%8==5)cell-=2;
        return cp_pitch((k==2?14:21)+(cp.bass<33?7:0)+cell);
    }
    int answer=stage==RP_ANSWER;
    int lead=answer?2:3;
    if(cp.type==CP_CLOCK && cp.pace[2]<2 && cp.pace[3]>=2)lead=3;
    int enter=stage==RP_HOME?cp.entry:stage==RP_RETURN?cp.entry:stage==RP_CALL?2:0;
    int phrase=cp_mel(beat,stage,change,enter);
    int low=upper-7;
    if(stage==RP_SPACE){
        /* Keep a single suspended upper note through a change of bass. */
        if(k==3 && beat>=7)return 0;
        return cp_pitch(k==2?low+cp_close(2,4):upper+cp_close(4,root));
    }
    if(k==lead){
        if(beat<enter){
            if(!stage && !change && !cp.epoch)return 0;
            return cp_pitch(upper+cp_close(0,root));
        }
        int reg=k==2?low:upper;
        if(beat>=14 && stage!=RP_HOME)phrase=cp_close(phrase,root);
        if(stage==RP_RETURN && beat>=14)phrase=cp.tune[cp.length-1];
        if(cp.type==CP_HOCKET && stage!=RP_RETURN && (beat==5 || beat==6 || beat==13))return 0;
        if(cp.type==CP_SUSPEND && stage!=RP_LIFT)phrase=cp_mel((beat/3)*3,stage,0,enter);
        return cp_pitch(reg+phrase);
    }
    if(stage==RP_LIFT || (cp.type==CP_TWIN && stage!=RP_ANSWER && beat>=4)){
        if(beat>=15)phrase=cp_close(phrase+(phrase>=3?-2:2),root);
        return cp_pitch(low+phrase);
    }
    if(cp.type==CP_ROUND || cp.type==CP_HOCKET){
        int offset=lead==3?0:3;
        int j=cp_mel(beat-offset,RP_HOME,0,0);
        if(cp.type==CP_HOCKET && (beat==3 || beat==4 || beat==11))return 0;
        return cp_pitch((k==2?low:upper)+cp_close(j-(beat>=8?2:0),root));
    }
    if(k==3)return cp_pitch(upper+cp_close(beat<4?4:beat<11?2:0,root));
    int inner=stage==RP_CALL? (beat<4?4:beat<7?2:beat<12?1:4):
        cp.type==CP_LATE && cp.entry>=8 ? (beat<4?4:beat<7?2:beat<10?0:beat<14?2:1):
        cp.type==CP_SUSPEND?(beat<5?0:4):(beat<2?1:2);
    if(beat>=14 && stage!=RP_HOME)inner=cp_close(inner,root);
    return cp_pitch(low+inner);
}
/* Never run the planner speculatively from a redraw. Rebuild when the
 * source changes, not when a guest briefly replaces a sound. */
static void cp_tick(unsigned step)
{
    if(amb.policy.active[1]!=AMB_COUNTERPOINT){
        if(travel.ready && journey.depart && step-journey.depart<48 && !recall_bar)return;
        journey.depart=0;cp.length=0;return;
    }
    journey.depart=0;
    int reset=!step || !cp.length || cp.source!=amb.policy.seed || cp.key!=amb.key || cp.pool!=amb_pool();
    for(unsigned k=0;k<4;k++)reset|=cp.speed[k]!=amb.layer[k].speed || cp.role[k]!=amb.layer[k].role;
    if(reset)cp_begin();
    int memory=travel.ready;
    cp.stage=memory?reprise.stage:RP_HOME;
    unsigned cycle=memory?travel.chapter/6:step/384;
    if(cp.epoch!=cycle)cp_cell(cycle);
}
static int cp_line(unsigned k)
{
    const amb_layer_t *l=amb.layer+k;
    return l->role!=4 && l->role!=5 && l->role!=AMB_SAMPLE_ROLE && !amb_uta(l) && !amb_opera(l);
}
static int cp_eligible(unsigned k)
{
    return cp_line(k) && amb_play_mode(k)!=AMB_ARP && (amb.layer[k].generated || !amb_controls.manual_arp[k].enabled);
}
/* The explicit preset takes a new seed. Organic entries keep the
 * existing transport, memory archive, user clocks and timbral motion. */
static void cp_enter(unsigned mask)
{
    unsigned written=0;
    for(unsigned k=0;k<4;k++)if(mask&(1u<<k)){
        if(!amb.layer[k].generated){
            written|=1u<<k;
            amb_source_change(k,1);
        }
        garden_cancel(k);
    }
    cp_begin();
    if(song.playing && ambr.last_play){
        cp.entered=ambr.step;
        cp.written=written;
        for(unsigned k=0;k<4;k++){
            if(ambr.held_n[k])cp.anchor[k]=ambr.held[k][0];
            else if(fm1_ms-zen_event[k].ms<1500u)cp.anchor[k]=zen_event[k].note;
        }
    }
}
static void cp_start(unsigned seed)
{
    unsigned mask=0;
    for(unsigned k=0;k<4;k++)if(cp_eligible(k))mask|=1u<<k;
    amb.policy.seed=seed;
    amb_walk_clock(amb_walk_unit(),1);
    amb_auto_reset();memset(&travel,0,sizeof travel);
    reprise.stage=reprise.next=RP_HOME;reprise.bar=ambr.step/16;
    cp_enter(mask);
}
static void journey_scene(void)
{
    unsigned mask=0,written=0;
    for(unsigned k=0;k<4;k++){
        if(!cp_eligible(k) || !amb_chair_on(k) || amb_controls.reply[k] ||
           (amb_travel_guard()&(1u<<k)))continue;
        if(!amb.layer[k].generated){
            if(!(amb_controls.walk[5]&2) || !(journey.written&(1u<<k)) ||
               (amb_controls.melody[k]&3))continue;
            written|=1u<<k;
        }
        mask|=1u<<k;
    }
    unsigned d=amb_hash(journey.seed+travel.chapter*337u);
    unsigned f=(d>>8)%3;
    int cp_now=amb.policy.active[1]==AMB_COUNTERPOINT;
    /* Let an established groove run between composed passages. */
    int enter=(mask&(mask-1)) && (written || (!cp_now &&
        (amb_change()==3?journey.energy>=0:(d%5)<(journey.energy>1?2u:3u))));
    if(enter || cp_now)f=1;
    unsigned old=amb.policy.active[f];
    if(amb.policy.pending[f]!=255 || ambr.solo>=0)return;
    unsigned next=enter?AMB_COUNTERPOINT:reprise_pattern(f,old);
    if(cp_now && !enter){
        /* Write around the last sustained bass. Lead, inner voice and
         * pedal hand back to the ordinary sequencer a bar apart. */
        journey.depart=ambr.step;
        if(next==AMB_LOCKED || next==AMB_MARKOV || next==4)next=journey.energy>0?2:0;
    }
    /* Avoid a shared hole when call/answer meets a sparse clock. */
    if(f==1 && next==4 && amb.policy.active[0]!=5)next=AMB_DRIFT;
    amb_policy_choose(&amb.policy,f,next,0);
    if(enter)cp_enter(mask);
    if(next!=old)amb_auto_event(AUTO_RHYTHM+f,0,old,next);
}
static int cp_note(const amb_policy_t *policy,unsigned k,unsigned step,unsigned mask)
{
    const amb_layer_t *l=amb.layer+k;
    /* Keep the written rhythm until each player enters, a beat apart.
     * A stopped selection and an existing saved take start normally. */
    unsigned elapsed=step-cp.entered;
    int from=cp.anchor[k];
    if(cp.entered && elapsed<4*k && (cp.written&(1u<<k)))
        return l->speed>=2 && from?from:l->notes[(step>>l->speed)&15];
    if(cp.entered && elapsed<4*k)return 0;
    int n=cp_event(cp.seat[k],step);
    if(n && cp.mixed && l->role<2)while(n<(l->role?38:l->mode==AMB_CHANT?60:48))n+=12;
    if(n && l->role==3)while(n>48)n-=12;
    if(n && (l->role==2 || l->role==7))while(n<56)n+=12;
    /* Approach a distant pitch by degrees during a live handoff. Keep
     * quick figures in a nearby octave until the end of the opening. */
    if(cp.entered && from && n && elapsed<64){
        int gap=from-n;
        if(cp_speed(k,l->speed)<2){
            if(gap>10 && n<=78)n+=12;
            if(gap<-10 && n>=48)n-=12;
        }else{
            int reach=4+((int)elapsed-4*(int)k)*3/4;
            if(gap>reach || gap< -reach)n=amb_pool_nearest(from+(gap>0?-reach:reach));
        }
    }
    /* Tidal + Blend is the complete score. Other settings thin or accent
     * the upper answers. The two lower lines carry the harmony. */
    if(!garden_allow(policy,step,k))n=0;
    if(cp.seat[k]>=2 && policy->active[0]!=5 && step%16 && !(mask&(1u<<k)))n=0;
    return n>90?n-12:n;
}
static void cp_emit(unsigned k,unsigned step,unsigned speed,unsigned mask)
{
    speed=cp_speed(k,speed);
    unsigned stride=1u<<speed;
    if(step%stride || cp.last[k]==step)return;
    cp.last[k]=step;
    if(cp.entered && step-cp.entered<4*k && !(cp.written&(1u<<k)))return;
    int n=cp_note(&amb.policy,k,step,mask);
    if(!amb_keep_onset(k,step))n=0;
    unsigned ix=(step/stride)%16;
    ambr.recent_valid[k]=ambr.playhead_valid[k]=1;
    ambr.playhead[k]=ix;ambr.recent[k][ix]=n;
    if(!n){amb_release(k);return;}
    int fast=speed<2;
    unsigned unit=FS*60u*stride/(4u*amb.global[G_BPM]);
    unsigned gate=fast?unit*3/4:unit+CTL*2;
    if(!fast && amb_carry_note(k,n,gate))return;
    /* Dense acoustic arrangements can still have eight active releases.
     * Leave a weak-beat rest in a secondary line before stealing a tail. */
    if(cp.seat[k]>=2 && (step&7) && voice_budget_used(&trk[k])>=voice_cap())return;
    unsigned seat=cp.seat[k];
    int vel=seat==0?99:seat==1?92:fast?66:cp.stage==RP_ANSWER?(seat==2?93:72):seat==3?84:87;
    if(cp.mixed && amb.layer[k].role==2)vel=vel*3/4;
    vel+=(int)(cp_roll(311+step+13*k)%11)-5;
    if(fast && !(step%4))vel+=12;
    if(cp.stage==RP_SPACE)vel-=11;
    ambr.recent_vel[k][ix]=vel;
    amb_release(k);amb_note(k,n,vel,gate);
}
