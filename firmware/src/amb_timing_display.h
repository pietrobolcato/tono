/* SPDX-License-Identifier: GPL-3.0-only */
/* Read the armed deadline. This screen never draws a new random interval. */
static const char *amb_wait_unit(unsigned clock,unsigned n)
{
    if(clock==WALK_BARS)return n==1?" bar":" bars";
    return clock==WALK_SECONDS?" sec":clock==WALK_MINUTES?" min":n==1?" hour":" hours";
}
static const char *amb_countdown(char *text,unsigned *percent)
{
    unsigned clock=amb_walk_value(0),unit=amb_walk_unit();
    unsigned progress=0;
    const char *next=!clock?"Auto is paused":!song.playing?"Waiting for playback":"Waiting for Auto";
    if(clock && song.playing && auto_walk.armed){
        unsigned now=clock==WALK_BARS?ambr.step:fm1_ms;
        unsigned span=auto_walk.due-auto_walk.started;
        unsigned left=(int32_t)(auto_walk.due-now)>0?auto_walk.due-now:0;
        if(left>span)left=span;
        unsigned count=(left+amb_clock_interval(unit)-1)/amb_clock_interval(unit);
        str_cpy(text,"Next in ",10);fmt_int(text+8,count);
        str_cpy(text+str_len(text),amb_wait_unit(unit,count),10);
        next=count?text:"Choosing next move";
        /* Even the 120 hour setting fits after converting to seconds. */
        unsigned div=unit==WALK_BARS?1:1000;
        if(span>=div)progress=214u*((span-left)/div)/(span/div);
    }
    *percent=progress;
    return next;
}
static void amb_timing_display(void)
{
    unsigned clock=amb_walk_value(0);
    if(timing_tab==TIMING_HANDOFFS){
        static const char *const gest[]={"Original mix","Rhythmic pulse","Moving echoes",
            "Darker tone","More reverb","Wider stereo"};
        int cross=amb_crossfade(),written=amb_controls.walk[5]&2;
        const char *fx=!amb_fx_enabled()?"Keep my mix":!clock?"Waiting for Auto":
            !song.playing?"Follow the music":!journey_fx.active?"Original mix":gest[journey_fx.gesture];
        char label[16],time[24];
        amb_knob_value(0,label,time);
        for(int i=0;i<3;i++){
            int y=55+30*i;
            unsigned ink=amb_theme()?amb_accent_text(i+1):ADIM;
            if(i)cv_rect(12,y-6,216,1,ALINE);
            amb_text(57,y,i==0?"SOUNDS":i==1?"WRITTEN NOTES":"AUTO FX",ink,18);
            amb_text(57,y+12,i==0?cross?"Blend over":"Ring out for":
                i==1?written?"Can join Counterpoint":"Keep my pattern":fx,AINK,26);
            if(!i){
                int w=text_w(&AF_TONO_LABEL,cross?"Blend over":"Ring out for");
                amb_text(61+w,y+12,time,amb_theme()?amb_accent_text(0):AINK,12);
                cv_line(14,y+2,46,y+17,amb_primary_accent());
                cv_line(14,y+3,46,y+18,amb_primary_accent());
                cv_line(14,y+(cross?17:2),46,y+2,ink);
                cv_line(14,y+(cross?18:3),46,y+3,ink);
            }else if(i==1){
                for(int j=0;j<4;j++){
                    int h=j==1?1:j==3?2:0;
                    cv_rect(14+9*j,y+5-2*h,6,3,ADIM);
                    cv_rect(14+9*j,y+16-2*(written && j>1?3-h:h),6,3,ink);
                }
            }else{
                for(int j=0;j<11;j++){
                    int h=amb_fx_enabled()?1+(int[]){1,3,6,4,2,0,2,5,7,4,1}[j]:1;
                    cv_rect(14+3*j,y+10-h,2,h*2,ink);
                }
            }
        }
        return;
    }
    unsigned unit=amb_walk_unit(),lo=amb_walk_value(1),hi=amb_walk_value(2);
    char text[32]="Every ";
    fmt_int(text+6,lo);
    if(lo!=hi){
        str_cpy(text+str_len(text)," to ",6);fmt_int(text+str_len(text),hi);
    }
    str_cpy(text+str_len(text),amb_wait_unit(unit,hi),10);
    cv_text(13,54,&AF_M,text,AINK);
    unsigned progress;
    const char *next=amb_countdown(text,&progress);
    cv_rect(13,80,214,4,ALINE);
    if(progress)cv_rect(13,80,progress,4,amb_primary_accent());
    amb_text(13,92,next,AINK,30);
    const char *cycle=lo==hi?"FIXED":"RANDOM";
    amb_text(227-text_w(&AF_TONO_LABEL,cycle),92,cycle,ADIM,7);
    cv_rect(13,111,214,1,ALINE);
    static const char *const depth[]={"Colour and harmony","Occasional new sounds","Phrases and sounds","New parts more often"};
    amb_text(13,122,"CHANGE",amb_theme()?amb_accent_text(3):ADIM,6);
    amb_text(73,122,depth[amb_change()],AINK,25);
}

static void amb_drift_display(void)
{
    static const char *const scale[]={"MINOR","MAJOR","DORIAN","LYDIAN"};
    char b[16];int draft=ambr.proposal!=255;
    amb_text(13,58,draft?"CURRENT":"CHORD",ADIM,9);
    amb_chord_label(amb.chord,b);cv_text(13,73,&AF_M,b,AINK);
    if(draft){
        amb_text(125,58,"PROPOSED",ADIM,9);
        amb_chord_label(ambr.proposal,b);cv_text(125,73,&AF_M,b,amb_accent_text(1));
        amb_text(125,98,AMB_MOOD[ambr.proposal],ADIM,14);
        amb_text(13,123,song.playing?"Change on the next bar":"Change now",AINK,26);
        return;
    }
    amb_text(125,58,"KEY",ADIM,4);
    cv_text(125,73,&AF_M,N_NOTE[amb.key],AINK);
    amb_text(153,78,scale[amb.scale&3],AINK,8);
    cv_rect(13,96,214,1,ALINE);
    amb_text(13,105,"EXTRA CHORD CHANGES",amb_theme()?amb_accent_text(0):ADIM,24);
    unsigned n=AMB_AUTO[amb.auto_index];
    if(ambr.chord_q!=255){
        amb_chord_label(ambr.chord_q,b);
        amb_text(13,124,"Next bar",AINK,10);amb_text(64,124,b,AQUEUE,14);
    }else if(!n){
        amb_text(13,124,"Off",AINK,4);
    }else{
        fmt_int(b,n);str_cpy(b+str_len(b),amb_wait_unit(WALK_BARS,n),7);
        if(amb.policy.active[0]==8){
            /* Garden scales a time window by the interval. */
            char *end=b+str_len(b);str_cpy(end," / ~",5);
            fmt_int(end+4,(394*n+40)/80);str_cpy(b+str_len(b),"s",2);
            amb_text(13,124,b,AINK,16);
        }else{
            amb_text(13,124,"Every",AINK,6);
            amb_text(44,124,b,AINK,9);
        }
        if(!amb_walk_value(0))str_cpy(b,"Auto paused",16);
        else{fmt_int(b,amb.evolve[0]);str_cpy(b+str_len(b),"% chance",10);}
        amb_text(227-text_w(&AF_TONO_LABEL,b),124,b,AINK,15);
    }
}

/* The same route appears in GLO and over HOME. Only the position of
 * overlapping marks is nudged. Moving the cursor never reflows the map. */
/* The harmonic third and fifth shade the long-term timbre axis. A
 * major answer can brighten a passage even as the mix gets darker. */
static int compass_light(const compass_move_t *m)
{
    int pcs[4];amb_chord_tones(amb_pool(),amb.key,m->chord,pcs);
    int third=(pcs[1]-pcs[0]+12)%12,fifth=(pcs[2]-pcs[0]+12)%12;
    return 6*m->tone+(fifth==6?-28:third==3?-19:third==4?23:0);
}
static const char *compass_name(const compass_move_t *m)
{
    int light=compass_light(m);
    if(m->stage==RP_RETURN)return "Familiar";
    if(m->stage==RP_SPACE)return "Hushed";
    if(m->stage==RP_LIFT)return light>0?"Radiant":"Restless";
    if(m->stage==RP_ANSWER)return light>0?"Glowing":"Suspended";
    if(m->stage==RP_CALL)return light<0?"Velvet":"Soft pulse";
    return "Opening";
}
static const compass_move_t *compass_node(const compass_move_t *live,int pos)
{
    if(pos<4)return &compass_past(pos-4)->move;
    return pos==4?live:&compass.ahead[pos-5];
}
static void compass_chord(const compass_move_t *m,int y)
{
    char b[16];amb_chord_label(m->chord,b);
    amb_text(229-text_w(&AF_TONO_LABEL,b),y,b,ADIM,14);
}
static void compass_dot(int x,int y,int offset,int chosen)
{
    int dark=0x10c3;
    if(chosen && offset){
        for(int i=-6;i<=6;i++){
            int w=6-(i<0?-i:i);
            cv_rect(x-w,y+i,2*w+1,1,0xfc8a);
        }
        tono_disc(x,y,3,dark);tono_disc(x,y,1,0xffff);
    }else if(!offset){
        tono_disc(x,y,5,dark);tono_disc(x,y,4,0xffff);tono_disc(x,y,2,0xf56d);
        cv_rect(x,y-2,1,5,0xffff);cv_rect(x-2,y,5,1,0xffff);
    }else{
        tono_disc(x,y,3,dark);tono_disc(x,y,2,offset>0?0xfef5:0xae7a);
        if(offset>0)tono_disc(x,y,1,dark);
    }
}
static void amb_elapsed_text(char *s,unsigned seconds)
{
    if(seconds>=3600u){
        fmt_int(s,seconds/3600u);s+=str_len(s);*s++=':';
    }
    unsigned minutes=seconds/60u%60u;
    s[0]='0'+minutes/10;s[1]='0'+minutes%10;s[2]=':';
    s[3]='0'+seconds/10%6;s[4]='0'+seconds%10;s[5]=0;
}
/* Animate only screen positions, after label and collision avoidance.
 * Re-target from the last displayed frame if the next chord changes early. */
static struct {
    uint32_t start;
    uint8_t from[18],target[18],shown[18],lo,valid,moving;
} compass_motion __attribute__((section(".pool")));
static void compass_smooth(uint8_t *xy,int lo,uint32_t now)
{
    if(!compass_motion.valid){
        memcpy(compass_motion.target,xy,18);memcpy(compass_motion.shown,xy,18);
        compass_motion.valid=1;compass_motion.moving=0;
    }else if(memcmp(compass_motion.target,xy,18)){
        memcpy(compass_motion.from,compass_motion.shown,18);
        for(int i=lo;i<compass_motion.lo;i++){
            compass_motion.from[i]=compass_motion.shown[compass_motion.lo];
            compass_motion.from[i+9]=compass_motion.shown[compass_motion.lo+9];
        }
        memcpy(compass_motion.target,xy,18);
        compass_motion.start=now;compass_motion.moving=1;
    }
    compass_motion.lo=lo;
    if(!compass_motion.moving)return;
    uint32_t dt=now-compass_motion.start;
    if(dt>=800)compass_motion.moving=0;
    else{
        int t=dt*256/800;
        int weight=(t*t*(768-2*t)+32768)>>16;
        for(int i=0;i<18;i++)
            xy[i]=(compass_motion.from[i]*(256-weight)+xy[i]*weight+128)>>8;
    }
    memcpy(compass_motion.shown,xy,18);
}
/* One coordinate system for the forecast, timeline and free cursor. */
static int compass_y(int value){return 89-value*18/100;}
#include "amb_explore_display.h"

static void compass_field(void)
{
    for(int i=0;i<56;i++){
        int c=i<27?ux_mix(0x11aa,0x41c8,i*100/27):ux_mix(0x41c8,0x9286,(i-27)*100/28);
        for(int j=0;j<76;j+=4){
            int shade=j<38?j*20/38:40+(j-38)*40/38;
            cv_rect(8+4*i,51+j,4,4,ux_mix(c,0x0883,shade));
        }
    }
    for(int x=10;x<231;x+=5)cv_rect(x,89,1,1,0x9c4f);
    for(int y=52;y<125;y+=4)cv_rect(120,y,1,1,0xac90);
    for(int i=0;i<4;i++){
        const char *label=((const char *const[]){"Dark & busy","Bright & busy","Dark & still","Bright & still"})[i];
        int x=i&1?228-text_w(&AF_TONO_LABEL,label):12,y=i<2?54:114;
        cv_bg=swap16(cv_px[y*240+x]);
        amb_text(x,y,label,0xffff,15);
    }
    cv_bg=ABG;
}
static void compass_header(const compass_move_t *m,int sel)
{
    char step[]={sel<4?'-':'+','0'+(sel<4?4-sel:sel-4),0};
    const char *tag=sel==4?"NOW":step;
    cv_bg=sel==4?0x9635:TONO_ORANGE;
    tono_round(8,31,36,15,2,cv_bg);
    amb_text(26-text_w(&AF_TONO_LABEL,tag)/2,34,tag,0x10c3,3);cv_bg=ABG;
    cv_text(51,30,&AF_M,compass_name(m),AINK);compass_chord(m,35);
}
static void amb_compass_draw(void)
{
    int free_aim=explore_open();
    int sel=!free_aim && amb_compass_pick()?clamp(ambr.proposal,4-travel.past,8):4;
    const explore_t *aim=&travel.aim;
    int left=aim->left,moving=left && left!=EXPLORE_WAIT;
    compass_move_t live=compass_current();
    /* During a committed glide predict from the destination, never from
     * each intermediate step. Aiming alone uses the unmodified live route. */
    if(moving){live.tone=journey.light;live.energy=explore_energy(aim->y);}
    if(sel==4)compass_project_from(live);
    if(free_aim || moving)explore_header();
    else compass_header(compass_node(&live,sel),sel);
    compass_field();
    int lo=4-travel.past;
    uint8_t xy[18]={0},*px=xy,*py=xy+9;
    /* Anchor Now first. Give near neighbours precedence over remote ones. */
    for(int t=0;t<9;t++){
        int i=(t&1)?4+(t+1)/2:4-t/2;
        if(i<lo)continue;
        const compass_move_t *m=compass_node(&live,i);
        int x=120+compass_light(m),y=compass_y(4*explore_activity(m));
        if(i==4 && moving){x=120+aim->x;y=compass_y(aim->y);}
        else if(i==4 && aim->exact){x=120+aim->from_x;y=compass_y(aim->from_y);}
        /* Try nearby lanes on either side before moving farther away. */
        px[i]=x;py[i]=y;
        for(int n=0;n<60;n++){
            int u=x+(n&2?1:-1)*((n+2)/4)*13;
            if(u<16 || u>224 || (u<120)!=(x<120))continue;
            int v=y;
            if(n&1)v=y<89?(y<79?86:71):(y<97?106:90);
            int j=lo;
            while(j<9 && (j==i || through_abs(u-px[j])>11 || through_abs(v-py[j])>10))j++;
            if(j==9){px[i]=u;py[i]=v;break;}
        }
    }
    compass_smooth(xy,lo,fm1_ms);
    int now_x=px[4],now_y=py[4];
    int progress=moving?explore_position(left,&now_x,&now_y):0;
    for(int i=lo+1;i<9;i++){
        int a=px[i-1],b=py[i-1],dx=px[i]-a,dy=py[i]-b;
        if(i==4)cv_line(a,b,now_x,now_y,0x9dd9);
        else if(i<4)cv_line(a,b,px[i],py[i],0x9dd9);
        else{
            int d=dx<0?-dx:dx,h=dy<0?-dy:dy;if(h>d)d=h;
            for(int j=0;j<d;j+=4)cv_rect(a+dx*j/d,b+dy*j/d,2,1,0xfe72);
        }
    }
    for(int i=lo;i<9;i++)if(i!=sel && i!=4)compass_dot(px[i],py[i],i-4,0);
    if(free_aim || moving)explore_cursor(now_x,now_y,progress);
    else compass_dot(now_x,now_y,0,0);
    if(sel!=4)compass_dot(px[sel],py[sel],sel-4,1);
    int past=TE_DARK?0xae7a:RGB(48,89,106);
    amb_text(59,131,"Past",past,4);tono_disc(53,135,2,past);
    amb_text(114,131,"Now",AINK,3);tono_disc(108,135,2,AINK);
    int c=TE_DARK?0xfe73:RGB(147,82,0);
    amb_text(164,131,"Next",c,4);tono_disc(158,135,2,c);tono_disc(158,135,1,ABG);
}
static void amb_compass_detail(void)
{
    static const char *const action[]={"Opening mix","A voice leads","An answering phrase","More voices join","Let the notes breathe","A phrase returns"};
    compass_move_t live=compass_current();
    const compass_move_t *m=compass_node(&live,clamp(ambr.proposal,4-travel.past,8));
    amb_text(10,7,"Playing",ADIM,8);amb_text(66,7,compass_name(&live),AINK,18);compass_chord(&live,7);
    amb_text(10,28,"Jump to",TE_DARK?amb_accent_text(0):RGB(160,58,11),8);amb_text(66,28,action[m->stage],AINK,26);
}
