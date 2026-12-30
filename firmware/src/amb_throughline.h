/* SPDX-License-Identifier: GPL-3.0-only */
/* Journey uses Throughline’s measured patch colours and level calibration. */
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
    if(!l->generated || amb.policy.active[1]==AMB_COUNTERPOINT)for(unsigned i=0;i<16;i++)if(l->notes[i]){
        int n=l->notes[i];count++;sum+=n;
        if(n<low)low=n;
        if(n>high)high=n;
    }
    *onsets=count;*span=count?high-low:0;
    int base=count?sum/count:l->role==3?38:l->role==2 || l->role==7?70:56;
    return base+l->base[P_TRANS];
}

static void through_prepare(const amb_layer_t *l,through_seat_t *seat)
{
    unsigned role=l->role;
    if(seat->count && (seat->last!=l->patch || seat->role!=role))seat->count=0;
    if(!seat->count){
        seat->origin=l->patch;seat->role=role;seat->release=l->base[P_REL];
        seat->attack=l->base[P_ATK];
        seat->colour=amb_recipe(role,l->patch)->color;
    }
}
static __attribute__((noinline,minsize)) int through_choose(unsigned k,int direction,unsigned chapter,const amb_layer_t *l,through_seat_t *seat)
{
    unsigned role=l->role;
    if(role==6)return l->base[P_E0];
    if(amb_uta(l) || amb_opera(l) || (role==5 && l->patch>=22))return l->patch;
    if(!l->generated && role<2 && l->patch>=amb_bank[role].count)return l->patch;
    unsigned bank=role==7?NELEM(amb_lead_patches):amb_bank[role].count;
    through_prepare(l,seat);
    int count,span,reg=through_register(l,&count,&span);
    int bed=role==1 || (role==0 && (count?count<=2 && span<=5 && reg<54:l->mode==3 || seat->attack>=64));
    int melody=(role==0 || role==7 || role==2) && !bed;
    int target=bed?(seat->attack+180)/3:melody?clamp(seat->attack,2,35):seat->attack;
    int colour=clamp(seat->colour+direction*8+travel.colour/3-(bed && reg<54?14:0),20,108);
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
        if(role==5 && amb.layer[k].role!=5 && n>=12)continue;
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
        if(bed && (r->engine==ENGI_AMB_SAMPLE || r->release<30))score-=90;
        if(reg<49 && role!=3 && (attack<12 || r->color>82))score-=75;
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
        /* During a movement favour a related family of colours. A sound
         * that just left a different layer still counts as recent. */
        if(travel.ready && !solo && role!=4 && role!=5){
            if(journey.palette==1 && r->engine==ENGI_AMB_A22)score+=44;
            if(journey.palette==2 && r->engine==ENGI_AMB_SAMPLE)score+=30;
            if(journey.palette==3 && r->engine!=ENGI_AMB_SAMPLE && r->color<77)score+=40;
            for(unsigned i=0;i<NELEM(journey.heard);i++)
                if(journey.heard[i]==1+role*256+n){score-=94-7*(int)i;break;}
        }
        unsigned h=amb_hash((travel.ready?journey.seed:amb.policy.seed)+chapter*1153u+k*281u+n*37u);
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
    if(travel.ready){
        for(unsigned i=NELEM(journey.heard)-1;i;i--)journey.heard[i]=journey.heard[i-1];
        journey.heard[0]=1+l->role*256+l->patch;
    }
    amb_sound_change(k);
    if(l->role!=v->role){l->role=v->role;l->mode=v->mode;l->density=v->density;}
    l->patch=v->patch;l->engine=v->engine;
    memcpy(l->base+P_E0,v->base+P_E0,8*sizeof *l->base);
    memcpy(l->base+P_ATK,v->base+P_ATK,5*sizeof *l->base);
    l->base[P_LN6]=v->base[P_LN6];l->base[P_LN7]=v->base[P_LN7];
    l->base[P_FCUT]=v->base[P_FCUT];
    /* Each new player brings its own articulation. Keep bass slides,
     * manual lines and the other Change settings under player control. */
    if(amb_change()==3 && amb_walk_value(0) && !expression[k].glide_edit && l->role!=3 && l->generated){
        l->base[P_GLIDE]=v->base[P_GLIDE];
        l->base[P_GLMODE]=v->base[P_GLMODE];
    }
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
/* Slow changes in colour and activity outlive several scenes. Scene
 * changes leave the instruments alone. A single protected downbeat can
 * delay or skip a change, never cause a flurry of catch-up changes. */
#include "amb_compass.h"
static void reprise_plan(int back)
{
    unsigned change=amb_change(),auto_turn=amb_notices.travel;
    travel.chapter+=travel.jump>0?travel.jump:1;
    unsigned n=travel.chapter;
    compass_move_t m=compass_current();
    unsigned d;
    if(travel.jump){
        m=compass_target;d=amb_hash(journey.seed+n*1153u);
        journey.depart=journey.scene_pending=0;
    }else d=compass_advance(&m,n,auto_turn);
#ifdef SYM_DEVICE
    sy_guide_t guide={.word=sy_direction};
    if(auto_turn && !travel.jump && !back && guide.weight && m.stage!=RP_RETURN){
        int a=guide.weight,goal=guide.x*3/2;
        int before=m.tone;
        m.tone=clamp(m.tone+clamp((goal-m.tone)*a/8,-4,4),-12,12);
        m.direction=m.tone>before?1:m.tone<before?-1:m.direction;
        m.energy=clamp(m.energy+clamp((guide.y/2-m.energy)*a/8,-3,3),-4,4);
        if(guide.y<=-3)m.stage=RP_SPACE;
        else if(guide.y>=4)m.stage=RP_LIFT;
        else if(guide.shape)m.stage=RP_ANSWER;
        duet.changed++;
    }
#endif
    journey.movement=m.movement;journey.light=m.light;journey.energy=m.energy;
    journey.palette=m.palette;travel.direction=m.direction;travel.wanted=m.tone;
    unsigned phase=m.stage,echo=phase==RP_RETURN;
    reprise.next=back?RP_RETURN:phase;
    reprise.back=back;
    travel.pending_layers=journey.role_due=0;
    if(travel.jump<0){compass_restore();return;}
    if(travel.jump && !amb_walk_value(0))return;
    if(auto_turn && (journey.scene_pending || journey.depart))return;
    if(!back && !echo && auto_turn && n>=journey.scene && change>=2){
        journey.scene_pending=1;
        journey.scene=n+(change==3?4+((d>>9)%4):6+((d>>9)%6));
        return;
    }
    /* Leave the opening intact even at the fastest pace. */
    if(!back && auto_turn && (!change ||
       n-journey.swap<(change==1?8u:change==2?4u:3u) || (ambr.step>>4)<12))return;
    if(!back && auto_turn && !echo && change>=2 &&
       n-journey.role>=(change==2?18u:7u) && (phase==RP_LIFT || (change==3 && phase==RP_SPACE))){
        journey.role_due=1;return;
    }
    if(!back && !echo && auto_turn && phase==RP_SPACE)return;
    /* The oldest free player gets priority. A backwards turn prefers
     * the most recent swap. Remember its actual edited timbre. */
    unsigned best=4,rank=0;
    for(unsigned i=0;i<4;i++){
        unsigned k=(i+d)&3;
        const amb_layer_t *l=amb.layer+k;
        if(!reprise_available(k) || compass_protected(l) ||
           (auto_turn && (travel.edited&(1u<<k)) && n-journey.last[k]<4))continue;
        if(back && !(reprise.away&(1u<<k)))continue;
        unsigned score=back?journey.last[k]:n-journey.last[k];
        if(best==4 || score>rank){rank=score;best=k;}
    }
    if(best==4)return;
    unsigned k=best,bit=1u<<k;
    const amb_layer_t *l=amb.layer+k;
    through_seat_t *s=&through_seats[k];
    s->from_role=l->role;s->from_patch=l->patch;
    if(back || (echo && (d&4) && (reprise.away&bit))){
        reprise.back=1;travel.pending_layers=bit;
    }else if(!echo){
        s->next=through_sound(k,travel.direction,n);
        if(s->next!=l->patch)travel.pending_layers=bit;
        else journey.last[k]=n;
    }
}
static void reprise_commit(int playing)
{
    if(reprise.stage!=reprise.next || travel.jump){
        if(reprise.cell.count && !journey.recall){
            /* Six recent fragments and two longer-lived ones. The latter
             * are replaced independently, never pinned to the opening. */
            unsigned slot=journey.head;
            if(journey.count==8 && !(amb_hash(travel.chapter+journey.seed)&15))
                slot=6+(travel.chapter&1);
            journey.phrases[slot]=reprise.cell;
            journey.head=(journey.head+1)%(journey.count<7?8:6);
            if(journey.count<NELEM(journey.phrases))journey.count++;
        }
        journey.recall=reprise.next==RP_RETURN && journey.count;
        reprise.cell.count=0;
        memset(reprise.opening,0,sizeof reprise.opening);
        if(journey.recall){
            journey.echo=travel.chapter;
            unsigned pick=amb_hash(travel.chapter+journey.seed)%journey.count;
            reprise.cell=journey.phrases[pick];
        }
        reprise.stage=reprise.next;
        reprise.bar=ambr.step>>4;reprise.answered=reprise.borrowed=0;
        ambr.dirty=1;
    }
    unsigned home=reprise.back;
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
        if(l->role!=s->from_role || l->patch!=s->from_patch || !l->generated)continue;
        unsigned old_role=l->role,before=amb_sound_index(k);
        journey.last[k]=journey.swap=travel.chapter;travel.edited&=~(1u<<k);
        reprise.borrowed=1;
        if(home){
            int different=l->role!=travel.origin[k].role;
            reprise_voice(k,&travel.origin[k]);
            if(different){
                *s=(through_seat_t){0};
                journey.role=travel.chapter;
            }
            reprise.away&=~bit;s->trim=reprise.home_trim[k];s->last=l->patch;
        }else{
            travel.origin[k]=*l;reprise.home_trim[k]=s->trim;
            through_handoff(k,s->next);
        }
        /* A rest can leave no outgoing voice to crossfade. Ease that
         * exposed arrival in as well, without touching the saved gain. */
        if(playing && amb.policy.active[1]==AMB_COUNTERPOINT && !amb_fading_in(k) && !ambr.handoff[k]){
            s->entrance=ambr.step;
            s->distance_q6=82*64;
        }
        /* A remembered part can return to a different instrument bank.
         * Patch numbers are local to a bank, including equal numeric IDs. */
        if(amb_notices.travel){
            if(old_role!=l->role)amb_auto_event(AUTO_ROLE,k,old_role,l->role);
            else amb_auto_event(AUTO_SOUND,k,before,amb_sound_index(k));
        }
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
    /* Thin the ensemble in stages, keeping two parts up front. The
     * foreground rotates between movements rather than every bar. */
    unsigned support=0;
    int arc=!travel.paused && amb_walk_value(0) && amb_change()==3;
    if(arc && journey.energy<0){
        for(unsigned j=0;j<4;j++){
            unsigned k=(j+journey.palette)&3;
            const amb_layer_t *l=amb.layer+k;
            if(!l->level || l->base[P_MUTE] || (ensemble_stop_mask&(1u<<k)))continue;
            if(l->role<2 && !support)support=1u<<k;
        }
        for(unsigned j=0;j<4 && !(support&(support-1));j++){
            unsigned k=(j+journey.palette+2)&3;
            const amb_layer_t *l=amb.layer+k;
            if(l->role!=4 && l->role!=5 && l->level && !l->base[P_MUTE] && !(ensemble_stop_mask&(1u<<k)))support|=1u<<k;
        }
        if(!(support&(support-1)))support=0;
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
        }else if(phase==RP_SPACE && l->generated){
            depth+=l->role==4?58:l->role==3?18:l->role==1?7:12;
        }else if(phase==RP_RETURN && l->generated && (l->role==4 || l->role==3))depth+=13;
        if(journey.energy<0 && l->generated && (l->role==4 || l->role==2 || l->role==7))
            depth-=journey.energy*3;
        if(support && !(support&(1u<<k)) && l->generated && !(singers&(1u<<k)))
            depth=clamp(depth-journey.energy*15,0,75);
        /* A new noise bed must leave headroom for the pitched voices. */
        if(arc && l->generated && l->role==5 && journey.last[k] && depth<40)depth=40;
        if(reprise.player==k+1)depth=s->trim;
        s->depth=((amb_travel_guard()&(1u<<k)) || ambr.solo>=0)?0:depth;
    }
}
static void reprise_fader(unsigned k,track_t *t)
{
    through_seat_t *s=&through_seats[k];
    int active=!travel.paused && song.playing;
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
