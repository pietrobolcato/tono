/* SPDX-License-Identifier: GPL-3.0-only
 * The free cursor is an overlay. Journey owns the map and all of its stops. */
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
static void explore_header(void)
{
    const explore_t *a=&travel.aim;
    int left=a->left,wait=left==EXPLORE_WAIT,moving=left && !wait;
    int selected=!a->arrived;
    char mood[26];
    str_cpy(mood,a->x< -15?"Dark":a->x>15?"Bright":"Warm",sizeof mood);
    str_cpy(mood+str_len(mood),a->y>15?" & busy":a->y< -15?" & still":" & steady",16);
    cv_bg=selected?0xfe72:0x9635;
    tono_round(8,31,36,15,2,cv_bg);
    const char *tag=wait?"NEXT":moving?"GO":selected?"AIM":"NOW";
    amb_text(26-text_w(&AF_TONO_LABEL,tag)/2,34,tag,0x1022,4);
    cv_bg=ABG;
    cv_text(51,30,&AF_M,mood,AINK);
    cv_text_r(230,33,&AF_TONO_LABEL,wait?"Next bar":moving?"Moving":selected?"Preview":"Live",TE_DARK?0xfe72:amb_accent_text(0),ABG);
}
/* The live star moves in musical time even if the player goes back to GLO. */
static int explore_position(int left,int *now_x,int *now_y)
{
    const explore_t *a=&travel.aim;
    unsigned step=FS*60u/(amb.global[G_BPM]*4u);
    int t=((a->length-left)*256+ambr.phase*256/step)/a->length;
    t=clamp(t,0,256);t=t*t*(768-2*t)/65536;
    *now_x=120+a->from_x+(a->x-a->from_x)*t/256;
    *now_y=compass_y(a->from_y+(a->y-a->from_y)*t/256);
    return t;
}
static void explore_cursor(int now_x,int now_y,int t)
{
    const explore_t *a=&travel.aim;
    int x=120+a->x,y=compass_y(a->y);
    int selected=!a->arrived;
    int dx=x-now_x,dy=y-now_y,n=through_abs(dx);
    if(through_abs(dy)>n)n=through_abs(dy);
    unsigned tick=fm1_ms;
    if(selected){
        for(int i=10;i<231;i+=4)cv_rect(i,y,2,1,0x836a);
        for(int i=66;i<113;i+=4)cv_rect(x,i,1,2,0x836a);
        for(int i=0;i<n;i++)if((i+tick/110)%7<4)
            cv_rect(now_x+i*dx/n,now_y+i*dy/n,1,1,0xfd6c);
    }
    int pulse=zen_sin(tick/3);
    explore_glow(now_x,now_y,15+pulse/96,0xff13);
    explore_diamond(now_x,now_y,6,0xfdd0);
    explore_diamond(now_x,now_y,5,0xffff);
    explore_cross(now_x,now_y,8,0xffbc);
    cv_rect(now_x-1,now_y-1,3,3,0xfed2);
    cv_rect(now_x,now_y,1,1,0xffff);
    if(selected && t<222 && (n>=8 || !t)){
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
    int w=x< -65?0:x< -18?1:x<18?2:x<65?3:4;
    int h=y< -65?0:y< -18?1:y<18?2:y<65?3:4;
    cv_rect(119,5,1,42,ALINE);
    amb_text(9,6,"ALGORITHM",amb_accent_text(0),9);
    amb_text(126,6,"SELECT",amb_accent_text(1),6);
    cv_rect(9,19,17,2,amb_accent(0));cv_rect(126,19,17,2,amb_accent(1));
    cv_text(9,26,&AF_M,((const char *const[]){"Mellow lows","Darker chords","Warm chords","Clearer highs","Airy highs"})[w],AINK);
    cv_text(126,26,&AF_M,((const char *const[]){"Long rests","Fewer notes","Even pulse","More answers","Shorter rests"})[h],AINK);
}
