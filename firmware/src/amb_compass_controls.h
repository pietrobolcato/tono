/* SPDX-License-Identifier: GPL-3.0-only */
/* Index four is live. A pending move has no second destination. */
static void amb_compass_browse(int delta)
{
    if(amb_pending_ready || recall_bar || ambr.generate_queued || ambr.chord_q!=255 ||
       travel.jump || travel.aim.left || (!travel.paused && travel.ready && reprise.stage!=reprise.next)){
        amb_say("Change still pending");return;
    }
    if(ambr.proposal==255)compass_project();
    int next=clamp((ambr.proposal==255?4:ambr.proposal)+delta,4-travel.past,8);
    if(next==4 && !travel.past && delta<0 && ambr.proposal==255)amb_say("At the first move");
    ambr.proposal=next==4?255:next;
}
static void amb_compass_apply(void)
{
    int jump=ambr.proposal-4;
    ambr.proposal=255;ambr.dirty=1;
    if(amb_pending_ready || recall_bar || !jump || jump<-(int)travel.past || jump>4)return;
    compass_target=jump<0?compass_past(jump)->move:compass.ahead[jump-1];
    travel.jump=jump;
    amb_notices.travel=1;
    amb_landscape_turn(1);
    amb_auto_reset();
    amb_say(song.playing?"Jump on next bar":"Jumped");
}
static void explore_input(int dx,int dy,unsigned pressed,int cancel)
{
    explore_t *a=&travel.aim;
    int glo=pressed&(1u<<panel.btn[B_GLO]);
    if(cancel || glo){
        if(a->left==EXPLORE_WAIT)a->left=0;
        ambr.proposal=255;
        if(glo){ambr.view=2;ambr.page=6;}
        return;
    }
    if(a->left)return;
    if(a->arrived==2){
        explore_origin();
        a->x=a->from_x;a->y=a->from_y;
    }
    if(dx || dy){
        int x=clamp(a->x+dx*4,-100,100),y=clamp(a->y+dy*4,-100,100);
        if(x!=a->x || y!=a->y)a->arrived=0;
        a->x=x;a->y=y;
    }
    if(!a->arrived && (pressed&(1u<<panel.btn[B_REC]))){
        ambr.loading=1;
        RING_PUBLISH();a->left=EXPLORE_WAIT;
        if(!song.playing)explore_step(1);
        ambr.loading=0;
    }
}
