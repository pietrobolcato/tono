/* SPDX-License-Identifier: GPL-3.0-only
 * Breath and mouth gestures from the Veiled Mezzo / Open Aria listening study.
 * One gesture per singer, evaluated at control rate. The glottis and the four
 * resonators use the same full-rate Q30 path as the original audition. */
typedef struct {
    uint32_t clock, onset, duration, next_duration;
    uint16_t event;
    uint8_t started, level;
    uint16_t breath, mouth; /* Q15 */
    int32_t pitch_delta; /* fractional phase increment, Q26 */
} opera_t;
static opera_t opera[NTRK] __attribute__((section(".pool")));

static int opera_mul(int a,int b){return (a*b)>>15;}
static int opera_smooth(int x)
{
    if(x<=0)return 0;
    if(x>=32768)return 32768;
    return (int)(((int64_t)opera_mul(x,x)*(98304-2*x))>>15);
}
/* Unsigned fractional turns keep modulation phase accurate in long sets. */
#define OPERA_PHASE(hz) ((uint32_t)((hz)*(4294967296.0/FS)+0.5))
static void opera_note(track_t *t)
{
    opera_t *o=&opera[t-trk];
    if(!o->started){
        o->clock=FS/5;
        o->started=1;
    }else o->event++;
    o->onset=o->clock;
    /* An unscheduled key gets the full held-vowel arc. For a scored short
     * phrase the apex arrives before its gate closes. */
    uint32_t gate=o->next_duration;
    if(!gate || gate>FS*6)gate=FS*57/10;
    o->duration=gate*(uint32_t)(32+clamp(t->p[P_E1],0,127))/96;
    if(o->duration<CTL)o->duration=CTL;
    o->next_duration=0;
}

static void opera_gesture(track_t *t)
{
    opera_t *o=&opera[t-trk];
    if(!o->started)return;
    unsigned high=t->preset==FMT_ARIA;
    uint32_t clock=o->clock,age=clock-o->onset;
    int life=age>=o->duration?32768:(int)(((uint64_t)age<<15)/o->duration);
    int rise=opera_smooth(life*100/55);
    int fall=opera_smooth((life-18022)*100/45);
    int swell=opera_mul(rise,32768-opera_mul(27525,fall));
    int wave=sine_i(clock*OPERA_PHASE(.32/6.28318530718)-546852220u);
    int phrase=clock<6*FS && !o->event?32768:18350+opera_mul(14418,(wave<0?-wave:wave));
    int breath=opera_mul(swell,phrase);
    o->breath=(uint16_t)breath;
    o->mouth=(uint16_t)(high?23593+opera_mul(8192,swell):
        3932+opera_mul(26870,rise)-opera_mul(9830,opera_smooth((life-24904)*100/24)));
    int delay=o->duration>3*FS?25578:8820;
    int d=o->duration>2*FS?43218:19404;
    int vib=age>=(unsigned)(delay+d)?32768:age<=(unsigned)delay?0:opera_smooth(((int)age-delay)*32768/d);
    uint32_t wobble=(uint32_t)(5424*sine_i(clock*OPERA_PHASE(1.11/6.28318530718))+
                               1773*sine_i(clock*OPERA_PHASE(2.39/6.28318530718)));
    int mod=opera_mul(opera_mul(vib,17695+opera_mul(15073,breath)),
        sine_i(clock*(high?OPERA_PHASE(5.63):OPERA_PHASE(5.11))+wobble));
    int scoop=age>=6174?0:32768-opera_smooth((int)age*32768/6174);
    int cents=((high?47:29)*mod-(high?23:12)*scoop)/128+
        (sine_i(clock*OPERA_PHASE(2/6.28318530718)+(uint32_t)o->event*328111333u)*614>>15);
    /* cents in Q8, ln(2)/1200 in Q26; exp(x)-1 for |x| < .032. */
    int x=(cents*38764)>>8;
    int square=(int)(((int64_t)x*x)>>26);
    o->pitch_delta=x+square/2+(int)(((int64_t)square*x)/(6LL<<26));
    o->level=(uint8_t)(high?72+opera_mul(23,breath):70+opera_mul(24,breath));
    o->clock+=CTL;
}
#undef OPERA_PHASE
