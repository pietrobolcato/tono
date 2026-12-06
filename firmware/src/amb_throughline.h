/* SPDX-License-Identifier: GPL-3.0-only */
/* Throughline changes the instrument while the rest of the phrase carries on. */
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
    uint8_t attack, colour, release, origin, last, role, origin_level, last_level;
    int16_t distance_q6;
    uint8_t vocal_distance, next, from_role, from_patch, with_singer;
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
    if(amb_uta(l) || amb_opera(l))return l->patch;
    if(!l->generated && role<2 && l->patch>=amb_bank[role].count)return l->patch;
    unsigned bank=role==7?NELEM(amb_lead_patches):amb_bank[role].count;
    if(seat->count && (seat->last!=l->patch || seat->role!=role))seat->count=0;
    if(!seat->count){
        seat->origin=l->patch;seat->role=role;seat->origin_level=l->level;seat->release=l->base[P_REL];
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
    seat->with_singer=vocals!=0;
    int best=-100000;unsigned choice=l->patch;
    for(unsigned n=0;n<bank;n++){
        if(n==l->patch || (role==5 && (n>=22 || n!=amb_texture_current(n))))continue;
        const amb_recipe_t *r=amb_recipe(role,n);
        int attack=r->engine==ENGI_AMB_A22?ENGINES[r->engine]->presets[r->preset].env[0]:r->attack;
        int score=-2*through_abs(attack-target)-through_abs((int)r->color-colour);
        if(seat->origin<measured){
            const uint8_t *brightness=through_colours[role];
            int desired=brightness[seat->origin]+direction*(seat->count<2?2:6);
            /* Keep ordinary neighbours eligible. Dampen only conspicuous jumps. */
            if(count)score-=2*clamp(through_abs(brightness[n]-desired)-7,0,63);
            score-=through_abs(through_levels[role][seat->origin]-through_levels[role][n])*(seat->count<2?3:1);
        }
        /* In a bass register vowel formants compete with the note itself.
         * A held pad next to another sustained voice needs a quieter colour. */
        if(bed && reg<55 && (r->engine==5 || (role==0 && n>=AMB_PAD_LOWER_CHOIR)))score-=150;
        if(bed && reg<55 && r->engine==7)score-=60;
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
        /* A voiced chord patch underneath a written line implies extra notes. */
        if(melody && count && r->engine==ENGI_AMB_A22 && r->preset==15 && span>7)score-=150;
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
static void through_handoff(unsigned k,unsigned choice)
{
    amb_layer_t *l=&amb.layer[k];through_seat_t *seat=&through_seats[k];
    if(l->role==6 || choice==l->patch)return;
    for(unsigned i=NELEM(seat->recent)-1;i;i--)seat->recent[i]=seat->recent[i-1];
    seat->recent[0]=l->patch;if(seat->count<255)seat->count++;
    int trans=l->base[P_TRANS],pan=l->base[P_PAN],rev=l->base[P_REV],dly=l->base[P_DLY];
    unsigned role=l->role;
    int poly=l->base[P_VOICE],chorus=l->base[P_CHOR];
    if(seat->count>1 && l->level!=seat->last_level)
        seat->origin_level=clamp(seat->origin_level+(int)l->level-seat->last_level,0,127);
    amb_patch(k,role,choice);
#ifndef THROUGH_SELECTION_ONLY
    if(seat->with_singer){
        if(!l->generated){l->base[P_VOICE]=poly;l->base[P_CHOR]=chorus;}
        /* Leave a short breath between backing instruments under the sung
         * line. The existing release curve and shared room carry the tail. */
        if(ambr.handoff[k]){
            ambr.overlap[k]=0;
            if(ambr.tail_left[k]>8192)ambr.tail_left[k]=ambr.tail_total[k]=8192;
        }
    }
    /* A written line retains its register. Leave the new instrument room to
     * speak with its native envelope and just a little of the previous room. */
    l->base[P_TRANS]=trans;l->base[P_PAN]=pan;
    /* Keep a recognisable room as a pluck replaces a sustaining voice. */
    l->base[P_REV]=(3*rev+l->base[P_REV])/4;l->base[P_DLY]=(dly+l->base[P_DLY])/2;
    if(role!=4 && role!=5){
        l->base[P_ATK]=(7*l->base[P_ATK]+seat->attack)/8;
        l->base[P_REL]=(3*l->base[P_REL]+seat->release)/4;
        if(role==0 && !l->generated && l->base[P_ATK]>50)l->base[P_REV]=clamp(l->base[P_REV],0,67);
    }
    unsigned measured=role==5?22:role==7?NELEM(amb_lead_patches):amb_bank[role].count;
    if(seat->origin<measured && choice<measured){
        /* The patch's own fader sets its character. Only attenuate an
         * unusually forward replacement, preserving a quiet player's mix. */
        int difference=through_levels[role][choice]-through_levels[role][seat->origin];
        int gain=128-clamp(3*(difference-3),0,62);
        l->level=clamp((seat->origin_level*gain+64)/128,0,127);
    }
#endif
    seat->last=choice;seat->last_level=l->level;amb_base_revision[k]++;
}

/* Every two beats, give the next singer space to answer. Keep every note-on
 * and lyric cursor running, even when a reply recedes into the room. */
static void through_vocal_phrase(void)
{
    unsigned singers=0,backs=0,locked=amb_travel_guard();
    for(unsigned k=0;k<4;k++){
        const amb_layer_t *l=&amb.layer[k];
        if(!l->level || l->base[P_MUTE] || (ensemble_stop_mask&(1u<<k)) || (ambr.solo>=0 && ambr.solo!=(int)k))continue;
        if(amb_uta(l) || amb_opera(l))singers|=1u<<k;
        else backs++;
    }
    unsigned count=0;
    for(unsigned k=0;k<4;k++)count+=(singers>>k)&1u;
    if(!count)return;
    unsigned bar=ambr.step>>4,rank=0;
    unsigned turn=((bar>>1)+(amb.policy.seed&255u))%count;
    /* Renew the phrasing at long form boundaries without moving the notes. */
    unsigned arc=amb_hash(amb.policy.seed+(bar>>4));
    unsigned section=(bar+(arc>>8))&7;
    for(unsigned k=0;k<4;k++){
        if(!(singers&(1u<<k)))continue;
        int responding=rank++!=turn;
        unsigned depth;
        if(count==1)depth=(section==7 && backs)?29:section==3?17:0;
        else if(amb_opera(&amb.layer[k]))depth=responding?(section<4?36:17):section==7?12:0;
        else if(section==7 && backs)depth=43;
        else if(responding)depth=section==3?22:(ambr.step&8u)?46:66;
        else depth=(section==5 && (ambr.step&8u))?30:0;
        through_seats[k].vocal_distance=locked&(1u<<k)?0:depth;
    }
}

static void through_sing(unsigned k,track_t *t)
{
    if(amb_journey_style()!=WALK_THROUGHLINE || !travel.chapter || !song.playing)return;
    through_seat_t *seat=&through_seats[k];
    int current=seat->distance_q6;
    current+=(seat->vocal_distance*64-current)/24;
    seat->distance_q6=current;
    int depth=(current+32)>>6;
    t->p[P_LEVEL]=(t->p[P_LEVEL]*(96-depth)+48)/96;
    t->p[P_REV]=clamp(t->p[P_REV]+depth/2,0,127);
    t->p[P_DLY]=clamp(t->p[P_DLY]+depth/3,0,104);
    t->p[P_E4]=clamp(t->p[P_E4]-depth/4,0,127);
    if(amb_opera(&amb.layer[k])){
        t->p[P_E1]=clamp(t->p[P_E1]+depth,0,127);
        t->p[P_E3]=clamp(t->p[P_E3]-depth/16,-24,24);
    }
}
