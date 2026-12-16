/* SPDX-License-Identifier: GPL-3.0-only
 * A hand-played destination, separate from the planner and its random stream.
 * REC publishes a target. Only the transport starts the move while playing. */
enum { EXPLORE_PICK=9, EXPLORE_WAIT=255 };
static int explore_open(void){return ambr.proposal==EXPLORE_PICK && amb_compass_pick();}
static int compass_light(const compass_move_t *m);
static int explore_activity(const compass_move_t *m)
{
    static const int8_t activity[]={0,9,-7,15,-15,-5};
    return activity[m->stage]+2*m->energy;
}
static int explore_energy(int y){return (y+(y<0?-12:12))/25;}
static void explore_origin(void)
{
    /* The axes compress several voicings to the same pixel. Stay on the
     * exact point the player picked until the next ordinary Journey move. */
    if(travel.aim.exact)return;
    compass_move_t live=compass_current();
    travel.aim.from_x=compass_light(&live);
    travel.aim.from_y=explore_activity(&live)*4;
}
static void explore_target(void)
{
    /* Choose a reachable harmonic colour in the player's scale. Prefer the
     * present chord for small gestures, then the least necessary change. */
    explore_t *a=&travel.aim;
    compass_move_t m=compass_current();
    if(a->x==a->from_x){compass_target=m;return;}
    int notes[12],n=amb_scale(amb_pool(),notes),best=1000;
    for(int i=0;i<n;i++){
        m.chord=(amb.chord+i)%n;m.tone=0;
        int wanted=a->x-compass_light(&m);
        m.tone=clamp((wanted+(wanted<0?-3:3))/6,-12,12);
        int score=through_abs(wanted-6*m.tone)+through_abs(m.tone-a->x/8)*2+(i?4:0);
        if(score<best){best=score;compass_target=m;}
    }
}
/* One downbeat, one history entry. No automatic swap or forecast draws.
 * Colour, intensity and note spacing settle over the same one to five bars. */
static void explore_step(int stopped)
{
    explore_t *a=&travel.aim;
    if(a->left==EXPLORE_WAIT){
        if(!stopped && (ambr.step&15))return;
        if(!travel.ready)amb_landscape_start();
        explore_origin();
        explore_target();
        a->old_density=a->density;
        int x=a->x-a->from_x,y=a->y-a->from_y;
        a->length=16*(1+isqrt32(x*x+y*y)/70);
        a->left=a->length;
        a->tone=travel.harmony;
        a->energy=journey.energy;
        compass_remember();
        travel.chapter++;
        travel.paused=travel.pending_layers=0;
        travel.guarded_layers=amb_travel_guard();
        journey.depart=journey.scene_pending=journey.role_due=0;
        journey.movement=travel.chapter+5;
        journey.light=compass_target.tone;
        travel.direction=journey.light<a->tone?-1:1;
        reprise.back=0;
        reprise.next=a->y>38?RP_LIFT:a->y< -38?RP_SPACE:a->y<0?RP_ANSWER:RP_CALL;
        travel.jump=1;
        if(stopped)amb_landscape_bar();
    }else a->left--;
    if(stopped)a->left=0;
    int t=a->length-a->left;
    travel.wanted=travel.harmony=a->tone+(journey.light-a->tone)*t/a->length;
    int goal=explore_energy(a->y);
    journey.energy=a->energy+(goal-a->energy)*t/a->length;
    a->density=a->old_density+(a->y/4-a->old_density)*t/a->length;
    if(stopped)amb_landscape_colour(1);
    if(!a->left){
        a->from_x=a->x;a->from_y=a->y;
        a->arrived=a->exact=1;
        amb_auto_reset();
    }
}
