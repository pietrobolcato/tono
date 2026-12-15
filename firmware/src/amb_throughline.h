/* SPDX-License-Identifier: GPL-3.0-only */
/* Forgotten Memory uses Throughline’s measured patch colours and level calibration. */
#include "amb_through_levels.h"
/* The extended pad/drone slots follow these measured factory banks. */
_Static_assert(NELEM(through_level_0)==NELEM(amb_pad_patches) && NELEM(through_colour_0)==NELEM(through_level_0), "pad calibration");
_Static_assert(NELEM(through_level_1)==NELEM(amb_drone_patches) && NELEM(through_colour_1)==NELEM(through_level_1), "drone calibration");
_Static_assert(NELEM(through_level_2)==NELEM(amb_bells_patches) && NELEM(through_colour_2)==NELEM(through_level_2), "bells calibration");
_Static_assert(NELEM(through_level_3)==NELEM(amb_bass_patches) && NELEM(through_colour_3)==NELEM(through_level_3), "bass calibration");
_Static_assert(NELEM(through_level_4)==NELEM(amb_drums_patches) && NELEM(through_colour_4)==NELEM(through_level_4), "drums calibration");
_Static_assert(NELEM(through_level_7)==NELEM(amb_lead_patches) && NELEM(through_colour_7)==NELEM(through_level_7), "lead calibration");
_Static_assert(NELEM(through_level_5)==22 && NELEM(through_colour_5)==22 && NELEM(amb_texture_patches)>=22, "texture calibration");
static int through_abs(int n){return n<0?-n:n;}
typedef struct {
    uint8_t count, recent[5];
    uint8_t attack, colour, release, origin, last, role;
    int16_t distance_q6;
    uint8_t trim, depth, next, from_role, from_patch;
    uint32_t entrance;
} through_seat_t;
static through_seat_t through_seats[4];

static int through_register(const amb_layer_t *l,int *onsets,int *span)
{
    int count=0,sum=0,low=128,high=0;
    if(!l->generated)for(unsigned i=0;i<16;i++)if(l->notes[i]){
        int n=l->notes[i];count++;sum+=n;
        if(n<low)low=n;
        if(n>high)high=n;
    }
    *onsets=count;*span=count?high-low:0;
    int base=count?sum/count:l->role==3?38:l->role==2 || l->role==7?70:56;
    return base+l->base[P_TRANS];
}

static __attribute__((noinline,minsize)) int through_choose(unsigned k,int direction,unsigned chapter,const amb_layer_t *l,through_seat_t *seat)
{
    unsigned role=l->role;
    if(role==6)return l->base[P_E0];
    if(amb_uta(l) || amb_opera(l) || (role==5 && l->patch>=22))return l->patch;
    if(!l->generated && role<2 && l->patch>=amb_bank[role].count)return l->patch;
    unsigned bank=role==7?NELEM(amb_lead_patches):amb_bank[role].count;
    if(seat->count && (seat->last!=l->patch || seat->role!=role))seat->count=0;
    if(!seat->count){
        seat->origin=l->patch;seat->role=role;seat->release=l->base[P_REL];
        seat->attack=l->base[P_ATK];
        seat->colour=amb_recipe(role,l->patch)->color;
    }
    int count,span,reg=through_register(l,&count,&span);
    int bed=role==1 || (role==0 && (count?count<=2 && span<=5 && reg<54:l->mode==3 || seat->attack>=64));
    int melody=(role==0 || role==7 || role==2) && !bed;
    int target=bed?(seat->attack+180)/3:melody?clamp(seat->attack,2,35):seat->attack;
    int colour=clamp(seat->colour+direction*8-(bed && reg<54?14:0),20,108);
    unsigned measured=role==5?22:bank;
    int registers[4],vocals=0;
    for(unsigned j=0;j<4;j++){int onsets,width;const amb_layer_t *other=&amb.layer[j];
        registers[j]=through_register(other,&onsets,&width);
        if(k!=j && !other->base[P_MUTE] && !(ensemble_stop_mask&(1u<<j)) && other->level && other->engine==ENGI_VOICE && other->role==0 && other->patch>=amb_bank[0].count)vocals++;
    }
    /* A singer's generated answering line can take a short instrumental
     * solo. Keep the same history and collision checks as the other seats. */
    int solo=vocals && !role && l->generated && l->mode!=3;
    int best=-100000;unsigned choice=l->patch;
    for(unsigned n=0;n<bank;n++){
        if(n==l->patch || (role==5 && (n>=22 || n!=amb_texture_current(n))))continue;
        const amb_recipe_t *r=amb_recipe(role,n);
        /* A tuned bass, kit or close-miked keyboard shouldn't acquire
         * vowel formants, extra chord notes or a piercing resonator. */
        if((role==2 && r->engine==0) || (role==3 && r->engine==5) ||
           (r->engine==ENGI_AMB_A22 && r->preset==15) ||
           (bed && (r->engine==3 || r->engine==7 || (role==0 && n>=AMB_PAD_LOWER_CHOIR))))continue;
        int attack=r->engine==ENGI_AMB_A22?ENGINES[r->engine]->presets[r->preset].env[0]:r->attack;
        int score=-2*through_abs(attack-target)-through_abs((int)r->color-colour);
        if(seat->origin<measured){
            const uint8_t *brightness=through_colours[role];
            int desired=brightness[seat->origin]+direction*(seat->count<2?2:6);
            /* Keep ordinary neighbours eligible. Dampen only conspicuous jumps. */
            if(count)score-=2*clamp(through_abs(brightness[n]-desired)-7,0,63);
            score-=5*through_abs(through_levels[role][seat->origin]-through_levels[role][n]);
        }
        /* In a bass register vowel formants compete with the note itself.
         * A held pad next to another sustained voice needs a quieter colour. */
        if(bed && reg<55 && (r->engine==5 || (role==0 && n>=AMB_PAD_LOWER_CHOIR)))score-=150;
        if(melody && count && r->engine==ENGI_AMB_A22 && r->preset>=8 && seat->count<2)score-=65;
        if(vocals && seat->origin<measured){
            int brighter=(int)through_colours[role][n]-through_colours[role][seat->origin];
            score-=4*clamp(brighter-3,0,40);
            if(role==3 && r->engine==ENGI_AMB_A22 && r->preset>=8)score-=60;
        }
        if(vocals && reg>=48 && reg<=78){
            /* A singer and its reply leave less headroom for the two
             * instruments sounding at once during a crossfade. */
            if(r->engine==ENGI_FM6 || r->engine==ENGI_AMB_SAMPLE ||
               (vocals>1 && r->engine==ENGI_AMB_A22))score-=130;
            if(r->engine==ENGI_VOICE || r->engine==7)score-=85;
            if(r->color>88 && r->release>80)score-=30;
        }
        if(melody && attack>54)score-=100;
        if(bed && attack<38)score-=100;
        if(solo){
            /* Bow, breath, electric keys and warm sustained colours. */
            if(n>22 || !((1u<<n)&((1u<<4)|(1u<<7)|(1u<<13)|(1u<<14)|(1u<<17)|(1u<<18)|
                         (1u<<19)|(1u<<20)|(1u<<21)|(1u<<22))))continue;
            score=n>=19?40:0;
        }
        for(unsigned j=0;j<4;j++)if(k!=j && !(ensemble_stop_mask&(1u<<j)) && !amb.layer[j].base[P_MUTE] && amb.layer[j].level && (ambr.solo<0 || ambr.solo==(int)j)){
            const amb_layer_t *other=&amb.layer[j];
            if(role==other->role && n==other->patch)score-=80;
            if(through_abs(reg-registers[j])<14){
                if(r->engine==other->engine)score-=34;
                if(bed && other->base[P_REL]>95 && r->color>80)score-=35;
            }
        }
        for(unsigned j=0;j<NELEM(seat->recent) && j<seat->count;j++)
            if(seat->recent[j]==n)score-=175-22*(int)j;
        unsigned h=amb_hash(amb.policy.seed+chapter*1153u+k*281u+n*37u);
        score+=(int)(h%(seat->count<2?54u:92u));
        if(score>best){best=score;choice=n;}
    }
    return choice;
}
static int through_sound(unsigned k,int direction,unsigned chapter)
{
    return through_choose(k,direction,chapter,&amb.layer[k],&through_seats[k]);
}
/* Changing the instrument must not load a new insert chain. Move only the
 * oscillator, voicing and envelope. EQ, both LFOs, room, space, grain, pan,
 * the step editor and running phrase clocks stay with the player. */
static int reprise_tied(unsigned k)
{
    const amb_layer_t *l=&amb.layer[k];
    /* Routes 4..11 address engine-specific controls. */
    return (l->lfo_depth && (unsigned)(l->lfo_dest-4)<8) ||
        (amb_controls.second[k].depth && (unsigned)(amb_controls.second[k].dest-4)<8);
}
static void reprise_voice(unsigned k,const amb_layer_t *v)
{
    amb_layer_t *l=&amb.layer[k];
    amb_sound_change(k);
    if(l->role!=v->role){l->role=v->role;l->mode=v->mode;l->density=v->density;}
    l->patch=v->patch;l->engine=v->engine;
    memcpy(l->base+P_E0,v->base+P_E0,8*sizeof *l->base);
    memcpy(l->base+P_ATK,v->base+P_ATK,5*sizeof *l->base);
    l->base[P_LN6]=v->base[P_LN6];l->base[P_LN7]=v->base[P_LN7];
    l->base[P_FCUT]=v->base[P_FCUT];
    l->base[P_VOICE]=v->base[P_VOICE];
    ambr.recent_valid[k]=0;
    if(!ambr.handoff[k])amb_apply_patch(k);
    amb_base_revision[k]++;
}
static void through_handoff(unsigned k,unsigned choice)
{
    amb_layer_t *l=&amb.layer[k];through_seat_t *seat=&through_seats[k];
    unsigned role=l->role;
    if(role==6 || choice==l->patch || reprise_tied(k))return;
    for(unsigned i=NELEM(seat->recent)-1;i;i--)seat->recent[i]=seat->recent[i-1];
    seat->recent[0]=choice;if(seat->count<255)seat->count++;
    amb_layer_t v=*l;
    amb_fill_patch(&v,amb.key,k,role,choice);
    if(role!=4 && role!=5){
        if(v.engine!=ENGI_AMB_SAMPLE)v.base[P_ATK]=(7*v.base[P_ATK]+seat->attack)/8;
        v.base[P_REL]=(3*v.base[P_REL]+seat->release)/4;
    }
    /* Leave the original filter sweep on synth voices. Acoustic
     * recordings need their own cutoff to make the attacks speak. */
    if(v.engine!=ENGI_AMB_SAMPLE)v.base[P_FCUT]=l->base[P_FCUT];
    /* Changing timbre must not turn a single line into a stack of voices. */
    if(amb.policy.active[1]==AMB_COUNTERPOINT)v.base[P_VOICE]=travel.origin[k].base[P_VOICE];
    reprise_voice(k,&v);
    reprise.away|=1u<<k;
    /* Trim only the sounding track, never the stored or displayed fader. */
    unsigned measured=role==5?22:role==7?NELEM(amb_lead_patches):amb_bank[role].count;
    if(seat->origin<measured && choice<measured){
        int difference=through_levels[role][choice]-through_levels[role][seat->origin];
        seat->trim=clamp(2*(difference-3),0,48);
    }
    seat->last=choice;
}

static int reprise_available(unsigned k)
{
    const amb_layer_t *l=&amb.layer[k];
    return !((amb_travel_guard()|ensemble_stop_mask)&(1u<<k)) && ambr.solo<0 &&
        l->level && !l->base[P_MUTE] && !reprise_tied(k);
}
/* Leave the first two visits to the current players. After that a fresh
 * role can enter on alternate visits, as in the long listening takes. */
static int reprise_roam_role(void)
{
    return reprise.trips && !(reprise.trips&1) && amb_roam_lane(1);
}
/* Panel clock. A left turn ends the current excursion early. */
static void reprise_plan(int back)
{
    travel.chapter++;
    unsigned phase=back?RP_RETURN:(reprise.stage+1)%NELEM(reprise_names);
    reprise.next=phase;
    reprise.back=back;
    travel.pending_layers=0;
    if(phase==RP_RETURN){
        travel.pending_layers=reprise.away;
        return;
    }
    if(!phase || phase==RP_SPACE)return;
    /* Keep the melodic clock independent of the sound changes. One
     * automatic guest at Gathering. K1 decides who stays at Returning. */
    if(amb_notices.travel && amb.policy.active[1]==AMB_COUNTERPOINT &&
       (phase!=RP_LIFT || reprise.away))return;
    if(phase==RP_LIFT && (amb_lane_value(1,0) || (amb_notices.travel && reprise_roam_role())))return;
    unsigned start=amb_hash(amb.policy.seed+travel.chapter)&3;
    for(unsigned i=0;i<4;i++){
        unsigned k=(start+i)&3;
        const amb_layer_t *l=&amb.layer[k];
        if((reprise.away&(1u<<k)) || !reprise_available(k) || l->role==6 || l->role==3 || l->role==4 ||
           amb_uta(l) || amb_opera(l) || (l->role==5 && l->patch>=22))continue;
        through_seat_t *s=&through_seats[k];
        s->from_role=l->role;s->from_patch=l->patch;
        s->next=through_sound(k,travel.direction,travel.chapter);
        if(s->next!=l->patch){travel.pending_layers=1u<<k;return;}
    }
}
/* Only a completed visit can establish a new home. No retrigger, gain
 * reset or discarded timbre history when we keep a guest. */
static void reprise_settle(void)
{
    unsigned mode=amb_memory_mode(),trip=reprise.trips++;
    if(mode==MEM_RETURN)return;
    if(mode==MEM_ROAM || !(trip&1)){
        for(unsigned j=0;j<4;j++){
            unsigned k=(j+travel.chapter)&3,bit=1u<<k;
            if(!(travel.pending_layers&bit) || !reprise_available(k))continue;
            travel.origin[k]=amb.layer[k];
            reprise.home_trim[k]=through_seats[k].trim;
            reprise.away&=~bit;travel.pending_layers&=~bit;
            if(mode==MEM_KEEP)break;
        }
    }
    /* Change just the grid. A queued choice, a break or a dedicated
     * pattern clock wins. Keep the phrase (including Counterpoint) intact. */
    if(amb_roam_lane(0) && !calm.active && !ambr.generate_queued &&
       !ambr.gen_edit[0] && amb.policy.pending[0]==255){
        /* Counterpoint starts with the three auditioned grids. Afterwards
         * choose by the current phrase, as for other starting arrangements. */
        static const uint8_t rhythm[]={1,0,3};
        unsigned old=amb.policy.active[0],next=old;
        if(amb.policy.active[1]==AMB_COUNTERPOINT && trip<NELEM(rhythm))next=rhythm[trip];
        if(next==old)next=reprise_pattern(0,old);
        amb_policy_choose(&amb.policy,0,next,0);
        amb_auto_event(AUTO_RHYTHM,0,old,next);
    }
}
/* Downbeat, not panel time. Even a very fast clock cannot stack four tails. */
static void reprise_commit(int playing)
{
    if(reprise.stage!=reprise.next){
        reprise.stage=reprise.next;
        if(reprise.stage==RP_RETURN && !reprise.back)reprise_settle();
        if(travel.indicator)travel.turned_ms=fm1_ms;
        reprise.bar=ambr.step>>4;reprise.answered=reprise.borrowed=0;
        ambr.dirty=1;
    }
    unsigned home=reprise.stage==RP_RETURN;
    if(playing && amb_tail_any())return;
    for(unsigned j=0;j<4;j++){
        unsigned k=(j+travel.chapter)&3,bit=1u<<k;
        if(!(travel.pending_layers&bit))continue;
        if(ambr.handoff[k] || ambr.fade_slot[k])continue;
        through_seat_t *s=&through_seats[k];
        amb_layer_t *l=&amb.layer[k];
        travel.pending_layers&=~bit;
        if(!reprise_available(k)){
            /* A stop, mute or solo may be temporary. Leave it alone. */
            continue;
        }
        unsigned before=l->patch;
        if(home){
            reprise_voice(k,&travel.origin[k]);
            reprise.away&=~bit;s->trim=reprise.home_trim[k];s->last=l->patch;
        }else{
            if(l->role!=s->from_role || before!=s->from_patch)continue;
            through_handoff(k,s->next);
        }
        /* A rest can leave no outgoing voice to crossfade. Ease that
         * exposed arrival in as well, without touching the saved gain. */
        if(playing && amb.policy.active[1]==AMB_COUNTERPOINT && !amb_fading_in(k) && !ambr.handoff[k]){
            s->entrance=ambr.step;
            s->distance_q6=82*64;
        }
        if(amb_notices.travel)amb_auto_event(AUTO_SOUND,k,before,amb_sound_index(k));
        if(playing)break;
    }
}
/* The rhythm recedes first. The written singers continue on their own
 * syllable clocks, even when they are behind an instrumental answer. */
static void reprise_mix(void)
{
    unsigned phase=reprise.stage,bar=(ambr.step>>4)-reprise.bar;
    unsigned singers=0,other=0;
    for(unsigned k=0;k<4;k++){
        const amb_layer_t *l=&amb.layer[k];
        if(l->base[P_MUTE] || !l->level || (ensemble_stop_mask&(1u<<k)))continue;
        if(amb_opera(l) || amb_uta(l))singers|=1u<<k;
        else if(l->role<3 || l->role==7)other++;
    }
    unsigned solo=4;
    for(unsigned j=0;j<4;j++){
        unsigned i=(j+bar/2+travel.chapter)&3;
        if(singers&(1u<<i)){solo=i;break;}
    }
    for(unsigned k=0;k<4;k++){
        const amb_layer_t *l=&amb.layer[k];
        through_seat_t *s=&through_seats[k];
        int depth=s->trim;
        if(singers&(1u<<k)){
            if(phase && phase!=RP_RETURN){
                depth=k==solo?0:48;
                if(other && (phase==RP_ANSWER || phase==RP_SPACE))
                    depth=k==solo?54:78;
            }
        }else if(phase==RP_SPACE){
            depth+=l->role==4?80:l->role==3?51:l->role==1?14:22;
        }else if(phase==RP_RETURN && (l->role==4 || l->role==3))depth+=21;
        if(reprise.player==k+1)depth=s->trim;
        s->depth=((amb_travel_guard()&(1u<<k)) || ambr.solo>=0)?0:depth;
    }
}
static void reprise_fader(unsigned k,track_t *t)
{
    through_seat_t *s=&through_seats[k];
    int active=!travel.paused && amb_journey_style()==WALK_REPRISE && song.playing;
    int goal=active?clamp(s->depth,0,90)*64:0;
    if(active && s->entrance && amb.policy.active[1]==AMB_COUNTERPOINT){
        unsigned age=ambr.step-s->entrance;
        if(age<10)goal+=((96*64-goal)*(10-age))/11;
        else s->entrance=0;
    }
    int error=goal-s->distance_q6;
    s->distance_q6+=error/128+(error>0)-(error<0);
    int depth=s->distance_q6>>6;
    t->p[P_LEVEL]=(t->p[P_LEVEL]*(96-depth)+48)/96;
}
