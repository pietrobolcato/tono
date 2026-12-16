/* SPDX-License-Identifier: GPL-3.0-only */
/* One musical route for the live planner and the four-point lookahead.
 * A forecast walks a private chord deck and never advances the live PRNG,
 * phrase archive, swap ages, panel clock or transport. */
typedef struct {
    amb_walk_t walk;
    uint32_t movement,echo;
    int8_t tone,light,energy,direction;
    uint8_t palette,stage,chord;
} compass_move_t;
typedef struct {
    compass_move_t move;
    uint8_t style[3],trim[4];
    amb_cell_t motif;
    /* No copies of pattern, LFO or sample data. Remember the instrument
     * identities, leaving the player's notes and current mix alone. */
    uint8_t role[4],patch[4],mode[4],density[4];
} compass_stop_t;
/* Slot five keeps the outgoing move available until the downbeat. */
static compass_stop_t compass_stops[5];
static compass_move_t compass_target;
/* UI-only scratch. Always regenerate before the first use. */
static struct {
    compass_move_t ahead[4];
} compass __attribute__((section(".lowbuf")));

static int amb_compass_page(void){return ambr.view==2 && ambr.page==6;}
static int amb_compass_pick(void){return ambr.proposal!=255 && (!ambr.view || amb_compass_page());}
static compass_stop_t *compass_past(int offset)
{
    return compass_stops+(travel.head+5+offset)%5;
}
static compass_move_t compass_current(void)
{
    compass_move_t m={.chord=amb.chord};
    if(travel.ready){
        m.stage=reprise.stage;m.tone=travel.harmony;m.walk=travel.walk;
        m.light=journey.light;m.energy=journey.energy;m.palette=journey.palette;
        m.movement=journey.movement;m.echo=journey.echo;m.direction=travel.direction;
    }
    return m;
}
static unsigned compass_advance(compass_move_t *m,unsigned n,int automatic)
{
    unsigned d=amb_hash((travel.ready?journey.seed:amb.policy.seed)+n*1153u);
    unsigned change=amb_change();
    int range=3+3*change;
    int arc=automatic && change==3;
    if(n>=m->movement || (arc && m->movement-n>18)){
        m->light=(int)(d%25)-12;
        if(!arc)m->energy=(int)((d>>8)%9)-4;
        m->palette=(m->palette+1+((d>>13)%3))&3;
        m->movement=n+(arc?12+((d>>16)%7):24+((d>>16)%33));
        /* A new movement can answer a long bright or dark passage. */
        if(arc && m->tone*m->light>0 && (d&4))m->light=-m->light;
    }
    if(arc){
        /* Give each movement a crest and a quieter landing. Vary the
         * attack, duration and intensity with the sound palette. */
        int left=m->movement-n,peak=5+m->palette;
        int high=3+(m->palette&1);
        int goal=left>=peak?high:clamp((left-peak)*2+high,-4,4);
        m->energy+=clamp(goal-m->energy,-2,1+(left>=peak+3 && m->energy<0));
    }
    int toward=clamp(m->light,-range,range)-m->tone;
    m->direction=toward<0?-1:toward>0?1:(d&1?1:-1);
    m->tone=clamp(m->tone+m->direction*(change>1?2:1),-range,range);
    unsigned phase=1+(d>>12)%4;
    if(phase==RP_SPACE && ((d&3) || m->energy>1))phase=RP_ANSWER;
    if(phase==RP_LIFT && m->energy< -1)phase=RP_CALL;
    if(arc && m->energy>=3)phase=RP_LIFT;
    if(arc && m->energy<=-2)phase=RP_SPACE;
    if(phase==m->stage)phase=phase==RP_CALL?RP_LIFT:RP_CALL;
    if(automatic && travel.ready && journey.count && n-m->echo>=3 &&
       (d>>17)%100<amb_memory_amount()/3){
        phase=RP_RETURN;m->echo=n;
    }
    m->stage=phase;
    return d;
}
static void compass_project_from(compass_move_t m)
{
    int steps[12],count=amb_scale(amb_pool(),steps);
    for(unsigned i=0;i<4;i++){
        unsigned n=travel.chapter+i+1;
        int tone=m.tone;
        compass_advance(&m,n,1);
        if(m.tone!=tone)m.chord=amb_walk_next(&m.walk,amb.policy.seed+n*31,m.chord,count);
        compass.ahead[i]=m;
    }
}
static void compass_project(void){compass_project_from(compass_current());}
static int compass_protected(const amb_layer_t *l)
{
    return !l->generated || l->role==6 || amb_uta(l) || amb_opera(l) ||
        (l->role==5 && l->patch>=22);
}
static void compass_remember(void)
{
    compass_stop_t *s=compass_past(0);
    s->move=compass_current();s->motif=reprise.cell;
    memcpy(s->style,amb.policy.active,3);
    for(unsigned k=0;k<4;k++){
        const amb_layer_t *l=amb.layer+k;
        s->role[k]=compass_protected(l)?255:l->role;
        s->patch[k]=l->patch;s->mode[k]=l->mode;s->density[k]=l->density;
        s->trim[k]=through_seats[k].trim;
    }
    travel.head=(travel.head+1)%5;
    if(travel.past<4)travel.past++;
}
static compass_stop_t *compass_return(void){return compass_past(travel.jump-1);}
static void compass_restore(void)
{
    const compass_stop_t *s=compass_return();
    for(unsigned k=0;k<4;k++){
        const amb_layer_t *l=amb.layer+k;
        uint8_t role=s->role[k],patch=s->patch[k];
        if(role==255 || !reprise_available(k) || compass_protected(l) ||
           (l->role==role && l->patch==patch))continue;
        amb_layer_t *v=travel.origin+k;
        if(v->role!=role || v->patch!=patch){
            *v=*l;amb_fill_patch(v,amb.key,k,role,patch);
            v->mode=s->mode[k];v->density=s->density[k];
        }
        reprise.home_trim[k]=s->trim[k];
        through_seats[k].from_role=l->role;through_seats[k].from_patch=l->patch;
        travel.pending_layers|=1u<<k;
    }
    reprise.back=1;
}
