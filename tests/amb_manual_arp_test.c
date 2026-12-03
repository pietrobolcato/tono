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
    modulation();all_controls();
    puts("Manual phrase and chord playback, gate modulation, source preservation and save passed.");
}
