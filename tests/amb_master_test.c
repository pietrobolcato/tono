/* SPDX-License-Identifier: GPL-3.0-only */
/* Panel ADC input, layer selection, real song recalls and final mix gain. */
#define AMB_MAIN unused_amb_main
#include "amb_native_test.c"

static int level(unsigned target)
{
    return target?amb.layer[target-1].level:amb.master;
}

static void sweep(unsigned target,int from,int to)
{
    int dir=to>from?1:-1,prev=level(target);
    for(int p=from;p!=to;p+=dir){
        amb_master(p,0);
        int now=level(target);
        assert((now-prev)*dir>=0);
        /* A four-count accepted move is at most twice normal speed. */
        assert(abs(now-prev)<=(target?2:9));
        prev=now;
    }
    amb_master(to,0);
}

static void check_travel(void)
{
    /* A real pot can stop a few counts short of the ADC rails. Exercise
     * every possible initial position, with both directions of travel. */
    for(unsigned target=0;target<=4;target++){
        amb_target(target);
        int max=target?127:1023;
        for(int start=0;start<=1023;start++)for(int high=0;high<2;high++){
            int end=high?1011:12,other=1023-end,saved=(start*37+53)%(max+1);
            if(target)amb.layer[target-1].level=saved;else amb.master=saved;
            amb_master(start,1);
            amb_master(-1,0);amb_master(1024,0);amb_master(start,0);
            assert(level(target)==saved);
            sweep(target,start,end);
            sweep(target,end,other);
            assert(level(target)==(high?0:max));
            sweep(target,other,512);
            /* The four-count input filter can lag the physical midpoint by three. */
            assert(abs(level(target)*2-max)<=(target?2:8));
            sweep(target,512,end);
            assert(level(target)==(high?max:0));
            for(int jitter=0;jitter<=12;jitter++){
                amb_master(high?1023-jitter:jitter,0);
                assert(level(target)==(high?max:0));
            }
        }
    }
}

/* A recall at equal gain must still start a fresh pickup curve. A mix
 * move made after queuing takes priority, even on the landing bar. */
static void check_pickup(void)
{
    ambr.view=0;amb_target(0);song.playing=0;
    amb_factory(AMB_SCENE_LAST_TRAM);
    amb_master(512,1);amb_master(650,0);amb_master(512,0);
    assert(amb.master==760 && ambr.gain_target==0);
    amb_factory(AMB_SCENE_LAST_TRAM);
    assert(amb.master==760 && ambr.gain_target==255);
    amb_master(700,0);
    ambr.slot=0;ambr.overwrite=0;amb_save();assert(amb_occupied(0));
    unsigned saved=amb.master;
    assert(amb_recall(0) && amb.master==saved && ambr.gain_target==255);
    amb_master(704,0);song.playing=1;recall_layers=0;
    assert(amb_recall(0) && ambr.gain_target==255);
    amb_master(520,0);
    unsigned live=amb.master,origin=ambr.pot_origin;
    assert(live<saved && ambr.gain_target==0);
    amb_recall_downbeat();
    assert(amb.master==live && ambr.gain_target==0 && ambr.pot_origin==origin);
    song.playing=0;
    assert(amb_recall(0) && amb.master==saved);
}

static void check_during_recall(void)
{
    ambr.view=0;amb_target(0);
    for(int mode=0;mode<3;mode++){
        song.playing=0;amb_fixture_scene(AMB_SCENE_LAST_TRAM);
        amb_master(1002,1);song.playing=1;
        amb_stage_factory(AMB_SCENE_GARDEN);
        recall_layers=mode;recall_length=0;amb_queue_recall();
        if(mode){amb_recall_downbeat();amb_recall_mix(0);amb_recall_mix(8);}
        amb_master(0,0);assert(amb.master==0);
        if(mode){
            for(int n=9;n<=48;n++){
                if(n%16==0)amb_recall_downbeat();
                amb_recall_mix(n);assert(amb.master==0);
            }
        }
        amb_recall_downbeat();
        assert(!amb_pending_ready && !amb.master);
        amb_master(1023,0);assert(amb.master==1023);
    }
    /* Outgoing tails can have a higher level than the incoming song. */
    ambr.piece_transition=1;ambr.piece_master=1000;amb.master=300;
    amb_master(0,0);
    assert(!ambr.piece_master && !amb.master);
    ambr.piece_transition=0;
}

int main(void)
{
    memset(amb_nor,255,sizeof amb_nor);ui_power_on();amb_init();
    ambr.view=0;amb_target(0);amb_master(900,1);amb_master(1021,0);
    amb_factory(AMB_SCENE_LAST_TRAM);assert(amb.master==760);
    amb_master(1021,0);assert(amb.master==760);
    amb_master(3,0);
    unsigned bottom=amb.master;
    amb_master(512,0);
    unsigned middle=amb.master;
    amb_master(1021,0);
    printf("Last Tram 760 -> %u -> %u -> %u (1023 full scale)\n",bottom,middle,amb.master);fflush(stdout);
    assert(amb.master==1023 && middle==512 && !bottom);
    amb_render(FS/2);assert(song.master_q12==master_of_pot(1023));
    amb_master(5,0);amb_render(FS/2);assert(!song.master_q12);
    check_pickup();
    check_travel();
    check_during_recall();
    puts("MASTER and 4 layer levels, 1024 starts, both sweep directions, gain and recall PASS");
    return 0;
}
