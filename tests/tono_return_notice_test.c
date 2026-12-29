/* SPDX-License-Identifier: GPL-3.0-only */
#define AMB_MAIN unused_amb_native_main
#include "amb_native_test.c"

/* Return an instrument to a smaller bank. A sound number alone is
 * ambiguous once the layer's role changes, even if the IDs are equal. */
static void check_return(unsigned role, unsigned patch, unsigned home, unsigned target)
{
    amb_fixture_scene(0);
    unsigned k=1;
    amb_layer_t *l=&amb.layer[k];
    amb_fill_patch(l,amb.key,k,role,patch);
    l->generated=1;l->level=80;l->base[P_MUTE]=l->lfo_depth=0;
    amb_controls.second[k].depth=0;
    ambr.view=0;ambr.solo=-1;ensemble_stop_mask=0;
    travel.origin[k]=*l;
    amb_fill_patch(&travel.origin[k],amb.key,k,home,target);
    through_seats[k]=(through_seat_t){.from_role=role,.from_patch=patch};
    travel.pending_layers=1u<<k;
    reprise.back=1;reprise.next=reprise.stage;
    amb_notices.travel=1;amb_notices.head=amb_notices.tail=amb_notices.showing=0;
    assert(reprise_available(k));
    reprise_commit(0);
    assert(l->role==home && l->patch==target);
    assert(amb_notices.head==1);
    amb_auto_event_t e=amb_notices.events[0];
    if(e.kind==AUTO_SOUND && e.before>=amb_patch_count(e.role)){
        fprintf(stderr,"Out of range: role %u has %u patches but event before is %u (outgoing role %u)\n",e.role,amb_patch_count(e.role),e.before,role);
        exit(2);
    }
    assert(e.kind==(role==home?AUTO_SOUND:AUTO_ROLE));
    assert(e.before==(role==home?patch:role) && e.after==(role==home?target:home));
    amb_auto_toast();
}
int main(void){
    memset(amb_nor,255,sizeof amb_nor);ui_power_on();amb_init();
    check_return(0,AMB_ARIA_SLOT,3,0);
    check_return(3,0,2,0);
    check_return(2,1,2,0);
    for(unsigned from=0;from<8;from++)for(unsigned to=0;to<8;to++)
        if(from!=to && from!=6 && to!=6)check_return(from,amb_patch_count(from)-1,to,0);
    /* A stale display event should expire without blocking the next one. */
    amb_notices.events[0]=(amb_auto_event_t){AUTO_SOUND,1,3,AMB_ARIA_SLOT,0,0};
    amb_notices.events[1]=(amb_auto_event_t){AUTO_ROLE,1,3,0,3,0};
    amb_notices.tail=amb_notices.showing=0;amb_notices.head=2;
    amb_auto_toast();
    fm1_ms+=2400;amb_auto_toast();
    assert(amb_notices.tail==1 && amb_notices.showing);
    fm1_ms+=2400;amb_auto_toast();
    assert(amb_notices.tail==amb_notices.head && !amb_notices.showing);
    puts("PASS role return, normal sound changes and stale event expiry");
}
