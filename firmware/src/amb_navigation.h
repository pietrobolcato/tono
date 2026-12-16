/* SPDX-License-Identifier: GPL-3.0-only */
/* Keep each control and its action together. A second row carries navigation when needed. */
static int amb_nav_active(unsigned control)
{
    if(control==B_REC && amb_rec_action()==REC_CONFIRM)return 1;
    if(control<NB)
        return ((ambr.control_activity|fm1_in.buttons)>>panel.btn[control])&1u;
    return (ambr.control_activity>>control)&1u;
}

enum { NC_SELECT=NB+EN_SELECT,NC_ALGO=NB+EN_ALGO,NC_PRESETS=NB+EN_PRESET,NC_NONE };
static const char *amb_nav_label(unsigned control)
{
    return control==B_SCL?"SEL":control<NB?B_NAME[control]:
        control==NC_SELECT?"SELECT":control==NC_ALGO?"ALGO":"PRESETS";
}

static int amb_nav_cap(int y,int x,const char *name,int knob,int lit)
{
    int width=text_w(&AF_TONO_NAV,name)+(knob?21:6);
    uint16_t fg=lit?TONO_INK:AINK;
    cv_bg=lit?amb_primary_accent():ABG;
    tono_round(x,y,width,13,1,lit?cv_bg:ADIM);
    if(!lit)tono_round(x+1,y+1,width-2,11,1,ABG);
    if(knob){
        tono_disc(x+8,y+6,4,fg);tono_disc(x+8,y+6,3,cv_bg);cv_line(x+8,y+6,x+10,y+4,fg);
    }
    cv_text(x+(knob?16:3),y+4-AF_TONO_NAV_CAP_Y,&AF_TONO_NAV,name,fg);cv_bg=ABG;
    return x+width+2;
}
static int amb_nav_item(int y,int x,const char *key,const char *verb,int knob,int lit)
{
    if(x>8){cv_rect(x,y+6,2,2,ADIM);x+=5;}
    x=amb_nav_cap(y,x,key,knob,lit);
    cv_text(x,y+4-AF_TONO_NAV_CAP_Y,&AF_TONO_NAV,verb,AINK);return x+text_w(&AF_TONO_NAV,verb)+3;
}
/* Width advanced by amb_nav_item, including a separator before the item. */
static __attribute__((noinline)) int amb_nav_width(const char *key,const char *verb,int knob)
{
    return text_w(&AF_TONO_NAV,key)+text_w(&AF_TONO_NAV,verb)+(knob?31:16);
}
static __attribute__((noinline)) void amb_footer(const amb_layer_t *l)
{
    unsigned control=B_SCL,secondary=NC_NONE;
    const char *verb="Page",*action=0;
    int lit=0,cancel=0;
    const char *page=0;
    char counter[16]="Page 1/1";
    if(ambr.help){
        unsigned count=amb_help_pages(0);
        control=B_HOME;verb="Close";
        if(count>1){
            fmt_int(counter+5,ambr.help);
            unsigned end=str_len(counter);
            counter[end]='/';fmt_int(counter+end+1,count);
            control=NC_SELECT;verb=counter;secondary=B_HOME;action="Close";}
    }
    else if(uta_edit){
        control=NC_PRESETS;verb="Lyrics";
        int draft=uta_draft_state(uta_edit-1);
        if(draft==UTA_READY){secondary=B_REC;action="Apply";cancel=1;}
        else{secondary=B_HOME;action=draft==UTA_BLANK?"Cancel":"Back";}
    }
    else if(ambr.view==3 && amb_save_slot){
        control=B_PLAY;verb="Stop and write";secondary=B_HOME;action="Back";
    }
    else if(ambr.reset_pending || ambr.view==3 || (amb_generate_page() && ambr.local_preset>AMB_ALL_GENERATE)){
        if(ambr.reset_pending || ambr.overwrite){control=B_REC;verb=ambr.reset_pending?"Restore":"Replace";secondary=B_HOME;action="Cancel";}
        else{control=NC_SELECT;verb="Slot";secondary=B_REC;action=ambr.view==3 && amb_name_only?"Rename":"Save";cancel=1;}
    }else if(ambr.evolve_open && ambr.evolve_queued){control=B_HOME;verb="Cancel";}
    else if(explore_open()){
        int wait=travel.aim.left==EXPLORE_WAIT;
        int moving=travel.aim.left && !wait;
        if(!travel.aim.left && !travel.aim.arrived)
            amb_nav_item(62,8,"REC","Go",0,amb_nav_active(B_REC));
        int x=amb_nav_cap(62,wait?8:70,"HOME",0,amb_nav_active(B_HOME));
        cv_text(x,66-AF_TONO_NAV_CAP_Y,&AF_TONO_NAV,travel.aim.arrived || moving?"Exit":"Cancel",AINK);
        if(!wait){
            x=amb_nav_cap(62,153,"GLO",0,0);
            cv_text(x,66-AF_TONO_NAV_CAP_Y,&AF_TONO_NAV,"Journey",AINK);
        }
        cv_text(8,78,&AF_TONO_NAV,wait?"On the next bar":moving?"Moving to target":"Turn ALGORITHM and SELECT",ADIM);
        return;
    }
    else if(amb_compass_pick()){control=NC_SELECT;verb="Browse";secondary=B_REC;action="Jump";cancel=1;}
    else if(ambr.local_preset || ambr.piece_preview!=255 || ambr.proposal!=255 || ambr.evolve_open){
        cancel=1;control=ambr.local_preset || ambr.piece_preview!=255?NC_PRESETS:NC_ALGO;verb=ambr.evolve_open?"Choose":ambr.local_preset?"Pick":"Browse";secondary=B_REC;action=ambr.evolve_open?"Trigger":ambr.piece_preview!=255?"Recall":"Apply";
        if(ambr.evolve_open && ambr.evolve_role==255){secondary=B_HOME;action="Cancel";cancel=0;}
        if(amb_generate_page() && ambr.local_preset && !amb_rec_action()){secondary=B_HOME;action="Cancel";cancel=0;}
    }else if(ambr.view==0){control=NC_SELECT;verb="Target";secondary=B_EDIT;action=ambr.target?"Open":"FX";}
    else if(amb_reply_page()){control=NC_SELECT;verb="Layer";secondary=B_EDIT;action="Back";}
    else if(ambr.view==4){control=NC_SELECT;verb="Layer";secondary=B_REC;action=(ensemble_stop_mask&(1u<<ensemble_row))?"Resume":"Stop";}
    else if(ambr.view==1){
        switch(ambr.page){
        case 0:control=B_EDIT;verb="Sound";secondary=NC_ALGO;action="Role";break;
        case 1:
            control=B_EDIT;verb=ambr.bank?"Exit":"Details";lit=!!ambr.bank;
            if(ambr.bank){page=l->role==6?(ambr.bank==1?"1/2":"2/2"):(const char*[]){"1/3","2/3","3/3"}[ambr.detail];}
            else if(amb_uta(l)){verb="Lyrics";secondary=NC_ALGO;action="Browse";}
            else if(amb_mic_page()){secondary=B_REC;action=amb_capture_page?"Finish":amb_replace_take?"Confirm":amb_current_take()->length?"Replace":"Record";}
            else{secondary=NC_ALGO;action="Browse";}break;
        case 3:control=B_EDIT;verb=ambr.bank?"Exit rate":"Rate";lit=!!ambr.bank;
            if(!ambr.bank){secondary=NC_SELECT;action="Group";}break;
        case 4:
            if(amb_arp_active(l)){
                control=B_EDIT;verb=ambr.bank?"Back":"Settings";secondary=B_REC;action="Capture";
            }else if(amb_melody_editor()){
                control=B_EDIT;verb="Back";
                if(amb_controls.manual_arp[ambr.edit_layer].enabled){secondary=NC_SELECT;action=ambr.bank==2?"Arp":"Evolve";}
                else{secondary=B_REC;action="Keep phrase";}
            }else{
                if(amb_melody_layer(l)){control=B_EDIT;verb="Evolve";}
                else{control=NC_SELECT;verb=l->role==4?"Lane":"Step";}
                secondary=B_REC;action=ambr.recording?"Finish":l->generated && l->role!=4?"Capture":"Write";
            }
            break;
        case 5:case 6:
            control=NC_SELECT;verb="Effect";
            if(ambr.page==5 && ambr.fx==7){secondary=NC_PRESETS;action="Browse";}
            break;
        }
    }else if(ambr.view==2){
        switch(ambr.page){
        case 0:control=NC_SELECT;verb="Interval";secondary=NC_ALGO;action="Chord";break;
        case 2:control=NC_PRESETS;verb="Browse";secondary=B_SAVE;action="Store";break;
        case 3:case 4:control=NC_SELECT;verb="Effect";break;
        case 5:control=NC_SELECT;verb="Theme";break;
        case 6:control=NC_SELECT;verb="Browse";secondary=B_EDIT;action="Timing";break;
        case 7:control=B_EDIT;verb="Exit";lit=1;page=timing_tab?"2/2":"1/2";break;
        }
    }
    if(page){counter[5]=page[0];counter[7]=page[2];secondary=NC_SELECT;action=counter;}
    const char *key=amb_nav_label(control),*second=secondary==NC_NONE?0:amb_nav_label(secondary);
    int knob=control>=NB,second_knob=secondary>=NB;
    int paging=!amb_compass_pick() && !uta_edit && !ambr.help && !ambr.evolve_open && (ambr.view<3) && control!=B_SCL;
    const char *page_action=ambr.view?"Page":"Ensemble";
    int cancel_width=cancel?amb_nav_width("HOME","Cancel",0):0;
    int page_width=paging?amb_nav_width("SEL",page_action,0):0;
    /* Composite cap, plus sign and Help form a single command. */
    int help_width=ambr.help?0:27+text_w(&AF_TONO_NAV,"HOME")+text_w(&AF_TONO_NAV,"EDIT")+text_w(&AF_TONO_NAV,"Help");
    /* Keep the two HOME hints together within the same two-row footer. */
    const char *hold="Hold for 2nd fn";
    int hold_width=!ambr.view && !amb_proposing() && !ambr.zen && !ambr.help?amb_nav_width("HOME",hold,0):0;
    int switch_lfo=!ambr.help && !amb_proposing() && ambr.view==1 && ambr.page==3;
    int show_seq=!ambr.help && !amb_proposing() && ambr.view==1 && ambr.page==4;
    const char *extra_key=switch_lfo?"LFO":"SEQ",*extra_action=switch_lfo?"Switch":l->generated?"Manual":"Auto";
    int lyric_scroll=uta_edit && !ambr.help;
    int picker_jump=!ambr.help && !uta_edit && (ambr.piece_preview!=255 ||
        (amb_sound_picker() && !ambr.local_preset && !ambr.reset_pending && !amb_capture_page && !amb_replace_take));
    if(picker_jump){extra_key="SELECT";extra_action="Group";}
    if(lyric_scroll){extra_key="SELECT";extra_action=uta_form?"Scroll":"Position";}
    int rotary=lyric_scroll || picker_jump;
    int replies_hint=ambr.view==4 && !ambr.help && !amb_proposing();
    if(replies_hint){extra_key="EDIT";extra_action="Replies";}
    int lfo_width=(switch_lfo || show_seq || rotary || replies_hint)?amb_nav_width(extra_key,extra_action,rotary):0;
    int end=lfo_width+3+amb_nav_width(key,verb,knob);
    if(second)end+=amb_nav_width(second,action,second_knob);
    int y=end+cancel_width+page_width+hold_width+help_width>232?61:76;
    cv_rect(8,y-4,224,1,ALINE);
    int x=amb_nav_item(y,8,key,verb,knob,lit || amb_nav_active(control));
    if(second)x=amb_nav_item(y,x,second,action,second_knob,amb_nav_active(secondary));
    if(lfo_width){if(x+lfo_width>232){y=76;x=8;}x=amb_nav_item(y,x,extra_key,extra_action,rotary,amb_nav_active(rotary?NC_SELECT:switch_lfo?B_LFO:B_SEQ));}
    if(cancel){
        if(x+cancel_width>232){y=76;x=8;}
        x=amb_nav_item(y,x,"HOME","Cancel",0,amb_nav_active(B_HOME));
    }
    if(paging){
        if(x+page_width>232){y=76;x=8;}
        x=amb_nav_item(y,x,"SEL",page_action,0,amb_nav_active(B_SCL));
    }
    if(hold_width){
        if(x+hold_width>232){y=76;x=8;}
        x=amb_nav_item(y,x,"HOME",hold,0,amb_nav_active(B_HOME));
    }
    if(!ambr.help){
        if(x+help_width>232){y=76;x=8;}
        if(x>8){cv_rect(x,y+6,2,2,ADIM);x+=5;}
        x=amb_nav_cap(y,x,"HOME",0,amb_nav_active(B_HOME));cv_text(x,y+4-AF_TONO_NAV_CAP_Y,&AF_TONO_NAV,"+",ADIM);
        x=amb_nav_cap(y,x+6,"EDIT",0,amb_nav_active(B_EDIT));cv_text(x,y+4-AF_TONO_NAV_CAP_Y,&AF_TONO_NAV,"Help",AINK);
    }
}

/* These shortcuts apply after closing Help, like the page actions below. */
static void amb_help_shortcut(int y,const char *key,const char *action,int hold,int knob)
{
    int x=12;
    if(hold){
        x=amb_nav_cap(y,x,"HOME",0,0);
        cv_text(x,y+4-AF_TONO_NAV_CAP_Y,&AF_TONO_NAV,"+",ADIM);x+=6;
    }
    x=amb_nav_cap(y,x,key,knob,0);
    amb_text(x+2,y+3,action,AINK,32);
}
static void amb_help_actions(int lower)
{
    if(uta_edit){
        if(lower){
            if(!uta_form){
                amb_help_shortcut(4,"OCT-","Delete character",0,0);
                amb_help_shortcut(21,"OCT+","Insert space",0,0);
            }
            else amb_help_shortcut(4,"SELECT","Scroll through lines",0,1);
            if(uta_draft_state(uta_edit-1)==UTA_READY)amb_help_shortcut(38,"REC","Apply to layer",0,0);
        }
        return;
    }
    if(amb_proposing() || ambr.view==3)return;
    if(!ambr.view){
        if(lower)return;
        if(ambr.help==2){
            const amb_layer_t *l=&amb.layer[ambr.target?ambr.target-1:0];
            for(unsigned k=0;k<4;k++){
                char cap[]="1";cap[0]+=(char)k;
                const char *name;
                if(k==1)name=ambr.target?(amb_acid(l)?acid_macro[1]:AMB_MACRO[l->role][1]):"ECHO";
                else amb_home_alt(k,0,&name,0);
                amb_help_shortcut(58+18*k,cap,name,1,1);
            }
        }else if(ambr.help==3){
            amb_help_shortcut(58,"FX","Bypass or restore all FX",1,0);
            amb_help_shortcut(76,"SEQ","Open Ensemble meters",1,0);
            amb_help_shortcut(94,"ARP",ambr.zen?"Leave Zen":"Open Zen",1,0);
            amb_help_shortcut(112,ambr.zen?"SEL":"ALGO",ambr.zen?"Switch Zen view":"Browse Compass",0,!ambr.zen);
            amb_help_shortcut(130,"GLO","Toggle Auto Travel",1,0);
        }else if(ambr.help==4 && ambr.target){
            amb_help_shortcut(56,"OCT-","Toggle mute",1,0);
            amb_help_shortcut(74,"OCT+","Toggle solo",1,0);
            amb_help_shortcut(92,"LFO","Link to next LFO",1,0);
            if(!ambr.zen){
                amb_help_shortcut(110,"ALGO","Preview evolution",1,1);
                amb_help_shortcut(128,"PLAY","Toggle sound lock",1,0);
            }
        }
    }else if(ambr.view==1){
        if(lower){
            amb_help_shortcut(5,"SELECT","Change edited layer",1,1);
            amb_help_shortcut(23,"OCT-","Mute edited layer",1,0);
        }else{
            if(ambr.page!=4 || ambr.bank!=2)amb_help_shortcut(111,"LFO","Link to next LFO",1,0);
            if(!ambr.page)amb_help_shortcut(130,"SAVE","Restore this layer",1,0);
            else if(amb_local_count())amb_help_shortcut(130,"PRESETS","Browse page settings",0,1);
        }
    }
}
