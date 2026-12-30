/* SPDX-License-Identifier: GPL-3.0-only */
/* Travel control encodings are shared by both generations of song saves. */
enum { WALK_OFF, WALK_BARS, WALK_SECONDS, WALK_SECONDS_OFF, WALK_MINUTES, WALK_HOURS };
/* All four legacy style bytes use the same engine. The stored IDs stay readable. */
static const char *const amb_paces[]={"Slow","Steady","Moving","Fast","Custom"};
static const char *const amb_changes[]={"Subtle","Gentle","Wide","Endless"};
/* The retired pattern clock used 00, 01 and 11 in bits 4 and 2.
 * 10 was never emitted. Keep all other preferences and the record size. */
enum { JFX_MASK=16|4, JFX_ON=16 };
enum { J_MEMORY=64, J_LEGACY=J_MEMORY+11, J_DEFAULT=J_MEMORY+17 };
static unsigned amb_memory_amount(void){return (amb.policy.memory&31)*5;}
static const char *const amb_walk_clocks[]={"Off","Bars","Seconds","Seconds","Minutes","Hours"};
/* Bits 5 and 7 were clear in all Journey saves. The earlier 0xa0
 * marker is migrated in amb_install before a performance starts. */
static unsigned coh_level(void){return ((amb.policy.memory>>5)&1) | (amb.policy.memory>>6&2);}
static const char *const coh_names[]={"Off","Low","Mid","High"};
static const char *const amb_walk_labels[]={"UNIT","MIN","MAX","COHERENCE"};
static uint8_t *amb_walk_config(void){return amb_controls.walk;}
/* Keep legacy encodings for active Bars/Seconds and inactive Bars/Seconds. */
static unsigned amb_walk_unit(void)
{
    unsigned v=amb_walk_config()[0];
    if(v==WALK_SECONDS_OFF)return WALK_SECONDS;
    if(v>=6 && v<=7)return v-2;
    return v==WALK_SECONDS || v==WALK_MINUTES || v==WALK_HOURS?v:WALK_BARS;
}
static unsigned amb_walk_value(unsigned k)
{
    static const uint8_t defaults[]={0,4,4,16};
    unsigned v=amb_walk_config()[k];
    if(!k)return v==WALK_BARS || v==WALK_SECONDS || v==WALK_MINUTES || v==WALK_HOURS?v:WALK_OFF;
    if((k==1 || k==2) && amb_walk_unit()==WALK_BARS && v>120 && v<=218)return 120+(v-120)*4;
    return v && v<=(k==3?80u:120u)?v:defaults[k];
}
static unsigned amb_clock_turn(unsigned unit,int delta,unsigned minimum)
{
    // The legacy disabled-seconds code is not a selectable unit.
    int index=(int)unit-(unit>WALK_SECONDS);
    index=clamp(index+delta,(int)minimum,4);
    return (unsigned)(index+(index>WALK_SECONDS));
}
static uint32_t amb_clock_interval(unsigned unit)
{
    return unit==WALK_BARS?16u:unit==WALK_HOURS?3600000u:unit==WALK_MINUTES?60000u:1000u;
}
static struct {
    uint32_t due, serial, started;
    uint8_t armed;
} auto_walk;
static void amb_auto_reset(void){auto_walk.armed=0;}
static void amb_stop_automatic_changes(void);
static uint8_t amb_paused_rhythm_bar;
static void amb_walk_clock(unsigned unit,int enabled)
{
    unsigned v=enabled?unit:unit==WALK_BARS?WALK_OFF:unit==WALK_SECONDS?WALK_SECONDS_OFF:unit+2u;
    if(amb_walk_config()[0]==v)return;
    if(unit!=WALK_BARS)for(unsigned k=1;k<=2;k++)if(amb_walk_config()[k]>120)amb_walk_config()[k]=120;
    amb_walk_config()[0]=(uint8_t)v;
    if(!enabled)amb_stop_automatic_changes();
    amb_auto_reset();ambr.dirty=1;
}
static unsigned amb_change(void)
{
    unsigned n=amb_walk_value(3);
    return n<=1?0:n<=2?1:n<=4?2:3;
}
static unsigned amb_pace(void)
{
    if(amb_walk_unit()==WALK_BARS)for(unsigned i=0;i<4;i++)
        if(amb_walk_value(1)==(16u>>i) && amb_walk_value(2)==(32u>>i))return i;
    return 4;
}
static void amb_journey_adjust(unsigned k,int delta)
{
    uint8_t *cfg=amb_walk_config();
    if(k==3)amb_walk_clock(amb_walk_unit(),delta>0);
    else if(k==2){
        unsigned v=amb.policy.memory;
        amb.policy.memory=(v&~31u)|clamp((int)(v&31)+delta,0,20);
    }else if(k==1)cfg[3]=1<<clamp((int)amb_change()+delta,0,3);
    else{
        int i=amb_pace();
        if(i==4)i=1;
        i=clamp(i+delta,0,3);
        amb_walk_clock(WALK_BARS,!!amb_walk_value(0));
        cfg[1]=16>>i;cfg[2]=32>>i;amb_auto_reset();
    }
    ambr.dirty=1;
}
static void amb_walk_adjust(unsigned k,int delta)
{
    if(!k){
        amb_walk_clock(amb_clock_turn(amb_walk_unit(),delta,WALK_BARS),amb_walk_value(0)!=WALK_OFF);
        return;
    }
    uint8_t *cfg=amb_walk_config();
    if(k>=3){
        unsigned v=clamp((int)coh_level()+delta,0,3);
        amb.policy.memory=(amb.policy.memory&~0xa0u)|((v&1)<<5)|((v&2)<<6);
        ambr.dirty=1;return;
    }
    {
        /* Bytes 121..218 encode 124..512 bars, preserving old songs. */
        unsigned current=cfg[k]?cfg[k]:amb_walk_value(k);
        cfg[k]=(uint8_t)clamp((int)current+delta,1,amb_walk_unit()==WALK_BARS?218:120);
        if(k==1 && amb_walk_value(k)>amb_walk_value(2))cfg[2]=cfg[k];
        if(k==2 && amb_walk_value(k)<amb_walk_value(1))cfg[1]=cfg[k];
    }
    amb_auto_reset();ambr.dirty=1;
}
