/* SPDX-License-Identifier: GPL-3.0-only
 * Explore crosses the 147 / 93 scanout split. The plot below the seam
 * contains only the last colour band and its two labels. */
static void explore_glow(int x,int y,int radius,uint16_t ink)
{
    int r2=radius*radius;
    for(int j=-radius;j<=radius;j++){
        if(y+j>=147)break;
        for(int i=-radius;i<=radius;i++){
            int d=r2-i*i-j*j;
            if(d<=0 || x+i<8 || x+i>=232)continue;
            uint16_t *p=cv_px+240*(y+j)+x+i;
            int v=d*100/r2;
            *p=swap16(ux_mix(swap16(*p),ink,v*v/220));
        }
    }
}
static void explore_cross(int x,int y,int r,uint16_t ink)
{
    cv_rect(x-r,y,2*r+1,1,ink);cv_rect(x,y-r,1,2*r+1,ink);
}
static void explore_diamond(int x,int y,int r,uint16_t ink)
{
    for(int j=-r;j<=r;j++){
        int w=r-through_abs(j);
        cv_rect(x-w,y+j,2*w+1,1,ink);
    }
}
static int explore_y(int value){return 106-value*34/100;}
static void explore_field(int lower)
{
    for(int i=0;i<56;i++){
        int c=i<27?ux_mix(0x11aa,0x41c8,i*100/27):ux_mix(0x41c8,0x9286,(i-27)*100/28);
        int x=8+4*i;
        /* Keep the horizontal crease on the axis, including where the
         * two LCD buffers meet. */
        for(int j=lower?96:0;j<(lower?110:96);j+=3){
            int shade=j<55?j*20/55:40+(j-55)*40/55;
            cv_rect(x,lower?j-96:51+j,4,3,ux_mix(c,0x0883,shade));
        }
    }
    for(int i=0;i<2;i++){
        const char *s=i?(lower?"Bright & still":"Bright & busy"):(lower?"Dark & still":"Dark & busy");
        int x=i?228-text_w(&AF_TONO_LABEL,s):12,y=lower?2:56;
        cv_bg=swap16(cv_px[y*240+x]);amb_text(x,y-1,s,0xffff,15);
    }
    if(lower){cv_rect(120,1,1,3,0xacf0);cv_rect(120,7,1,3,0xacf0);}
    cv_bg=ABG;
}
static void explore_draw(void)
{
    const explore_t *a=&travel.aim;
    int left=a->left,wait=left==EXPLORE_WAIT,moving=left && !wait;
    int selected=!a->arrived;
    int x=120+a->x,y=explore_y(a->y),now_x=120+a->from_x,now_y=explore_y(a->from_y);
    int t=0;
    if(moving){
        unsigned step=FS*60u/(amb.global[G_BPM]*4u);
        t=((a->length-left)*256+ambr.phase*256/step)/a->length;
        t=clamp(t,0,256);t=t*t*(768-2*t)/65536;
        now_x+=(x-now_x)*t/256;now_y+=(y-now_y)*t/256;
    }else if(!a->arrived && !a->exact){
        compass_move_t m=compass_current();
        now_x=120+compass_light(&m);now_y=explore_y(4*explore_activity(&m));
    }else if(a->arrived){now_x=x;now_y=y;}
    char mood[26];
    str_cpy(mood,a->x< -15?"Dark":a->x>15?"Bright":"Warm",sizeof mood);
    str_cpy(mood+str_len(mood),a->y>15?" & busy":a->y< -15?" & still":" & steady",16);
    cv_bg=selected?0xfe72:0x9635;
    cv_rect(8,31,36,15,cv_bg);
    const char *tag=wait?"NEXT":moving?"GO":selected?"AIM":"NOW";
    amb_text(26-text_w(&AF_TONO_LABEL,tag)/2,34,tag,0x1022,4);
    cv_bg=ABG;
    cv_text(51,30,&AF_M,mood,AINK);
    cv_text_r(230,33,&AF_TONO_LABEL,wait?"Next bar":moving?"Moving":selected?"Preview":"Live",TE_DARK?0xfe72:amb_accent_text(0),ABG);
    explore_field(0);
    for(int i=10;i<231;i+=6)cv_rect(i,106,3,1,0xacf0);
    for(int i=52;i<147;i+=6)cv_rect(120,i,1,3,0xacf0);
    if(selected){
        for(int i=10;i<231;i+=4)cv_rect(i,y,2,1,0x836a);
        for(int i=67;i<144;i+=4)cv_rect(x,i,1,2,0x836a);
    }
    int u=now_x,v=now_y;
    for(int i=1;i<=travel.past;i++){
        const compass_move_t *m=&compass_past(-i)->move;
        int h=120+compass_light(m),k=explore_y(4*explore_activity(m));
        cv_line(u,v,h,k,0x9dfc);compass_dot(h,k,-1,0);u=h;v=k;
    }
    int dx=x-now_x,dy=y-now_y,n=through_abs(dx);
    if(through_abs(dy)>n)n=through_abs(dy);
    unsigned tick=fm1_ms;
    if(selected){
        for(int i=0;i<n;i++)if((i+tick/110)%7<4)
            cv_rect(now_x+i*dx/n,now_y+i*dy/n,1,1,0xfe93);
    }
    int pulse=zen_sin(tick/3);
    explore_glow(now_x,now_y,15+pulse/96,0xff13);
    explore_diamond(now_x,now_y,6,0xfdd0);
    explore_diamond(now_x,now_y,5,0xffff);
    explore_cross(now_x,now_y,8,0xffbc);
    cv_rect(now_x-1,now_y-1,3,3,0xfed2);
    cv_rect(now_x,now_y,1,1,0xffff);
    if(selected && t<222){
        explore_glow(x,y,12+pulse/61,0xfbe9);
        explore_diamond(x,y,7,0x10a3);
        explore_diamond(x,y,6,0xfc8a);
        explore_diamond(x,y,3,0x10a3);
        explore_cross(x,y,2,0xffff);
    }
}
static void explore_detail(void)
{
    int x=travel.aim.x,y=travel.aim.y;
    explore_field(1);
    int w=x< -65?0:x< -18?1:x<18?2:x<65?3:4;
    int h=y< -65?0:y< -18?1:y<18?2:y<65?3:4;
    cv_rect(119,20,1,30,ALINE);
    amb_text(9,20,"ALGORITHM",TE_DARK?0xfe72:amb_accent_text(0),9);
    amb_text(126,20,"SELECT",amb_accent_text(1),6);
    cv_text(9,31,&AF_M,((const char *const[]){"Mellow lows","Darker chords","Warm chords","Clearer highs","Airy highs"})[w],AINK);
    cv_text(126,31,&AF_M,((const char *const[]){"Long rests","Fewer notes","Even pulse","More answers","Shorter rests"})[h],AINK);
    unsigned step=FS*60u/(amb.global[G_BPM]*4u);
    int width=(((ambr.step-1)&15)*14+ambr.phase*14/step);
    for(int i=0;i<4;i++){
        cv_rect(8+56*i,55,54,2,ALINE);
        if(song.playing)cv_rect(8+56*i,55,clamp(width-i*56,0,54),2,travel.aim.left==EXPLORE_WAIT?0xfe72:0x9dfc);
    }
}
