/* SPDX-License-Identifier: GPL-3.0-only */
#define AMB_MAIN unused_amb_native_main
#include "amb_native_test.c"

int main(void)
{
    int32_t out[CTL*2];
    ui_power_on();amb_init();amb_fixture_scene(0);amb_controls.walk[5]=1;
    ambr.view=2;ambr.page=7;timing_tab=TIMING_HANDOFFS;turn(EN_K2,1);assert(amb_crossfade());
    amb.release_ms=500;amb_prepare();panic_req=0;
    trk[0].engine=trk[0].eng_req;trk_note_on(&trk[0],60,96);
    for(unsigned i=0;i<FS/4/CTL;i++)mix_block(out,CTL);
    assert(amb_track_active(0));
    amb_patch(0,0,8);
    unsigned overlap_frames=0;
    for(unsigned i=0;i<FS/CTL;i++){
        mix_block(out,CTL);
        if(i==15)trk_note_on(&trk[0],67,90);
        if(amb_track_active(0) && amb_track_active(4) && trk[0].engine==ENGI_VOICE &&
            amb_fade_level(0,65536)>4096 && amb_fade_level(0,65536)<61000)overlap_frames+=CTL;
    }
    assert(overlap_frames>FS/5 && !ambr.handoff[4] && !ambr.fade_slot[0]);
    song.playing=1;amb_prepare();
    amb_piece_t next;amb_make_scene(&next,1);amb_install(&next);
    assert(!ambr.piece_transition);
    for(unsigned i=0;i<FS/2/CTL;i++)mix_block(out,CTL);
    assert(trk[0].eng_req==next.layer[0].engine && (ambr.handoff[4] || ambr.handoff[5]));
    song.playing=0;
    /* Pot uses the edited layer and returns to the HOME target on exit. */
    ambr.view=0;amb_target(0);amb_master(500,1);unsigned master=amb.master;
    ambr.view=1;ambr.page=1;ambr.edit_layer=3;
    amb_master(0,0);amb_master(1023,0);
    assert(amb.layer[3].level==127 && amb.master==master && ambr.target==0);
    ambr.view=0;amb_master(1023,0);assert(amb.master==master);
    assert(amb_live_master()==154);
    amb_master(923,0);assert(amb.master==(907*154+495)/991 && amb.layer[3].level==127);
    /* A captured impulse is re-emitted through the windowed grain heads. */
    memset(&amb_grain[0],0,sizeof amb_grain[0]);amb_grain_controls[0][0]=100;
    amb_grain_controls[0][1]=58;amb_grain_controls[0][2]=7;amb_grain_controls[0][3]=40;
    int energy=0;
    for(unsigned i=0;i<150;i++){
        memset(out,0,sizeof out);
        if(i==100)for(unsigned j=0;j<CTL;j++)out[j]=12000;
        amb_grain_process(0,out,CTL);
        if(i>101)for(unsigned j=0;j<CTL;j++)energy+=abs(out[j]);
    }
    assert(energy>100);
    /* A fading-in layer at capacity may recycle only its own voices.
     * The other three chairs retain their mixer gain and released notes. */
    memset(ambr.handoff,0,sizeof ambr.handoff);
    memset(ambr.tail_left,0,sizeof ambr.tail_left);
    memset(ambr.fade_slot,0,sizeof ambr.fade_slot);
    for(unsigned i=0;i<NTRK;i++)memset(trk[i].v,0,sizeof trk[i].v);
    ambr.fade_slot[0]=4;ambr.handoff[4]=1;ambr.tail_gain[4]=16384;
    for(unsigned i=1;i<4;i++){
        trk[i].v[0].active=1;
        assert(amb_fade_level(i,65536)==65536);
    }
    track_t *victim=0;
    /* Unrelated instruments should retain their power through the centre. */
    int previous=0;
    ambr.tail_env[4][0]=1<<24;
    for(unsigned i=0;i<=32768;i+=128){
        ambr.tail_gain[4]=32768-i;
        int incoming=amb_fade_level(0,32768),outgoing=amb_tail_envelope(4,0)>>9;
        int power=incoming*incoming+outgoing*outgoing;
        assert(incoming>=previous && incoming<=32768);
        assert(power>1040000000 && power<=1073800000);
        if(!i)assert(incoming==0 && outgoing==32768);
        if(i==32768)assert(incoming==32768 && !outgoing);
        previous=incoming;
    }
    assert(voice_victim(&trk[0],0,&victim)==NVOICE && quiet_tail(&trk[0],&victim)==NVOICE);
    /* An outgoing Linen Pad still costs the same after moving to slot 5.
     * Even with six voices sounding, Garden can enter before the tail ends. */
    for(unsigned i=0;i<NTRK;i++){
        memset(trk[i].v,0,sizeof trk[i].v);
        trk[i].engine=0;
    }
    trk[4].engine=ENGI_SINEFM;
    for(unsigned i=0;i<4;i++)trk[4].v[i].active=1;
    trk[1].v[0].active=trk[2].v[0].active=1;
    assert(voice_cap()>voices_busy() && voice_cap()<=8);
    gov_cap=4;assert(voice_cap()==4);gov_cap=16;
    /* Restore observes the handoff mode, including the incoming gain. */
    song.playing=0;memset(ambr.fade_slot,0,sizeof ambr.fade_slot);
    amb_fixture_scene(AMB_SCENE_GARDEN);amb_prepare();amb_render(FS/8);
    amb_controls.walk[5]&=~1u;amb.release_ms=1000;
    trk_note_on(&trk[0],60,90);amb_render(FS/4);
    ambr.view=1;ambr.page=1;ambr.edit_layer=0;ambr.reset_pending=1;
    press(B_REC);amb_prepare();assert(amb_fading_in(0));
    amb_render(FS*2);
    /* A playing recall with a different master level should follow the
     * fade until a real pot move, which takes immediate precedence. */
    ambr.view=0;amb_target(0);amb_master(0,1);amb_master(1023,0);
    amb_master(888,0);assert(amb.master==900);
    btn_down(B_HOME);amb_master(512,0);btn_up(B_HOME);
    trk_note_on(&trk[0],60,90);amb_render(FS/4);
    song.playing=1;next.master=400;amb_install(&next);amb_render(FS/2);
    assert(amb.master==400 && amb_live_master()>600 && amb_live_master()<700);
    amb_master(530,0);assert(amb.master>600 && amb.master<730);
    amb_master(0,0);amb_render(FS/3);assert(!song.master_q12 && !amb.master);
    /* A resting layer enters audibly. A second patch during that
     * entrance must capture the sounding level, not jump to full gain. */
    song.playing=0;amb_render(FS*2);amb_fixture_scene(AMB_SCENE_GARDEN);
    amb_controls.walk[5]&=~1u;amb.release_ms=1000;amb_prepare();
    song.playing=1;amb_patch(0,0,8);assert(!ambr.handoff[0]);
    assert(amb_fade_level(0,65536)==16384);
    amb_render(FS/2);
    int current=amb_fade_level(0,65536);
    assert(current>40000 && current<42000);
    trk_note_on(&trk[0],60,90);amb_render(FS/10);
    unsigned i=0;while(i<NVOICE && !trk[0].v[i].active)i++;
    assert(i<NVOICE);
    int32_t scaled=mulq16(trk[0].v[i].env,amb_fade_level(0,65536));
    amb_patch(0,0,2);amb_prepare();
    assert(amb_fading_in(0) && ambr.tail_env[ambr.fade_slot[0]][i]==scaled);
    puts("Single-layer crossfade keeps sibling gains and voices PASS");
    printf("Concurrent old and new synth voices for %u frames, song overlap, relative layer gain and granular return PASS\n",overlap_frames);
}
