/* SPDX-License-Identifier: GPL-3.0-only
 * Tono transport. The panel requests a session source. The audio thread
 * owns the cursor, including the position held between Stop and Continue.
 * One sixteenth = six F8s. Only a real F8 can cross a step boundary. */
enum { MC_PULSE=4096, MC_STEP=6*MC_PULSE };
static volatile uint8_t amb_clock_request;
static struct {
    uint32_t last_ms, window_ms, period, fraction, delta;
    uint8_t pulses, seen, tick, started, boundaries, restart, halt;
    volatile uint8_t mode, armed, bpm, lost;
} midi_clock;

static void amb_clock_expire(uint32_t ms)
{
    if(midi_clock.seen && ms-midi_clock.last_ms>=500u){
        /* A stopped sender may legitimately stop sending clock. */
        if(song.playing){
            seq_stop();
            midi_clock.halt=midi_clock.lost=1;
        }
        midi_clock.seen=midi_clock.bpm=0;
        midi_beat_samples=0;
    }
}

static void midi_clock_transport(uint32_t status,uint32_t ms)
{
    amb_clock_expire(ms);
    if(status==0xfc){
        midi_clock.armed=0;
        seq_stop();
        midi_clock.halt=1;
    }else if(status==0xfa || (status==0xfb && !song.playing)){
        if(song.playing){seq_stop();midi_clock.halt=1;}
        midi_clock.lost=0;
        midi_clock.armed=1;
        if(status==0xfa)midi_clock.started=0;
    }
}

static __attribute__((noinline)) void midi_clock_pulse(uint32_t ms)
{
    amb_clock_expire(ms);
    /* Never average the transport pause into the next tempo estimate. */
    if(!midi_clock.seen || midi_clock.armed){
        midi_clock.window_ms=ms;
        midi_clock.pulses=midi_clock.period=0;
    }else{
        /* Estimate quickly, then average groups of six clocks. Smooth in
         * fixed point before rounding BPM so delay taps stay put on jitter. */
        unsigned n=++midi_clock.pulses,dt=ms-midi_clock.window_ms;
        if(n==6 || (!midi_clock.bpm && n==1)){
            if(n==6){midi_clock.pulses=0;midi_clock.window_ms=ms;}
            if(n==1)dt*=6;
            if(dt>=60 && dt<=380){
                unsigned p=midi_clock.period;
                if(!p || !midi_clock.bpm || p>dt*300 || p<dt*212)p=dt*256;
                else p=(3*p+dt*256+2)/4;
                midi_clock.period=p;
                unsigned bpm=(15000*256+p/2)/p;
                song.g[G_BPM]=midi_clock.bpm=bpm;
                midi_beat_samples=FS*60u/bpm;
            }
        }
    }
    midi_clock.lost=0;midi_clock.seen=1;midi_clock.last_ms=ms;
    if(midi_clock.armed){
        midi_clock.armed=0;
        if(!midi_clock.started){
            midi_clock.tick=midi_clock.boundaries=midi_clock.fraction=0;
            midi_clock.restart=midi_clock.started=1;
            seq_start();
            return;
        }
        motion_begin();song.playing=1;
    }
    if(song.playing && ++midi_clock.tick==6){
        midi_clock.tick=0;
        midi_clock.boundaries++;
    }
}

/* The fractional cursor is only for subdivisions and smooth display.
 * Keep it monotonic across late packets, tempo changes and ms wrap. */
static uint32_t midi_clock_advance(uint32_t now)
{
    amb_clock_expire(now);
    if(!song.playing)return 0;
    unsigned beat=beat_samples(),ms=now-midi_clock.last_ms;
    unsigned sub=ms*24u*MC_PULSE/(beat*1000u/FS);
    if(sub>=MC_PULSE)sub=MC_PULSE-1;
    unsigned pos=midi_clock.tick*MC_PULSE+sub;
    unsigned delta=pos+midi_clock.boundaries*MC_STEP-midi_clock.fraction;
    midi_clock.fraction=pos;
    midi_clock.delta=delta;
    /* A USB batch can span several steps. Bound the legacy live arp
     * advance without dropping the corresponding Tono boundaries. */
    return (delta>MC_STEP?MC_STEP:delta)*(beat/4u)/MC_STEP;
}

/* Random bar-length LFOs carry their own fractional phase. Advance by
 * musical distance, including across tempo ramps and a missing pulse. */
static uint32_t amb_bar_increment(unsigned bars)
{
    return (uint32_t)(((uint64_t)midi_clock.delta<<32)/(MC_STEP*16u*bars));
}
