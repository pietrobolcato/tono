/* SPDX-License-Identifier: GPL-3.0-only */
#define AMB_MAIN unused_amb_main
#include "amb_native_test.c"

static void link_knob(unsigned knob,int delta,unsigned route)
{
    unsigned k=ambr.edit_layer,slot=amb_next_link[k];
    amb_knob(knob,delta);
    fm1_in.buttons|=1u<<panel.btn[B_HOME];press(B_LFO);fm1_in.buttons=0;frame();
    assert(amb_lfo_page[k]==slot && (slot?amb_controls.second[k].dest:amb.layer[k].lfo_dest)==route);
}
/* Exercise the physical shortcut on every pitched layer, including the
 * duplicate Order knob and the style-dependent fourth manual knob. */
static void all_controls(void)
{
    const unsigned auto_routes[]={ROUTE_MODE,ROUTE_SPEED,ROUTE_ARP_ORDER,ROUTE_ARP_RANGE,
                                  ROUTE_ARP_SOURCE,ROUTE_ARP_TIMING,ROUTE_ARP_GATE,ROUTE_ARP_ORDER};
    const unsigned manual_routes[]={ROUTE_MELODY_MODE,ROUTE_ARP_STYLE,ROUTE_ARP_ORDER,ROUTE_ARP_RANGE,ROUTE_ARP_HITS};
    for(unsigned k=0;k<4;k++){
        amb_patch(k,2,9);ambr.view=1;ambr.edit_layer=k;ambr.target=k+1;
        amb_layer_t *l=&amb.layer[k];
        for(unsigned i=0;i<8;i++){
            ambr.page=4;ambr.bank=i/4;l->generated=1;l->mode=i?AMB_ARP:4;
            amb_controls.arp[k].layer_time=0;
            link_knob(i%4,1,auto_routes[i]);
        }
        for(unsigned i=0;i<5;i++){
            ambr.page=4;ambr.bank=1;l->generated=0;amb_controls.manual_arp[k].enabled=i!=0;
            amb_controls.manual_arp[k].style=i==4;
            link_knob(i==4?3:i,i?1:4,manual_routes[i]);
        }
    }
}
static void modulation(void)
{
    unsigned k=0;amb_layer_t *l=&amb.layer[k];amb_arp_t *a=&amb_controls.arp[k];
    l->generated=1;l->mode=AMB_ARP;l->speed=0;a->order=ARP_UP;a->spread=a->source=a->layer_time=0;
    l->lfo_depth=0;
    amb_lfo_settings_t *b=&amb_controls.second[k];b->depth=100;
    b->dest=ROUTE_ARP_RANGE;amb_second[k].val=32767;
    uint8_t pool[24];unsigned count=amb_arp_pitches(k,pool,1);
    amb_second[k].val=-32767;assert(amb_arp_pitches(k,pool,1)<count);
    b->dest=ROUTE_ARP_TIMING;amb_second[k].val=26000;
    amb_layer_step(k,0,0);assert(!ambr.recent[k][0]);
    amb_second[k].val=-26000;amb_layer_step(k,1,0);assert(ambr.recent[k][1]);
    b->dest=ROUTE_ARP_SOURCE;amb_second[k].val=32767;
    assert(!amb_arp_pitches(k,pool,1));
    b->dest=ROUTE_MODE;amb_second[k].val=-32767;assert(amb_play_mode(k)!=AMB_ARP);
    b->dest=ROUTE_ARP_ORDER;amb_second[k].val=0;
    melody_pass[k].arp.position=0;amb_layer_step(k,0,15);unsigned up=ambr.held[k][0];
    amb_second[k].val=18000;melody_pass[k].arp.position=0;amb_layer_step(k,0,15);
    assert(up!=ambr.held[k][0] && a->order==ARP_UP);
    amb_set_generated(k,0);
    amb_controls.manual_arp[k].enabled=1;amb_controls.manual_arp[k].style=0;
    b->dest=ROUTE_ARP_STYLE;amb_second[k].val=26000;amb_layer_step(k,0,15);
    assert(manual_run[k].left==1);
    b->dest=ROUTE_ARP_HITS;amb_controls.manual_arp[k].style=1;
    amb_controls.manual_arp[k].amount=1;amb_second[k].val=32767;amb_layer_step(k,0,15);
    assert(manual_run[k].left==3);
    int next_chord[]={61,65,68,73};memcpy(ambr.voicing,next_chord,sizeof next_chord);
    amb_manual_arp_tick(k,manual_run[k].countdown);assert(ambr.held[k][0]==61);
    amb_layer_step(k,2,15);assert(!manual_run[k].left);
    amb_layer_step(k,0,15);amb_toggle_layer_stop(k);assert(!manual_run[k].left);
    amb_toggle_layer_stop(k);b->depth=0;
}
/* SELECT opens the source phrase before either manual arp. Old factory
 * songs can store a dormant Drift value. Never enable it implicitly. */
static void evolve_arp(void)
{
    amb_fixture_scene(AMB_SCENE_GARDEN);
    amb_patch(0,2,9);amb_prepare();amb_render(CTL);
    amb_layer_t *l=&amb.layer[0];
    /* Keep pitches distinct after a scale step to test As played order. */
    const uint8_t phrase[16]={0,43,0,55,0,67,0,79};
    memcpy(l->notes,phrase,16);memset(l->velocity,90,16);
    l->generated=0;l->speed=0;l->lfo_depth=0;
    amb_controls.second[0].depth=0;
    ambr.target=1;ambr.view=0;ambr.edit_layer=0;ambr.cursor=7;
    press(B_SEQ);press(B_EDIT);amb_knob(0,4);
    assert(amb_melody_editor() && amb_controls.manual_arp[0].enabled==1);
    amb_controls.manual_arp[0].order=ARP_PLAYED;
    amb_controls.melody[0]=3;
    ambr.slot=2;amb_save();assert(amb_recall(2));
    amb_prepare();amb_render(CTL);
    ambr.view=0;ambr.target=1;ambr.edit_layer=0;press(B_SEQ);press(B_EDIT);
    for(unsigned i=0;i<5;i++)amb_layer_step(0,i*16,15);
    assert(!melody_pass[0].loop && amb_controls.manual_arp[0].enabled==1);
    assert(amb_screen_card(l)==H_manual_arp);
    unsigned old=ambr.cursor;
    turn(EN_SELECT,1);
    assert(amb_melody_editor() && ambr.bank==2 && ambr.cursor==old);
    assert(amb_screen_card(l)==H_arp_evolve);
    char label[16],value[24];
    amb_knob_value(0,label,value);assert(!strcmp(value,"Off"));
    for(unsigned chord=0;chord<2;chord++){
        turn(EN_SELECT,-1);assert(ambr.bank==1);
        amb_knob(1,chord?1:-1);
        turn(EN_SELECT,1);assert(ambr.bank==2);
        for(unsigned mode=1;mode<=3;mode++){
            amb_knob(0,1);assert(amb_controls.manual_arp[0].enabled==2);
            amb_knob(1,-4);amb_knob(2,1);
            assert((amb_controls.melody[0]&3)==mode);
            for(unsigned loop=0;loop<3;loop++){
                int changed=0;
                for(unsigned step=0;step<16;step++){
                    amb_layer_step(0,16*loop+step,15);
                    if(!phrase[step]){assert(!manual_run[0].left);continue;}
                    unsigned note=amb_melody_note(0,step);
                    assert(manual_run[0].anchor==note && manual_run[0].left==chord);
                    assert(manual_run[0].velocity==90);
                    changed+=note!=phrase[step];
                }
                assert(melody_pass[0].loop==loop+1);
                if(loop==1)assert(changed>=2);
                else if(loop==0 || mode!=3)assert(!changed);
                else assert(changed);
                assert(!memcmp(phrase,l->notes,16));
            }
        }
        if(!chord)amb_knob(0,-3);
    }
    press(B_REC);assert(!memcmp(phrase,l->notes,16) && ambr.bank==2);
    unsigned settings=amb_controls.melody[0];
    ambr.slot=3;amb_save();
    assert(amb_read_slot(3)>0 && amb_pending_song.compact.manual_arp[0].enabled==2);
    amb_knob(0,-4);assert(amb_controls.manual_arp[0].enabled==1);
    assert(!melody_pass[0].loop);
    ambr.slot=4;amb_save();
    assert(amb_read_slot(4)>0 && amb_pending_song.compact.manual_arp[0].enabled==1);
    assert(!(amb_pending_song.compact.melody[0]&3));
    amb_pending_song.compact.manual_arp[0].enabled=2;
    unsigned bytes=sizeof amb+amb_trailer_bytes[amb_pending_song.compact.schema-1];
    assert(!st_save(amb_object(5),&amb_pending_song,bytes));
    assert(amb_read_slot(5)<0); /* Enabled with no variation is invalid. */
    assert(amb_recall(3) && amb_controls.manual_arp[0].enabled==2);
    assert(amb_controls.melody[0]==settings && amb_controls.manual_arp[0].style);
    assert(!memcmp(phrase,l->notes,16));
    ambr.view=0;ambr.edit_layer=0;ambr.target=1;press(B_SEQ);press(B_EDIT);
    turn(EN_SELECT,1);press(B_EDIT);assert(!ambr.bank && !l->generated);
    press(B_SEQ);assert(l->generated);press(B_SEQ);assert(!l->generated);
    assert(amb_controls.manual_arp[0].enabled==2);
    /* One changed pitch can merge with another. Keep all four attacks
     * but only three pitches in one octave. */
    amb_controls.manual_arp[0].style=0;
    melody_pass[0].offset[3]=-12;
    amb_phrase_pool_t pool;
    amb_phrase_pool(0,ARP_UP,0,&pool);
    assert(pool.attacks==4 && pool.count==3 && pool.ordinal[7]==3);
    assert(amb_phrase_pitch(&pool,7,ARP_UP,0)==43);
    amb_phrase_pool(0,ARP_UP,2,&pool);
    assert(pool.attacks==4 && pool.count==6);
    press(B_EDIT);amb_knob(0,-4);assert(!amb_controls.manual_arp[0].enabled);
    assert(!memcmp(phrase,l->notes,16));
}

int main(void)
{
    memset(amb_nor,255,sizeof amb_nor);ui_power_on();amb_init();amb_fixture_scene(0);
    amb_patch(0,2,9);amb_prepare();amb_render(CTL);
    amb_layer_t *l=&amb.layer[0];
    ambr.target=1;ambr.edit_layer=0;ambr.view=1;ambr.page=4;ambr.bank=1;
    l->generated=1;l->mode=AMB_ARP;l->speed=0;
    amb_controls.arp[0].gate=5;
    link_knob(2,1,ROUTE_ARP_GATE);
    l->lfo_depth=100;trk[0].lfo_val=-32767;
    amb_layer_step(0,0,15);unsigned short_gate=ambr.off[0];
    trk[0].lfo_val=32767;amb_layer_step(0,1,15);
    assert(short_gate<ambr.off[0] && amb_controls.arp[0].gate==6);
    ambr.page=4;ambr.bank=1;link_knob(3,1,ROUTE_ARP_ORDER);
    l->lfo_depth=amb_controls.second[0].depth=0;
    amb_set_generated(0,0);ambr.page=4;ambr.bank=1;
    uint8_t phrase[16]={60,67,0,64};memcpy(l->notes,phrase,16);
    memset(l->velocity,87,16);amb_knob(0,4);
    int chord_notes[]={60,64,67,72};memcpy(ambr.voicing,chord_notes,sizeof chord_notes);
    amb_layer_step(0,0,15);assert(ambr.held[0][0]==60);
    amb_layer_step(0,1,15);assert(ambr.held[0][0]==64);
    amb_layer_step(0,3,15);assert(ambr.held[0][0]==67);
    amb_knob(1,1);amb_layer_step(0,1,15);assert(ambr.held[0][0]==67);
    unsigned interval=FS*60u/(4u*amb.global[G_BPM]);
    song.playing=ambr.last_play=1;ambr.step=2;ambr.phase=0;
    for(unsigned n=0;n<interval/2;n+=CTL)amb_clock(CTL);
    assert(ambr.held[0][0]==72);
    assert(!memcmp(l->notes,phrase,16));
    song.playing=0;ambr.slot=0;amb_save();assert(amb_read_slot(0)>0 && amb_pending_song.compact.schema==12);
    amb_knob(0,-4);amb_layer_step(0,1,15);assert(ambr.held[0][0]==67);
    assert(amb_recall(0) && amb_controls.manual_arp[0].enabled && amb_controls.manual_arp[0].style);
    assert(!memcmp(phrase,l->notes,16));
    amb_prepare();amb_render(CTL);
    memcpy(ambr.voicing,chord_notes,sizeof chord_notes);
    modulation();all_controls();evolve_arp();
    puts("Manual Phrase and Chord, all Evolve modes, modulation, source preservation and save passed.");
}
