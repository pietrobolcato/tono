/* SPDX-License-Identifier: GPL-3.0-only
 * Feed actual USB event packets and TRS bytes, including interleaved realtime. */
#include <stdint.h>
#define SYM_DEVICE 1
#define AMB_TEST_PRODUCTION_LIBRARY 1

/* Match the shipping USB link declarations in felucca.c. */
static int syncAdvance=-1;
static unsigned sy_accum;
static volatile unsigned sy_w,sy_r;
static volatile unsigned sy_hold;
static void sym_pitch(unsigned,int32_t *,unsigned,int);
static void sym_colour(unsigned,int16_t *,int16_t *);
static void sy_receive(const uint8_t *,unsigned);
static void sy_process(void);
static uint8_t sy_quiet; /* 1 linked, 2 stopped with a silent tail */
static int sy_dac(int32_t *,unsigned);
#define AMB_MAIN unused_tono_tests
#include "amb_native_test.c"
#include "../firmware/src/sym_fm.h"

static void send_rt(unsigned src, unsigned status)
{
    if(src==1)midi_in_event(15u|(status<<8));
    else um_byte(status);
}
static void tick_rt(unsigned src,unsigned status,unsigned ms)
{
    fm1_ms+=ms;
    send_rt(src,status);
    events_block(CTL);
}
static void harmony_clock(int delta)
{
    press(B_GLO);press(B_SCL);press(B_SCL);
    assert(ambr.view==2 && ambr.page==1);
    turn(EN_K4,delta);
    for(unsigned i=0;i<8;i++)events_block(CTL);
}
static void run_rate(unsigned src,unsigned bpm,unsigned seconds)
{
    uint32_t t=fm1_ms;
    unsigned expected=0;
    tick_rt(src,0xfa,0);
    assert(!song.playing);
    /* Each pulse in a bar has an absolute deadline, independent of rounding. */
    for(unsigned q=0;q<seconds*bpm*24/60;q++){
        fm1_ms=t+(uint32_t)((uint64_t)q*2500/bpm);
        send_rt(3-src,0xfc);send_rt(3-src,0xf8);
        send_rt(src,0xf8);
        events_block(CTL);
        if(q%6==0)expected++;
        assert(song.playing && ambr.step==expected);
    }
    assert(abs(song.g[G_BPM]-(int)bpm)<=1 && amb.global[G_BPM]==72);
    tick_rt(src,0xfc,0);
    assert(!song.playing);
    printf("%s %u BPM, %u s, %u exact steps\n",src==1?"USB":"TRS",bpm,seconds,expected);
}
static void transport(unsigned src)
{
    /* Start waits. Stop and Continue between pulses preserve the next
     * position. A same-block restart discards the old pending events. */
    tick_rt(src,0xfa,1);
    assert(midi_clock.armed && !song.playing);
    tick_rt(src,0xf8,20);
    assert(ambr.step==1 && !midi_clock.tick);
    for(unsigned i=0;i<15;i++)tick_rt(src,0xf8,20);
    assert(ambr.step==3 && midi_clock.tick==3);
    turn(EN_K3,4);turn(EN_K4,-1);events_block(CTL);
    assert(amb_clock_request==src && amb.global[G_BPM]==72);
    ambr.due[1]=10000;manual_run[2].left=1;
    tick_rt(src,0xfc,1);
    for(unsigned k=0;k<4;k++)assert(!ambr.held_n[k] && !ambr.due[k] && !manual_run[k].left && !garden_layer[k].ready);
    for(unsigned i=0;i<10;i++)tick_rt(src,0xf8,20);
    tick_rt(src,0xfb,1);
    assert(!song.playing && midi_clock.tick==3);
    for(unsigned i=0;i<2;i++)tick_rt(src,0xf8,20);
    assert(song.playing && ambr.step==3);
    tick_rt(src,0xf8,20);assert(ambr.step==4 && !ambr.phase);
    send_rt(src,0xfc);send_rt(src,0xfa);tick_rt(src,0xf8,0);
    assert(song.playing && ambr.step==1 && !midi_clock.tick);
    /* A Stop in the same packet as the boundary defers its attack. */
    for(unsigned i=0;i<5;i++)tick_rt(src,0xf8,20);
    send_rt(src,0xf8);tick_rt(src,0xfc,0);
    assert(!song.playing && ambr.step==1);
    send_rt(src,0xfb);tick_rt(src,0xf8,0);
    assert(song.playing && ambr.step==2 && !ambr.phase);
    tick_rt(src,0xfa,0);tick_rt(src,0xf8,0);
    /* Clock loss holds before the next pulse and never free-runs. */
    for(unsigned i=0;i<5;i++)tick_rt(src,0xf8,20);
    fm1_ms+=499;events_block(CTL);
    assert(song.playing && ambr.step==1 && ambr.phase<amb_unit());
    ++fm1_ms;events_block(CTL);
    assert(!song.playing && midi_clock.lost && !midi_clock.armed);
    tick_rt(src,0xf8,1234);assert(!song.playing && ambr.step==1);
    tick_rt(src,0xfb,1);tick_rt(src,0xf8,22);assert(song.playing && ambr.step==2);
    press(B_PLAY);events_block(CTL);assert(!song.playing && !midi_clock.armed);
    press(B_PLAY);events_block(CTL);assert(!song.playing && midi_clock.armed);
    press(B_PLAY);events_block(CTL);tick_rt(src,0xf8,25);assert(!song.playing);
    press(B_PLAY);events_block(CTL);tick_rt(src,0xf8,25);
    assert(song.playing && ambr.step==1);
    for(unsigned i=0;i<MQ+2;i++)send_rt(src,0xf8);
    events_block(CTL);
    assert(!song.playing && midi_clock.lost);
    /* A clean Stop must not report an unplugged cable. */
    tick_rt(src,0xfa,0);tick_rt(src,0xf8,0);tick_rt(src,0xfc,5);
    fm1_ms+=520;events_block(CTL);assert(!midi_clock.lost);
}
static void variable(unsigned src)
{
    fm1_ms=0xfffff000u;
    tick_rt(src,0xfa,1);
    unsigned q=0;
    /* Sweep across millisecond wrap. Group packets and jitter the timing.
     * The last of a batch determines the phase, even at a bar boundary. */
    for(unsigned i=0;i<5000;i++){
        unsigned batch=i%19==0?8:i%7==0?2:1;
        unsigned dt=14+(i%500<250?i%250:250-i%250)/6;
        fm1_ms+=batch*dt+(i%3)-1;
        for(unsigned j=0;j<batch;j++)send_rt(src,0xf8);
        events_block(CTL);
        q+=batch;
        assert(song.playing && ambr.step==(q+5)/6 && midi_clock.tick==(q-1)%6);
        assert(midi_clock.fraction<MC_STEP && ambr.phase<amb_unit());
        fm1_ms+=2;events_block(CTL);
        assert(ambr.step==(q+5)/6 && midi_clock.delta<MC_PULSE);
    }
    tick_rt(src,0xfc,1);
    /* A realtime byte between note and velocity must preserve running
     * status. The other MIDI input can still send notes. */
    unsigned q0=mi_w;
    um_byte(0x90);um_byte(64);um_byte(0xf8);um_byte(85);um_byte(64);um_byte(0);
    assert(mi_w==q0+3 && (midi_in_q[(q0+1)%MQ]>>8)==0x554090);
    assert((midi_in_q[(q0+2)%MQ]>>8)==0x004090);
    midi_in_event(0x52419109);midi_in_event(0x00418108);
    events_block(CTL);assert(!song.playing && mi_r==mi_w);
    printf("input %u: transport, loss, MIDI queue overflow, jitter, ramp, %u grouped pulses PASS\n",src,q);
}
static void sy_cmd(Wire w)
{
    sy_receive((uint8_t *)&w,sizeof w);events_block(CTL);
}
static void symbiosis_clock(void)
{
    Wire ask=wire(1,SW_QUERY,1,0,0,0,0,0,0,0),run=wire(1,SW_RUN,65,0,1,0,0,0,0,0);
    harmony_clock(1);sy_cmd(ask);sy_cmd(run);
    assert(!sy.on && !song.playing && song.g[G_CLOCK]==1);
    harmony_clock(-1);sy_cmd(ask);sy_cmd(run);
    assert(sy.on && song.playing && sy_quiet && !song.g[G_CLOCK]);
    turn(EN_K4,1);turn(EN_K3,4);events_block(CTL);
    assert(!amb_clock_request && amb.global[G_BPM]==100);
    tick_rt(1,0xfc,10);tick_rt(2,0xfa,20);
    assert(sy.on && song.playing && sy_quiet);
    int32_t out[2*CTL];memset(out,1,sizeof out);sy_dac(out,CTL);
    for(unsigned i=0;i<2*CTL;i++)assert(!out[i]);
    fm1_ms+=2001;events_block(CTL);
    assert(!sy.on && !song.playing && sy_quiet==2);
    harmony_clock(2);assert(song.g[G_CLOCK]==2);
    puts("Symbiosis ownership, silent output, host loss and return to TRS PASS");
}
static void composition(void)
{
    /* A manual melody under an independent arpeggiator. */
    amb_fixture_scene(AMB_SCENE_GARDEN);amb_patch(0,2,9);
    amb_set_generated(0,0);
    amb.layer[0].speed=0;amb.layer[0].swing=0;
    amb_controls.manual_arp[0].enabled=1;
    amb_controls.manual_arp[0].style=1;
    amb_controls.manual_arp[0].amount=0;
    memset(amb.layer[0].notes,60,16);memset(amb.layer[0].velocity,80,16);
    amb_prepare();amb_render(CTL*5);
    tick_rt(2,0xfa,1);tick_rt(2,0xf8,1);
    assert(ambr.step==1 && manual_run[0].left==1);
    tick_rt(2,0xf8,20);tick_rt(2,0xf8,20);
    assert(manual_run[0].left==1);
    tick_rt(2,0xf8,32);
    assert(manual_run[0].left==0 && ambr.step==1);
    tick_rt(2,0xfc,1);
    /* Actual clock packets, real DSP and a full crossfade between two
     * arrangements with different stored tempos. */
    amb_fixture_scene(AMB_SCENE_303_FELLOWS);
    amb.global[G_BPM]=105;
    for(unsigned i=0;i<32;i++)tick_rt(2,0xf8,25);
    ambr.view=0;amb_target(0);
    btn_down(B_HOME);frame();turn(EN_K4,-7);
    char label[16],value[24];amb_knob_value(3,label,value);
    assert(!strcmp(label,"TRS") && !strcmp(value,"100 BPM") && amb.global[G_BPM]==105);
    btn_up(B_HOME);frame();
    tick_rt(2,0xfa,1);tick_rt(2,0xf8,1);
    ambr.piece_preview=AMB_SCENE_GARDEN;
    amb_knob(0,-9);amb_knob(0,1);amb_knob(1,-9);amb_rec();
    assert(recall_bars==4 && amb_pending_ready && !recall_bar);
    for(unsigned i=1;i<=96*6;i++){
        uint32_t t=fm1_ms;
        for(unsigned j=1;j<=35;j++){
            fm1_ms=t+j*25/35;
            if(j==35)send_rt(2,0xf8);
            amb_render(CTL);
            assert(song.g[G_BPM]==100 && song.g[G_CLOCK]==2);
            assert(ambr.step==1+(i-(j!=35))/6);
            if(j==35 && !(i%24))assert(ms_clock==(i/24)*beat_samples());
        }
    }
    assert(!recall_bar && amb.global[G_BPM]==72 && !amb.global[G_CLOCK]);
    /* A live save must keep Garden's own tempo even while following
     * a faster sender. Only the Stop commits the in-memory flash fixture. */
    unsigned before=amb_writes;
    ambr.view=3;ambr.slot=0;ambr.overwrite=0;amb_save();
    assert(amb_save_slot==1 && amb_writes==before && song.playing);
    tick_rt(2,0xfc,1);amb_input();
    assert(!amb_save_slot && amb_writes==before+1);
    amb.global[G_BPM]=50;
    assert(amb_recall(0));amb_prepare();
    assert(amb.global[G_BPM]==72 && !amb.global[G_CLOCK]);
    assert(song.g[G_BPM]==100 && song.g[G_CLOCK]==2 && midi_clock.mode==2);
    puts("Live save, remote Stop and recall preserve local BPM and session source PASS");
    /* New Auto take over written parts, with a clock independent of its seed. */
    amb_fixture_scene(AMB_SCENE_SOLAR_BLUE_HOUR);
    ambr.view=2;ambr.page=2;turn(EN_PRESET,1);press(B_REC);
    assert(amb.policy.active[1]==AMB_COUNTERPOINT);
    tick_rt(2,0xfa,0);
    for(unsigned q=0;q<96*160;q++){
        tick_rt(2,0xf8,25);amb_auto_tick();
        assert(ambr.step==1+q/6 && song.g[G_CLOCK]==2);
    }
    assert(travel.ready && auto_walk.serial>1);
    tick_rt(2,0xfc,0);
    unsigned stored=amb.global[G_BPM];
    harmony_clock(-2);assert(song.g[G_BPM]==stored && !song.g[G_CLOCK]);
    puts("Manual Arp, HOME tempo, layer recall, Garden, 160 Auto bars with Counterpoint PASS");
}
/* Optional real control cadence without rendering an hour of audio.
 * A missed or duplicated step fails at its first control block. */
/* Incoming Dialogue notes keep their source identity. Hold and a lost
 * conductor must silence a pending quotation, even within a bar. */
static void symbiosis_coherence(void)
{
    amb_fixture_scene(AMB_SCENE_GARDEN);
    song.playing=1;amb_prepare();amb_walk_adjust(3,3);
    duet.ready=1;duet.seat=2;coh_bar(0);
    for(unsigned i=0;i<3;i++){
        dialogue_tick=4*i;duet.note=60+i*2;
        amb_listen(1,duet.note,72);
    }
    duet.note=0;coh_bar(1);
    assert(coh.guest && !coh.play);
    duet.seat=0;coh_bar(2);
    assert(coh.play && coh.theme.visited && coh.lead==1);
    assert(coh_step(1,32) && !duet.note && !coh.heard[1].count);
    sy_hold=1;assert(!coh_step(1,36));sy_hold=0;
    sy_clear_phrase();assert(!coh_step(1,40));coh_bar(3);
    assert(!coh.play && !coh.left && !coh.guest && !coh.rest);
    puts("Symbiosis phrase handoff, borrowed-note guard, hold and disconnect PASS");
}

static void long_run(void)
{
    for(unsigned src=1;src<=2;src++){
        harmony_clock(1);
        tick_rt(src,0xfa,1);
        uint32_t t=fm1_ms,received=0,blocks=0,last=0,serial=auto_walk.serial;
        for(uint64_t n=0;n<FS*1800ull;n+=CTL){
            fm1_ms=t+n*1000/FS;
            if(n*48>=FS*received){
                send_rt(src,0xf8);
                received++;
            }
            events_block(CTL);blocks++;
            assert(song.playing && ambr.step==(received+5)/6);
            assert(ambr.phase<amb_unit());
            if(!(blocks%32))amb_auto_tick();
            if(ambr.step!=last){last=ambr.step;assert(ambr.phase==0);}
        }
        printf("%s: %u blocks, %u pulses, %u steps, %u Auto decisions, %u bpm. PASS\n",src==1?"USB":"TRS",blocks,received,last,auto_walk.serial-serial,amb_tempo());fflush(stdout);
        tick_rt(src,0xfc,1);
        amb_fixture_scene(AMB_SCENE_GARDEN);
    }
}
int main(int argc,char **argv)
{
    memset(amb_nor,255,sizeof amb_nor);
    ui_power_on();fm6_init();amb_init();amb_fixture_scene(AMB_SCENE_GARDEN);amb_prepare();
    if(argc==2 && !strcmp(argv[1],"--long")){long_run();return 0;}
    tick_rt(1,0xfa,0);tick_rt(2,0xfa,0);tick_rt(1,0xf8,1);tick_rt(2,0xf8,1);
    assert(!song.playing && !song.g[G_CLOCK]);
    for(unsigned src=1;src<=2;src++){
        harmony_clock(1);
        assert(song.g[G_CLOCK]==src);
        for(unsigned i=0;i<48;i++)tick_rt(src,0xf8,25);
        assert(!song.playing && song.g[G_BPM]==100 && amb.global[G_BPM]==72);
        unsigned rates[]={40,72,90,120,140,150,180};
        for(unsigned i=0;i<NELEM(rates);i++)run_rate(src,rates[i],10);
        run_rate(src,120,1800);
        transport(src);variable(src);
    }
    harmony_clock(-2);
    assert(!song.g[G_CLOCK] && song.g[G_BPM]==72);
    symbiosis_clock();composition();symbiosis_coherence();
    return 0;
}
