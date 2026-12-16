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

/* A sound handoff takes precedence over the stage and chord which
 * accompanied it. If the next move has not been chosen, show its real
 * deadline instead of guessing another instrument. */
static void amb_list_row(int y,const char *tag,unsigned k,const char *name,const char *right,int selected)
{
    int x=65;
    if(selected){
        cv_bg=ASEL;cv_rect(8,y-6,224,21,cv_bg);
        cv_rect(8,y-6,3,21,amb_primary_accent());
    }
    amb_text(14,y,tag,selected?AINK:ADIM,9);
    if(k<4){
        char layer[]="L1";layer[1]+=k;
        amb_text(x,y,layer,amb_theme()?amb_accent_text(k):AINK,2);
        x+=19;
    }
    int end=226-text_w(&AF_TONO_LABEL,right);
    amb_text(end,y,right,selected && amb_theme()?amb_accent_text(1):ADIM,15);
    int w=end-x-4;
    if(text_w(&AF_TONO_LABEL,name)>w)
        cv_text_in(x,y+1-AF_TONO_LABEL_CAP_Y,w,&AF_TONO_LABEL,name,AINK,cv_bg);
    else amb_text(x,y,name,AINK,31);
    cv_bg=ABG;
}
static void amb_list_display(void)
{
    char chord[16],text[32]="BAR ";
    int draft=ambr.proposal!=255,queued=amb_turn_pending();
    unsigned stage=travel.ready?reprise.stage:RP_HOME;
    unsigned mask=travel.pending_layers,k=travel.list_layer-1u;
    if(draft)k=ambr.proposal&3;
    else if(queued && mask)for(k=0;k<4 && !(mask&(1u<<k));k++){}
    fmt_int(text+4,ambr.step?1+(ambr.step-1)/16:1);
    amb_chord_label(amb.chord,chord);
    amb_text(14,55,text,ADIM,14);
    amb_text(84,55,reprise_names[stage],ADIM,14);
    amb_text(226-text_w(&AF_TONO_LABEL,chord),55,chord,AINK,12);
    if(draft){
        amb_list_row(83,"Current",k,amb_current_sound(amb.layer+k),"",0);
        amb_list_row(109,"Proposed",k,amb_proposed_sound(list_pick.role,list_pick.patch),
                     ambr.proposal>=4?"Earlier":"New",1);
        return;
    }
    if(travel.list_layer && k==travel.list_layer-1u)
        amb_list_row(76,"Before",k,amb_proposed_sound(travel.list_role,travel.list_patch),"",0);
    else if(travel.has_prior){
        amb_chord_label(travel.prior_chord,chord);
        amb_list_row(76,"Before",4,reprise_names[travel.prior_stage],chord,0);
    }else amb_list_row(76,"Rhythm",4,AMB_RHYTHMS[amb.policy.active[0]],"",0);
    unsigned generated=0;
    for(unsigned i=0;i<4;i++)generated+=!!amb.layer[i].generated;
    amb_list_row(98,song.playing?"NOW":"Ready",k,k<4?amb_current_sound(amb.layer+k):
        generated?AMB_PHRASES[amb.policy.active[1]]:"Written parts",
        k<4?AMB_ROLE[amb.layer[k].role]:generated?AMB_INTERPLAY[amb.policy.active[2]]:"SEQ",1);
    unsigned progress=0;
    if(queued){
        const char *what=reprise_names[reprise.next];
        if(mask && k<4)what=reprise.back?amb_current_sound(&travel.origin[k]):
            amb_proposed_sound(through_seats[k].from_role,through_seats[k].next);
        amb_list_row(121,"Queued",mask?k:4,what,mask && amb_tail_any()?"After fade":"Next bar",0);
    }else{
        const char *wait=amb_countdown(text,&progress);
        char range[20];
        unsigned lo=amb_walk_value(1),hi=amb_walk_value(2);
        fmt_int(range,lo);
        if(lo!=hi){char *end=range+str_len(range);*end='-';fmt_int(end+1,hi);}
        str_cpy(range+str_len(range),amb_wait_unit(amb_walk_unit(),hi),9);
        amb_list_row(121,"Pace",4,wait,range,0);
    }
    cv_rect(13,138,214,3,ALINE);
    if(progress)cv_rect(13,138,progress,3,amb_primary_accent());
}
