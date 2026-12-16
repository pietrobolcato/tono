/* SPDX-License-Identifier: GPL-3.0-only
 * Live HOME arrangement. Musical time drives colour and harmony independently
 * of encoder speed. The piece itself holds the audible edits, so SAVE captures
 * the current arrangement and recall starts a fresh performance from it. */
typedef struct {
    int8_t x,y,from_x,from_y,tone,energy,density,old_density;
    uint8_t length,arrived,exact;
    volatile uint8_t left;
} explore_t;
static struct {
    volatile int32_t wanted;
    int32_t harmony;
    int8_t colour;
    uint8_t ready, paused;
    int16_t origin_macro[4][4], origin_clip, origin_echo_colour;
    amb_layer_t origin[4];
    uint8_t guarded_layers, head, past, edited;
    int8_t jump;
    uint8_t pending_layers, previous_sound[4];
    int8_t direction;
    uint32_t chapter, focused_chapter[4], focused_role[4], focused_moves[4];
    amb_walk_t walk;
    explore_t aim;
} travel __attribute__((section(".pool")));

typedef struct {
    uint8_t count,notes[3],offset[3],accent[3],visited;
} amb_cell_t;
enum { RP_HOME,RP_CALL,RP_ANSWER,RP_LIFT,RP_SPACE,RP_RETURN };
static const char *const reprise_names[]={"Opening","Departure","Answer","Gathering","Breath","Revisit"};
static struct {
    uint8_t stage,next,away,home[3];
    amb_cell_t cell,opening[4];
    uint32_t first[4];
    uint8_t player,answered,borrowed,back;
    uint8_t home_trim[4];
    uint32_t bar;
#ifdef REPRISE_PREVIEW
    unsigned answers;
#endif
} reprise;

/* The archive follows the performance. Only a song's present arrangement
 * is saved. A new performance starts collecting its own phrases. */
static struct {
    amb_cell_t phrases[8];
    uint16_t heard[10]; /* patch + role, across all players */
    uint32_t last[4],swap,role,scene,movement,echo,seed,depart;
    int8_t light,energy;
    uint8_t palette;
    uint8_t count,head,written,recall,scene_pending,role_due;
} journey __attribute__((section(".pool")));
static void journey_scene(void);

enum { TIMING_MOVEMENT, TIMING_HANDOFFS };
static uint8_t timing_tab;
static const char *const timing_names[]={"Movement","Handoffs"};
static uint32_t role_serial;
static void amb_stop_automatic_changes(void)
{
    journey.scene_pending=journey.role_due=0;
    amb_paused_rhythm_bar=ambr.step/16;
    travel.paused=1;travel.aim.left=travel.aim.density=travel.aim.exact=0;
    travel.pending_layers=travel.jump=0;
    amb_notices.tail=amb_notices.head;
    amb_notices.showing=0;
}
static unsigned amb_travel_guard(void)
{
    unsigned keep=0;
    for(unsigned k=0;k<4;k++)if(!amb.layer[k].generated && amb_controls.manual_arp[k].enabled)
        keep|=1u<<k;
    return keep|((ambr.evolve_open || ambr.evolve_queued)?1u<<ambr.evolve_layer:0)|amb_sound_locks()|(ambr.view==1?1u<<ambr.edit_layer:0);
}
static const char *amb_landscape_name(int position)
{
    if(position<=-12)return "DARK / DRIVEN";
    if(position<=-5)return "SHADOW / GRAIN";
    if(position<0)return "WARM / CLOSE";
    if(position>=12)return "BRIGHT / OPEN";
    if(position>=5)return "LIGHT / AIR";
    return position?"CLEAR / WIDE":"ORIGINAL COLOUR";
}
static unsigned reprise_pattern(unsigned f,unsigned previous);
static void amb_travel_rebase(unsigned k);
#include "amb_throughline.h"
static void amb_landscape_start(void)
{
    memset(through_seats,0,sizeof through_seats);
    memset(&reprise,0,sizeof reprise);
    memset(&journey,0,sizeof journey);
    journey.written=15;
    /* Several scores can be voiced from the same recipe. Bring the
     * actual instrumentation and the player's start time into this run. */
    journey.seed=amb_hash(amb.policy.seed+fm1_ms+amb.key*769u+amb.global[G_BPM]);
    for(unsigned k=0;k<4;k++){
        const amb_layer_t *l=&amb.layer[k];
        expression[k].source=amb_expression_sound(l);
        journey.seed=amb_hash(journey.seed+31u*l->patch+l->notes[0]+257u*l->base[P_ATK]);
    }
    journey.scene=2;
    reprise.bar=ambr.step>>4;
    memcpy(reprise.home,amb.policy.active,sizeof reprise.home);
    memcpy(travel.origin,amb.layer,sizeof travel.origin);
    for(unsigned k=0;k<4;k++)for(unsigned j=0;j<4;j++)
        travel.origin_macro[k][j]=amb.layer[k].macro[j];
    travel.origin_clip=amb.global[G_CLIP];travel.origin_echo_colour=amb.global[G_DCOLOR];
    travel.ready=1;
}
static int amb_colour_offset(unsigned role,unsigned knob,int colour)
{
    /* colour is four ticks per detent. SAMPLE's first macro controls pitch. */
    if(knob==0)return role==6?0:-colour/2;
    if(knob==1)return role==4?-colour/4:colour/6;
    if(knob==2)return role==4?-colour/5:role==5?-colour/3:colour/5;
    return colour/2;
}
static int amb_landscape_value(int current,int16_t *base,int old_offset,int next_offset,int lo,int hi)
{
    if(current!=clamp(*base+old_offset,lo,hi))*base=current-old_offset;
    return clamp(*base+next_offset,lo,hi);
}
static void amb_landscape_colour(int stopped)
{
    int position=travel.wanted;
    int distance=position<0?-position:position;
    int tone=clamp(distance,0,18)*4;
    if(distance>18){
        int phase=(distance-18)%16;
        tone=72+(phase<8?phase:16-phase)*2;
    }
    int old=travel.colour,delta=(position<0?-tone:tone)-old;
    travel.guarded_layers|=amb_travel_guard();
    if(!delta)return;
    int next=old+(stopped?delta:clamp(delta,-2,2));
    for(unsigned k=0;k<4;k++)for(unsigned j=0;j<4;j++){
        amb_layer_t *l=&amb.layer[k];
        int offset=amb_colour_offset(l->role,j,old);
        /* An intervening live knob edit becomes the new local starting value. */
        int next_offset=amb_colour_offset(l->role,j,next);
        if(travel.guarded_layers&(1u<<k))travel.origin_macro[k][j]=l->macro[j]-next_offset;
        else l->macro[j]=amb_landscape_value(l->macro[j],&travel.origin_macro[k][j],offset,next_offset,0,127);
    }
    amb.global[G_CLIP]=amb_landscape_value(amb.global[G_CLIP],&travel.origin_clip,-old/2,-next/2,GP[G_CLIP].min,GP[G_CLIP].max);
    amb.global[G_DCOLOR]=amb_landscape_value(amb.global[G_DCOLOR],&travel.origin_echo_colour,old/2,next/2,GP[G_DCOLOR].min,GP[G_DCOLOR].max);
    travel.colour=next;
}
static void amb_travel_rebase(unsigned k)
{
    if(!travel.ready)return;
    /* A deliberate edit takes precedence over older instrumentation. */
    for(unsigned i=0;i<NELEM(compass_stops);i++)compass_stops[i].role[k]=255;
    travel.edited|=1u<<k;journey.last[k]=travel.chapter;
    expression[k].source=amb_expression_sound(amb.layer+k);
    travel.origin[k]=amb.layer[k];

    {
        reprise.away&=~(1u<<k);travel.pending_layers&=~(1u<<k);
        through_seats[k]=(through_seat_t){0};
        reprise.home_trim[k]=0;
    }
}

static void amb_landscape_apply(unsigned k,const amb_layer_t *sound)
{
    amb_layer_t *l=&amb.layer[k];
    amb_fresh_sound(k);
    int mute=l->base[P_MUTE];
    if(l->role!=sound->role){l->role=sound->role;l->mode=sound->mode;l->density=sound->density;}
    memcpy(l->base,sound->base,sizeof l->base);l->patch=sound->patch;l->engine=sound->engine;
    l->base[P_MUTE]=mute;
    memcpy(l->macro,sound->macro,sizeof l->macro);
    l->lfo_dest=sound->lfo_dest;l->lfo_depth=sound->lfo_depth;
    if(!ambr.handoff[k])amb_apply_patch(k);
}

static void amb_replace_role(unsigned k,unsigned role,unsigned patch)
{
    amb_layer_t *l=&amb.layer[k];
    amb_layer_t next={0};
    next.mode=role==0?3:2;next.speed=1;next.density=35;next.follow=100;
    unsigned donor=0;
    while(donor<4 && amb_reset_piece.layer[donor].role!=role)donor++;
    if(donor<4)next=amb_reset_piece.layer[donor];
    amb_fill_patch(&next,amb.key,k,role,role==6?0:patch);
    if(role==6)next.base[P_E0]=amb_sample_source(patch);
    if(!ambr.loading && !ambr.evolve_queued && travel.ready){
        travel.origin[k]=*l;reprise.home_trim[k]=through_seats[k].trim;
        journey.role=journey.last[k]=journey.swap=travel.chapter;
        reprise_voice(k,&next);
        through_seats[k]=(through_seat_t){0};
        reprise.away|=1u<<k;reprise.borrowed=1;
        travel.pending_layers&=~(1u<<k);
        return;
    }
    amb_landscape_apply(k,&next);
    l->generated=1;l->speed=next.speed;l->follow=next.follow;
    l->swing=next.swing;l->fill=next.fill;l->mutation=next.mutation;
    amb_base_revision[k]++;
    ambr.recent_valid[k]=0;travel.previous_sound[k]=0;
    travel.pending_layers&=~(1u<<k);amb_travel_rebase(k);
}
/* One role-lane event, targeted at a particular seat in the ensemble. */
static unsigned amb_role_options(unsigned k)
{
    unsigned used=1u<<amb.layer[k].role,foundation=0,lines=0;
    for(unsigned j=0;j<4;j++)if(j!=k){
        used|=1u<<amb.layer[j].role;
        /* An explicit Echo or Answer still needs a pitched caller. */
        if((amb_controls.reply[j]&7)==k+1)used|=1u<<5;
        if(!amb.layer[j].base[P_MUTE] && amb.layer[j].level && !(ensemble_stop_mask&(1u<<j))){
            if(amb.layer[j].role<2)foundation=1;
            if(amb.layer[j].role<3 || amb.layer[j].role==7)lines++;
        }
    }
    /* Keep a bed and at least two pitched lines under a new Texture.
     * Let an existing Texture come back into the pitched ensemble. */
    if(lines<2 || (!ambr.evolve_open && journey.energy>1))used|=1u<<5;
    return (foundation?255u:3u)&~used;
}
static int amb_role_proposal(unsigned k,unsigned dice,uint8_t *role,uint8_t *patch)
{
    if(amb.layer[k].role==6 && amb.layer[k].base[P_E0]==AMB_MIC_SOURCE)return 0;
    unsigned options=amb_role_options(k);
    {
        /* A different chair still has to be able to play the line. */
        options&=(1u<<0)|(1u<<1)|(1u<<2)|(1u<<5)|(1u<<7);
        if(amb.layer[k].role==1 || (amb.layer[k].role!=5 && amb.layer[k].mode==3))options&=3;
        else options&=~(1u<<1);
    }
    for(unsigned n=0;n<8;n++){
        unsigned r=(dice+n)&7;
        if(!(options&(1u<<r)))continue;
        /* A fresh role starts with a foundation from the standard bank; larger
         * specialised voices are authored explicitly in the song. */
        *role=r;*patch=r==6?amb_sample_source((dice>>16)%13):amb_playable_patch(r,(dice>>8)%amb_playable_patch_count(r));
        if(r!=6){
            if(r<2)*patch=(dice>>8)%amb_bank[r].count;
            /* Start with an airy texture. Two pieces that share a rhythm
             * seed can have very different voicings and palette targets. */
            if(r==5)*patch=amb_hash((travel.ready?journey.seed:dice)+travel.chapter*37u+k)%12;
            amb_layer_t voice=amb.layer[k];
            through_seat_t fresh={0};
            amb_fill_patch(&voice,amb.key,k,r,*patch);
            voice.generated=1;
            *patch=through_choose(k,travel.direction,dice,&voice,&fresh);
        }
        return 1;
    }
    return 0;
}
static void amb_change_role(void)
{
    unsigned serial=role_serial,dice=amb_hash(amb.policy.seed+serial);
    if(amb_change()==3 && (dice&8))
        dice=(dice&~7u)|(journey.energy<0?5u:2u);
    if(ambr.solo>=0)return;
    for(unsigned i=0;i<4;i++){
        unsigned k=(serial+i)&3;
        amb_layer_t *l=&amb.layer[k];
        if(!reprise_available(k) || compass_protected(l) ||
             ((journey.last[k] || (travel.edited&(1u<<k))) && travel.chapter-journey.last[k]<8) ||
             l->role==3 || l->role==4 || amb_play_mode(k)==AMB_ARP || amb_controls.reply[k])continue;
        if((amb_travel_guard()&(1u<<k)) || l->base[P_MUTE] || ambr.handoff[k] || ambr.fade_slot[k] ||
           (l->role==6 && l->base[P_E0]==AMB_MIC_SOURCE))continue;
        uint8_t role,patch;
        if(amb_role_proposal(k,dice,&role,&patch)){
            unsigned before=l->role;amb_replace_role(k,role,patch);amb_auto_event(AUTO_ROLE,k,before,role);return;
        }
    }
}
/* Keep a line running while another one rests. During Journey
 * change one family at a time, without multiplying long shared rests.
 * Explicit Generate choices and whole recipes keep their own silences. */
static unsigned reprise_pattern(unsigned f,unsigned previous)
{
    /* Garden already schedules rests. Avoid a second gate there, and
     * give Call Answer and Drift Shift a clock that carries the line. */
    static const uint8_t rhythm[]={1,3,6,2,0,5,8};
    static const uint8_t phrase[]={0,2,AMB_LOCKED,AMB_DRIFT,AMB_MARKOV,5,4};
    static const uint8_t interplay[]={0,1,3};
    const uint8_t *a=amb.policy.active;
    unsigned open=!a[1] || a[1]>=AMB_ACID_PHRASE;
    unsigned dice=amb_hash(amb.policy.seed+travel.chapter);
    const uint8_t *choices;
    unsigned count;
    if(f==0){
        choices=rhythm;
        count=open?NELEM(rhythm):3; /* Euclidean, Polyrhythm or Broken */
    }else if(f==1){
        choices=phrase;
        int steady=a[0]==1 || a[0]==3 || a[0]==6;
        count=a[0]==8?5:steady?NELEM(phrase):6;
    }else{
        choices=interplay;
        count=open?NELEM(interplay):2; /* Blend or Stagger */
    }
    /* An occasional familiar groove can accompany a returning motif. */
    unsigned home=reprise.home[f];
    if(reprise.stage==RP_RETURN && amb_memory_amount() && home!=previous &&
       ((dice&1) || ((travel.chapter+2)/6)%3==0)){
        if(f==1 && home==AMB_ACID_PHRASE)return home;
        for(unsigned i=0;i<count;i++)if(choices[i]==home)return home;
    }
    unsigned choice=0,best=0;
    for(unsigned i=0;i<count;i++)if(choices[i]!=previous){
        unsigned weight=amb_hash(dice+choices[i]);
        if(weight>=best){choice=choices[i];best=weight;}
    }
    return choice;
}
/* One clock owns the changes. Let an outgoing voice finish first. */
static void amb_ensemble_downbeat(void)
{
    if(!amb_walk_value(0) || !travel.ready || travel.paused)return;
    if(journey.scene_pending && !(ambr.step%64) && !ambr.generate_queued && !amb_tail_any()){
        journey.scene_pending=0;journey.swap=travel.chapter;
        if(amb_change()>=2)journey_scene();
    }
    if(!journey.scene_pending && amb_notices.travel && reprise.bar==ambr.step/16 &&
       journey.role_due && amb_change()>=2 && !reprise.borrowed && !amb_tail_any()){
        journey.role_due=0;role_serial++;
        amb_change_role();
    }
}

static unsigned amb_chapter_sound(unsigned k,unsigned role,int direction,unsigned chapter,unsigned current,unsigned previous)
{
    static const uint8_t voices[8][2][4]={
        {{5,15,20,9},{18,22,17,8}},{{3,13,6,8},{9,12,5,2}},
        {{8,5,2,7},{13,14,11,10}},{{7,6,0,3},{1,10,8,9}},
        {{5,4,6,0},{2,8,7,1}},{{10,7,5,3},{12,15,2,1}},{{3,19,5,11},{4,6,2,8}},{{0,2,3,5},{1,4,2,0}}
    };
    const uint8_t *choices=voices[role][direction>0];
    unsigned index=amb_hash(amb.policy.seed+chapter*37+k)&3;
    while(choices[index]==current || choices[index]+1==previous)index=(index+1)&3;
    return choices[index];
}
static unsigned amb_travel_chord(amb_walk_t *walk)
{
    if(travel.wanted==travel.harmony)return amb.chord;
    int scale[12],count=amb_scale(amb_pool(),scale);
    return amb_walk_next(walk,amb.policy.seed+travel.chapter*31,amb.chord,count);
}
static int amb_landscape_bar(void)
{
    travel.guarded_layers|=amb_travel_guard();
    travel.pending_layers&=~travel.guarded_layers;
    reprise_commit(song.playing);
    if(travel.jump){
        if(travel.jump<0){
            const compass_stop_t *s=compass_return();
            for(unsigned f=0;f<3;f++)if(amb.policy.pending[f]==255)
                amb_policy_choose(&amb.policy,f,s->style[f],0);
            if(s->motif.count)reprise.cell=s->motif;
        }
        travel.walk=compass_target.walk;
        amb.chord=compass_target.chord;travel.harmony=travel.wanted;
        travel.jump=0;amb_revoice();ambr.dirty=1;
        return 1;
    }
    if(travel.aim.left)return 1;
    if(travel.wanted==travel.harmony)return 0;
    amb.chord=amb_travel_chord(&travel.walk);

    amb_revoice();travel.harmony=travel.wanted;
    return 1;
}
static void amb_landscape_turn(int delta)
{
    if(travel.aim.left)return;
    ambr.loading=1;
    travel.paused=0;
    if(!travel.ready)amb_landscape_start();
    if(!amb_notices.travel)journey.scene_pending=0;
    travel.guarded_layers=(uint8_t)amb_travel_guard();
    if(delta){
        if(travel.aim.arrived)travel.aim.arrived=2; /* follow subsequent Auto moves */
        travel.aim.exact=0;
        compass_remember();reprise_plan(!amb_notices.travel && delta<0);
    }
    travel.pending_layers&=~travel.guarded_layers;
    if(!song.playing){amb_landscape_colour(1);amb_landscape_bar();}
    ambr.dirty=1;
    ambr.loading=0;
}

/* Predict the next orchestration event that belongs to this seat. */
static void amb_evolution_preview(void)
{
    unsigned k=ambr.evolve_layer;
    amb_layer_t *l=&amb.layer[k];
    ambr.evolve_role=l->role;
    ambr.evolve_destination=ambr.evolve_chapter+1;
    ambr.evolve_patch=through_sound(k,ambr.evolve_direction,ambr.evolve_destination);
}
static void amb_commit_evolution(void)
{
    if(!ambr.evolve_queued)return;
    unsigned k=ambr.evolve_layer,role=ambr.evolve_role,patch=ambr.evolve_patch;
    amb_layer_t *l=&amb.layer[k];
    if(ambr.evolve_mode){
        if(role<8 && (amb_role_options(k)&(1u<<role))){
            travel.focused_role[k]++;
            amb_replace_role(k,role,patch);
        }
        else amb_say("Ensemble changed / try again");
    }else{
        travel.focused_moves[k]++;
        travel.previous_sound[k]=(role==6?l->base[P_E0]:l->patch)+1;
        through_handoff(k,patch);
        travel.focused_chapter[k]=ambr.evolve_destination;
        amb_travel_rebase(k);
    }
    ambr.evolve_open=ambr.evolve_queued=0;ambr.dirty=1;
}
