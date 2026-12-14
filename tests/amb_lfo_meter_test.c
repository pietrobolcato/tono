/* SPDX-License-Identifier: GPL-3.0-only */
#define AMB_MAIN unused_amb_main
#define AMB_TEST_PRODUCTION_LIBRARY 1
#include "amb_native_test.c"

int main(void)
{
    memset(amb_nor,255,sizeof amb_nor);ui_power_on();fm6_init();amb_init();amb_fixture_scene(0);
    amb_target(1);amb_layer_t *l=&amb.layer[0];amb_lfo_settings_t *b=&amb_controls.second[0];
    char s[24];
    ambr.view=0;l->lfo_dest=ROUTE_HOME_DENSITY;l->lfo_depth=60;
    amb_controls.layer_thinning[0]=20;trk[0].lfo_val=-32767;
    assert(amb_knob_route(0,1)==l->lfo_dest && amb_link_mask(0,l->lfo_dest)==1);
    amb_link_value(0,l->lfo_dest,0,s);assert(!strcmp(s,"50%"));
    amb_link_value(0,l->lfo_dest,1,s);assert(!strcmp(s,"100%"));
    b->dest=l->lfo_dest;b->depth=40;amb_second[0].val=32767;
    assert(amb_link_mask(0,b->dest)==3);
    amb_link_value(0,b->dest,0,s);assert(!strcmp(s,"70%"));
    amb_link_value(0,b->dest,-1,s);assert(!strcmp(s,"30%"));
    assert(amb_controls.layer_thinning[0]==20);
    l->lfo_depth=0;assert(amb_link_mask(0,b->dest)==2);
    ambr.view=1;ambr.page=6;ambr.edit_layer=0;
    b->dest=ROUTE_EQ_TYPE;b->depth=70;
    assert(amb_knob_route(0,0)==b->dest && amb_routed(0,b->dest,0,0,1)==1);
    amb_second[0].val=-32767;assert(amb_routed(0,b->dest,1,0,1)==0);
    b->depth=20;assert(amb_routed(0,b->dest,1,0,1)==1);
    b->dest=ROUTE_ARP_GATE;amb_controls.arp[0].gate=5;b->depth=60;ambr.page=4;ambr.bank=1;l->mode=AMB_ARP;l->generated=1;
    assert(amb_knob_route(0,2)==ROUTE_ARP_GATE);
    amb_link_value(0,b->dest,1,s);assert(!strcmp(s,"77%"));
    amb_link_value(0,b->dest,-1,s);assert(!strcmp(s,"23%"));
    ambr.bank=0;ambr.cursor=0;l->role=3;l->generated=0;l->mode=0;
    amb_knob(0,1);assert(ambr.last_edit_route[0]==ROUTE_SLIDE+1);
    b->dest=ROUTE_SLIDE;assert(!amb_slide(0,0) && (l->drums[3]&1));
    amb_link_value(0,b->dest,0,s);assert(!strcmp(s,"OFF"));
    amb_second[0].val=32767;assert(amb_slide(0,0));amb_link_value(0,b->dest,0,s);assert(!strcmp(s,"ON"));
    l->role=4;ambr.lane=2;amb_knob(2,-1);b->dest=ROUTE_HIT+2;
    assert(ambr.last_edit_route[0]==b->dest+1 && amb_knob_route(0,2)==b->dest);
    amb_link_value(0,b->dest,0,s);assert(!strcmp(s,"ON"));
    assert(!(l->drums[2]&1));
    /* A pending word change must never get applied or discarded by linking. */
    amb_fixture_scene(0);amb_patch(0,0,AMB_UTA_SLOT);amb_render(FS/8);
    ambr.view=1;ambr.bank=0;ambr.page=1;ambr.edit_layer=0;
    press(B_EDIT);assert(uta_edit==1);turn(EN_K2,2);turn(EN_K4,1);
    fm1_in.buttons|=1u<<panel.btn[B_HOME];press(B_LFO);fm1_in.buttons=0;frame();
    assert(uta_edit==1 && !uta_hold[0] && uta_draft_hold && !trk[0].p[P_VLYR]);
    press(B_REC);assert(uta_applied(0) && uta_hold[0] && trk[0].p[P_VLYR]==UTA_DRIFT);
    assert(amb_knob_route(0,3)==ROUTE_HOLD);
    amb_next_link[0]=0;
    fm1_in.buttons|=1u<<panel.btn[B_HOME];press(B_LFO);fm1_in.buttons=0;frame();
    assert(!uta_edit && ambr.page==3 && l->lfo_dest==ROUTE_HOLD);
    l->lfo_depth=100;trk[0].lfo_val=-32767;assert(!amb_line_hold(0) && uta_hold[0]);
    trk[0].lfo_val=32767;assert(amb_line_hold(0) && uta_hold[0]);
    /* Every named destination on every patch has two limits and a reading. */
    unsigned routes=0;
    for(unsigned role=0;role<NELEM(AMB_ROLE);role++)for(unsigned patch=0;patch<(role==6?NELEM(N_AS_SOURCE):amb_patch_count(role));patch++){
        amb_patch(0,role,role==6?0:patch);
        if(role==6)l->base[P_E0]=patch;
        amb_base_revision[0]++;
        for(int generated=0;generated<2;generated++){
            l->generated=generated;
            for(unsigned r=0;r<ROUTE_COUNT;r++)if(amb_route_name(l,r)){
                l->lfo_dest=b->dest=r;l->lfo_depth=b->depth=100;
                trk[0].lfo_val=amb_second[0].val=32767;
                amb_prepare();
                for(int edge=-1;edge<=1;edge++){
                    memset(s,255,sizeof s);amb_link_value(0,r,edge,s);
                    assert(memchr(s,0,sizeof s) && s[0]);
                }
                routes++;
            }
        }
    }
    printf("PASS %u linked controls, two-slot limits, switches and saved base values.\n",routes);
}
