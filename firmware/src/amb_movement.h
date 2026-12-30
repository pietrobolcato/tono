/* SPDX-License-Identifier: GPL-3.0-only
 * Movement is a view on the performance. The right side is a pencil
 * sketch from Afterglow. Only the note-on log can light a star or link. */
enum { MOVE_TOP=50, MOVE_ROWS=147-MOVE_TOP, MOVE_X=86 };
_Static_assert(sizeof(glow_state_t)<=sizeof cv_px-240*MOVE_ROWS*sizeof *cv_px,
               "Movement forecast must fit behind the largest strip");
static uint8_t movement_valid;

static int movement_y(unsigned k,int pitch)
{
    return 62+16*k-clamp((pitch-60)/4,-5,5);
}

/* Replace the forecast only within the parts of a phrase that the
 * two players own. A new bar, rest, edit or voice limit may change it.
 * A negative end marks a pencilled phrase note, never a confirmed hit. */
static void movement_phrase(glow_lane_t *r,unsigned k,unsigned step)
{
    int partner=k==coh.partner;
    if(!coh.play || (!partner && k!=coh.lead) || !amb.layer[k].generated ||
       !coh_on() || !coh_source(k) || !coh_source(coh.lead))return;
    amb_motif_t c=coh.theme;
    unsigned n=c.count;
    if(!n)return;
    int length=(c.offset[n-1]+16)&~15;
    int pos=-(int)((step&15)+coh.offset);
    unsigned first=partner?coh.from:0;
    for(unsigned left=coh.left;;left--){
        if(first<n){
            int start=pos+c.offset[first],end=pos+(n==AMB_REPLY_NOTES?c.offset[n-1]+1:length);
            for(unsigned i=0;i<r->count;i++){
                int t=r->plan[i].a/16;
                if(t>=start && t<end)r->plan[i].pitch=0;
            }
            for(unsigned i=first;i<n && r->count<NELEM(r->plan);i++){
                int t=pos+c.offset[i];
                if(t<=0 || t>48)continue;
                int pitch=coh_pitch(&c,k,i,first,partner);
                if(pitch>=0)r->plan[r->count++]=(glow_span_t){t*16,-1,clamp(pitch-trk_trans(trk+k),20,100)};
            }
        }
        pos+=length;
        if(!left || pos>48)break;
        /* On Low and Mid the second pass shares just the ending.
         * On High that happens on the last pass. */
        unsigned level=coh_level();
        first=partner && left==(level==3?1:level)?(n>3?n-3:1):0;
    }
}

/* Stay in fifths of a pixel until the last draw. Blending the two
 * edge columns gives a three-pixel note constant weight as it scrolls.
 * Treat the border the same way, including the edge under the fill. */
static __attribute__((noinline)) void movement_mark(int x5,int y,int r,int h,uint16_t ink)
{
    int x=x5/5,q=x5%5*20;
    if(r)cv_rect(x-r+1,y,2*r,h,ink);
    /* The lanes keep these edges inside the score strip. Blend against
     * each row separately to preserve the glow, rules and playhead. */
    uint16_t *row=cv_px+(y+cv_oy)*240+x;
    for(int j=0;j<h;j++,row+=240){
        row[-r]=swap16(ux_mix(ink,swap16(row[-r]),q));
        if(q)row[r+1]=swap16(ux_mix(swap16(row[r+1]),ink,q));
    }
}

static void movement_dot(int x5,int y,uint16_t ink,uint16_t rim)
{
    if(rim)movement_mark(x5,y-2,2,5,rim);
    movement_mark(x5,y-1,1,3,ink);
}

static __attribute__((noinline)) void movement_score(void)
{
    unsigned count=ambr.step,step=count?count-1:0,unit=amb_unit();
    unsigned phase=count?ambr.phase*16/unit:0;
    uint16_t cool=RGB(22,36,43),warm=RGB(52,42,40),gold=RGB(255,237,191);
    /* Subtract note time from the same clock before rounding. During
     * the opening only the playhead should move across the score. */
    int head5=step<22?clamp(80+step*16+phase,80,MOVE_X*5):MOVE_X*5;
    int head=(head5+2)/5;
    for(int i=0;i<108;i++)cv_rect(12+2*i,52,2,68,ux_mix(cool,warm,i*100/108));
    for(int i=1;i<4;i++)cv_rect(12,54+16*i,216,1,RGB(65,67,67));

    /* All three strips leave rows 97 and up unused in the canvas.
     * Rebuild on entry and once per step. The audio clock owns the music. */
    glow_state_t *s=(glow_state_t *)(void *)(cv_px+240*MOVE_ROWS);
    int update=!movement_valid || s->step!=count || s->seed!=amb.policy.seed ||
               s->running!=song.playing || s->level!=coh_level();
    for(unsigned k=0;k<4;k++){
        glow_lane_t *r=s->lane+k;
        if(!amb_chair_on(k) || !amb.layer[k].level || trk[k].p[P_MUTE]){r->count=0;continue;}
        if(update){
            glow_plan(s,k,step,unit,1);
            if(song.playing)movement_phrase(r,k,step);
        }
        uint16_t ink=ux_mix(cool,amb_accent(k),85);
        for(unsigned i=0;i<r->count;i++){
            const glow_span_t *n=r->plan+i;
            int x5=head5+n->a-phase;
            if(!n->pitch || x5<=head5 || x5>=226*5)continue;
            int y=movement_y(k,n->pitch+trk_trans(trk+k));
            movement_dot(x5,y,ink,n->b<0?RGB(122,109,88):0);
        }
    }
    s->step=count;s->seed=amb.policy.seed;s->running=song.playing;
    s->level=coh_level();movement_valid=1;

    cv_rect(head,55,1,64,RGB(224,214,193));
    for(int i=0;i<4;i++)cv_rect(head-3+i,52+i,7-2*i,1,gold);
    unsigned recall=0;
    for(int j=23;j>=0;j--){
        if(count<=(unsigned)j)continue;
        const volatile uint16_t *events=movement_hits[(step-j)&31];
        int px=0,py=0;unsigned prior=0;
        for(unsigned i=0;i<NELEM(movement_hits[0]);i++){
            unsigned e=events[i];
            if(!e)break;
            int age=j*16+phase-(e>>12),x5=head5-age;
            if(age<0 || x5<14*5)continue;
            int x=(x5+2)/5;
            unsigned tag=e>>9&3,k=e>>7&3;
            int y=movement_y(k,e&127);
            uint16_t ink=amb_accent(k);
            if(tag==3 && age*unit<20*FS)recall=1;
            if(tag==1 || tag==2){
                if(prior && prior!=tag){
                    uint16_t link=RGB(169,154,122);
                    if(px==x5)movement_mark(x5,(py<y?py:y)+3,0,through_abs(py-y)-5,link);
                    else cv_line((px+2)/5,py+(y>py?3:-3),x,y,link);
                }
                prior=tag;px=x5;py=y;
            }
            /* Let each attack settle into its history colour. Avoid
             * snapping a whole chord from white to half brightness. */
            int strength=song.playing?clamp(100-age*unit/(16*FS/300),0,100):0;
            if(tag || strength)explore_glow(x,y,tag?5+strength/30:2+strength/16,ink);
            uint16_t body=tag?ink:ux_mix(cool,ink,53+strength*47/100);
            movement_dot(x5,y,body,!tag?0:tag==3?0xffff:gold);
            if(strength)explore_cross(x,y,1+strength/32,ux_mix(body,0xffff,strength));
        }
    }
    char text[32];unsigned progress;
    const char *next=amb_countdown(text,&progress);
    cv_rect(13,123,214,3,ALINE);
    cv_rect(13,123,progress,3,amb_primary_accent());
    amb_text(13,131,next,AINK,30);
    static const char *const labels[]={"Listening","Return","Shared ending","Full phrase"};
    if(song.playing && amb_walk_value(0)){
        const char *label=recall?"Memory return":!coh_on()?"":labels[coh.play];
        amb_text(227-text_w(&AF_TONO_LABEL,label),131,label,coh.play || recall?(amb_theme()?amb_accent_text(3):AINK):ADIM,15);
    }
}
