/* SPDX-License-Identifier: GPL-3.0-only
 * Journey has its own slow oscillator. Never borrow an LFO slot, edit
 * an insert, or write a passing modulation back to the song. */
enum { JFX_CLEAR, JFX_PULSE, JFX_ECHO, JFX_SHADE, JFX_BLOOM, JFX_AIR };
typedef struct {
    uint32_t phase;
    int16_t send,room,pulse,shade,pan,shelf; /* smoothed Q7 contributions */
    int8_t cutoff,tilt,position,rate;
    uint8_t active;
} journey_fx_layer_t;
static struct {
    journey_fx_layer_t layer[4];
    uint8_t active, clock, gesture;
} journey_fx __attribute__((section(".pool")));
static void journey_fx_reset(void){memset(&journey_fx,0,sizeof journey_fx);}

/* The retired pattern clock used 00, 01 and 11 in bits 4 and 2.
 * 10 was never emitted. Keep all other preferences and the record size. */
enum { JFX_MASK=16|4, JFX_ON=16 };
static int amb_fx_enabled(void){return (amb_controls.walk[5]&JFX_MASK)==JFX_ON;}
static void amb_fx_switch(int on)
{
    if(amb_fx_enabled()!=on)
        amb_controls.walk[5]=(amb_controls.walk[5]&~JFX_MASK)|(on?JFX_ON:0);
}
static int journey_fx_running(void)
{
    return amb_fx_enabled() && song.playing && amb_walk_value(0) && travel.ready &&
        ambr.solo<0 && !amb_pending_ready && !recall_bar && !ambr.piece_transition;
}
static unsigned journey_fx_gesture(void)
{
    if(!journey_fx_running())return JFX_CLEAR;
    switch(reprise.stage){
    case RP_RETURN:return JFX_CLEAR; /* leave space for the remembered line */
    case RP_SPACE:return JFX_BLOOM;
    case RP_ANSWER:return amb.global[G_DMIX] && amb.global[G_DFDBK]<83?JFX_ECHO:JFX_AIR;
    case RP_LIFT:return journey.energy< -1?JFX_AIR:JFX_PULSE;
    case RP_CALL:return travel.colour<0 || (travel.colour==0 && journey.light<0)?JFX_SHADE:JFX_AIR;
    default:{
        /* Let the opening suggest the effect. Count the parts the
         * player can hear, never a factory ID or a preset name. */
        unsigned beds=0,strikes=0;
        for(unsigned k=0;k<4;k++){
            const amb_layer_t *l=&amb.layer[k];
            if(!l->level || l->base[P_MUTE] || (ensemble_stop_mask&(1u<<k)))continue;
            beds+=l->role<2;
            strikes+=l->role==2 || l->role==7;
        }
        return beds>strikes?JFX_PULSE:strikes>=2?JFX_BLOOM:JFX_AIR;
    }
    }
}
static int journey_fx_slew(int value,int goal,int release)
{
    int d=goal*128-value;
    return value+d/(release?28:96)+(d>0)-(d<0);
}
/* Rate is logarithmic. A fixed low pan can stay in the room while
 * a fast sweep or gated level belongs to the departing voice. Ignore
 * switch, pitch-selection, sequence and engine-specific destinations. */
static int journey_lfo_weight(unsigned r,int depth,int rate,int wave)
{
    if(!depth || (r>=4 && r<12))return 0;
    if(r>=ROUTE_PARAM){
        if(r<ROUTE_MACRO){
            unsigned id=amb_route_param[r-ROUTE_PARAM];
            if(id==P_FTYPE || id==P_DTYPE || id==P_APWAVE || r>=ROUTE_PARAM+24)
                return 0;
        }else if((r>=ROUTE_MODE && r<ROUTE_GRAIN) || r==ROUTE_HOME_DENSITY ||
            r==ROUTE_FX_TYPE || r==ROUTE_FX_SLOPE || r==ROUTE_SYN_SLOPE ||
            r==ROUTE_TREM_SHAPE || r>=ROUTE_DELAY_TYPE)return 0;
    }
    int speed=amb_bar_rate(rate)?0:rate<0?42-3*rate:
        rate>=AMB_RANDOM_HZ?(int)(amb_rate_min(rate)+amb_rate_max(rate))/2:rate;
    int score=depth+clamp(speed-38,0,64)+(wave==3?12:0);
    return r==2?score/3:score+(r==1?22:0);
}
/* Look at the written effect and the return it feeds, never at a
 * momentary LFO peak. This avoids the envelope chasing its own output.
 * Shared echo and reverb tails keep ringing when a send recedes. */
static __attribute__((noinline)) int journey_expression(unsigned k,int amount)
{
    const amb_layer_t *l=amb.layer+k;
    const amb_lfo_settings_t *b=&amb_controls.second[k];
    const amb_trem_t *t=&amb_controls.trem[k];
    const int8_t *g=amb.grain[k];
    const int16_t *p=l->base;
    int score[EX_COUNT]={0};
    unsigned hold=expression[k].touched|expression[k].lfo_edit;
    if(amount){
        score[0]=journey_lfo_weight(l->lfo_dest,l->lfo_depth,p[P_LRATE],p[P_LWAVE]);
        score[1]=journey_lfo_weight(b->dest,b->depth,b->rate,b->wave);
        score[EX_GRAIN]=g[0]*(90+(g[2]?48:0)+g[3]/2)/100;
        score[EX_TREM]=t->depth*(110+t->rate/2+12*(t->shape>=2))/100;
        score[EX_DELAY]=p[P_DLY]*amb.global[G_DMIX]*(64+amb.global[G_DFDBK])/12800;
        score[EX_ROOM]=p[P_REV]*(64+amb.global[G_RSIZE])/192;
        score[EX_CHORUS]=p[P_CHOR]*(56+amb.global[G_CDEPTH])/144;
        score[EX_PAN]=p[P_APDEP]*(40+p[P_APRATE])/180;
        score[EX_DRIVE]=p[P_DTYPE]==DT_SOFT_KNEE?0:p[P_DIST];
        if(amb_controls.filter[k]>>4)score[EX_FILTER]=30+4*(amb_controls.fx_shape[k]&15);
        score[EX_EQ]=48;
    }
    int active=0;
    for(int i=0;i<EX_COUNT;i++){
        int target=score[i]>0 && !(hold&(1u<<i))?
            clamp((score[i]-20)*amount/80,5,amount):0;
        int16_t *a=&expression[k].soften[i];
        if(*a || target)*a=journey_fx_slew(*a,target,!target);
        active|=*a;
    }
    return active;
}
/* One seat every four control blocks. At 44.1 kHz each envelope gets
 * 86 updates/sec, independent of the number of user LFO routes. */
static __attribute__((noinline)) void journey_fx_tick(unsigned k)
{
    journey_fx_layer_t *f=&journey_fx.layer[k];
    const amb_layer_t *l=&amb.layer[k];
    unsigned kind=journey_fx_gesture(),bit=1u<<k;
    int protected=l->role==3 || l->role==4 || l->role==6 || !l->level || l->base[P_MUTE] ||
        amb_uta(l) || amb_opera(l) || ((amb_travel_guard()|ensemble_stop_mask)&bit);
    if(protected || ambr.handoff[k])kind=JFX_CLEAR;
    int rise=journey.energy,light=travel.colour;
    int strength=clamp(34+12*(int)amb_change()+rise*4+amb.evolve[3]/5,20,94);
    /* The shadow of a chord can pulse, a reply can carry more echo.
     * Avoid making all four voices swell in unison. */
    int bed=l->role<2 || l->role==5;
    int focus=k==((journey.seed+travel.chapter)&3) || reprise.player==k+1;
    int pulse=0,send=0,room=0,shade=0,pan=0;
    switch(kind){
    case JFX_PULSE:
        pulse=bed?strength:strength/2;
        if(reprise.stage==RP_HOME)pulse=pulse*3/4;
        if(!focus && (k&1))pulse=pulse*2/3;
        room=-pulse/2;send=-pulse/3;
        break;
    case JFX_ECHO:
        send=bed&&!focus?strength/2:strength;
        if(l->density>75)send=send*2/3;
        room=-send/4;pan=send/2;
        break;
    case JFX_SHADE:
        shade=clamp(strength/2-light/3,20,62);
        room=shade/3;
        break;
    case JFX_AIR:
        pan=clamp(strength/2+light/4,12,48);
        room=pan;shade=-pan/2;
        break;
    case JFX_BLOOM:
        room=clamp(strength-6*rise,25,90);
        pan=room/3;shade=room/4;
        break;
    }
    int release=kind==JFX_CLEAR;
    /* A recalled motif can be played by a different instrument. Only
     * the same sound gets its full treatment back. During a crossfade
     * the old tail has its own controls, so prepare the new one now. */
    int away=!protected && journey_fx_running() && amb_change()==3 && l->generated &&
        !travel.paused && expression[k].source && expression[k].source!=amb_expression_sound(l);
    int active=journey_expression(k,away?clamp(98-4*rise-(focus?0:8),72,112):0);
    unsigned hold=expression[k].touched;
    if(hold&(1u<<EX_TREM))pulse=0;
    if(hold&(1u<<EX_ROOM))room=0;
    if(hold&(1u<<EX_DELAY))send=0;
    if(hold&(1u<<EX_PAN))pan=0;
    if(hold&(1u<<EX_FILTER))shade=0;
    f->send=journey_fx_slew(f->send,send,release);
    f->room=journey_fx_slew(f->room,room,release);
    f->shade=journey_fx_slew(f->shade,shade,release);
    f->pulse=journey_fx_slew(f->pulse,pulse,release);
    f->pan=journey_fx_slew(f->pan,pan,release);
    /* Let a single part carry the top-end colour at a time. A tiny
     * tilt on every track otherwise wakes four full-band EQs at once.
     * Ease the old one out as the focus changes. */
    int lead=k==((journey.seed+travel.chapter)&3);
    f->shelf=journey_fx_slew(f->shelf,lead && !(hold&(1u<<EX_EQ))?shade:0,release || !lead);
    f->active=!!(active|f->send|f->room|f->shade|f->pulse|f->pan|f->shelf);
    journey_fx.active=(journey_fx.active&~bit)|(f->active?bit:0);
    if(!f->active){f->tilt=0;return;}
    if(!release)journey_fx.gesture=kind;
    /* Nearest native tremolo rate to two pulses per beat. Round down
     * to one for calmer passages and keep the phase continuous. */
    if(pulse){
        uint32_t inc=(uint32_t)amb.global[G_BPM]*((rise<0?1u:2u)*51943u);
        unsigned r=0;
        for(unsigned i=64;i;i>>=1)if(LFO_INC[r+i]<inc)r+=i;
        if(r<127 && inc*2>LFO_INC[r]+LFO_INC[r+1])r++;
        f->rate=(int)r-64;
    }
    f->phase+=16u*LFO_INC[clamp(17+2*k+rise*2+(kind==JFX_ECHO?9:0),0,60)];
    int wave=osc_sine(f->phase+(k<<30));
    f->position=(f->pan/128)*wave/32768;
    f->cutoff=-(f->shade/128)*(48+wave/2048)/64;
    f->tilt=-f->shelf/(128*7);
}
static __attribute__((noinline)) void journey_fx_apply(unsigned k,track_t *t)
{
    const journey_fx_layer_t *f=&journey_fx.layer[k];
    const amb_layer_t *l=&amb.layer[k];
    amb_trem_t *v=&amb_trem_audio[k];
    if(f->pulse>=128 && !v->depth &&
       !(l->lfo_depth && (unsigned)(l->lfo_dest-ROUTE_TREM_RATE)<=3) &&
       !(amb_controls.second[k].depth && (unsigned)(amb_controls.second[k].dest-ROUTE_TREM_RATE)<=3)){
        v->rate=f->rate;v->depth=f->pulse/128;v->phase=10;v->shape=1;
    }
    if(l->base[P_FTYPE]==FT_LP && f->cutoff)
        t->p[P_FCUT]=clamp(t->p[P_FCUT]+f->cutoff,(t->p[P_FCUT]*3+4)/5,127);
    t->p[P_PAN]=clamp(t->p[P_PAN]+f->position,-64,63);
    t->p[P_DLY]=amb_macro_span(t->p[P_DLY],f->send/192,127);
    t->p[P_REV]=amb_macro_span(t->p[P_REV],f->room/192,127);
}
/* Apply after routed controls. Every entry is rebuilt from its
 * original value in amb_prepare, including controls on both LFOs. */
static __attribute__((noinline)) void journey_expression_apply(unsigned k,track_t *t)
{
    static const uint8_t param[]={P_DLY,P_REV,P_CHOR,P_APDEP,P_DIST};
    amb_grain_controls[k][0]=amb_expression_depth(k,EX_GRAIN,amb_grain_controls[k][0]);
    amb_trem_audio[k].depth=amb_expression_depth(k,EX_TREM,amb_trem_audio[k].depth);
    for(unsigned i=0;i<NELEM(param);i++){
        int id=param[i];
        t->p[id]=amb_expression_depth(k,EX_DELAY+i,t->p[id]);
    }
}
