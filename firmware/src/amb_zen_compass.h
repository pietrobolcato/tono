/* SPDX-License-Identifier: GPL-3.0-only
 * The listening room sky at 240 x 240. Sample x^1.35 and the bell
 * exp(-((y-161)/78)^2) every two pixels. No floats or audio RNG. */
static const uint8_t sky_x[]={
    0,0,1,2,3,3,4,6,7,8,9,10,11,13,14,15,
    17,18,20,21,23,24,26,27,29,31,32,34,36,37,39,41,
    43,45,46,48,50,52,54,56,58,60,62,64,66,68,70,72,
    74,76,78,80,82,85,87,89,91,93,96,98,100,102,105,107,
    109,111,114,116,118,121,123,126,128,130,133,135,138,140,143,145,
    148,150,153,155,158,160,163,165,168,170,173,176,178,181,183,186,
    189,191,194,197,199,202,205,207,210,213,216,218,221,224,227,230,
    232,235,238,241,244,246,249,252,
};
static const uint8_t sky_y[]={
    4,4,4,5,5,6,7,7,8,9,10,11,12,13,14,15,
    17,18,20,21,23,25,27,29,31,34,36,39,42,45,48,51,
    54,58,62,65,69,73,78,82,87,91,96,101,106,111,117,122,
    127,133,138,144,149,155,161,166,172,177,183,188,193,199,204,208,
    213,218,222,226,230,234,237,240,243,246,248,250,252,253,254,255,
    255,255,255,254,253,252,250,248,246,243,240,237,234,230,226,222,
    218,213,208,204,199,193,188,183,177,172,166,161,155,149,144,138,
    133,127,122,117,111,106,101,96,
};
/* Initial star positions from the listening room's sine hash. */
static const uint8_t sky_stars[]={
    54,133,134,174,77,152,86,100,91,26,70,91,185,147,194,102,
    20,165,78,42,233,165,97,20,129,153,71,132,221,38,129,71,
    60,25,221,123,35,79,174,131,14,112,150,164,72,71,210,8,
    52,112,37,123,22,2,24,173,204,169,50,149,48,12,73,157,
    81,97,235,107,65,175,186,87,92,55,189,14,90,11,222,16,
    86,34,200,96,30,151,7,123,76,100,29,20,113,171,135,29,
    203,171,9,9,60,113,19,43,32,96,33,80,120,54,53,75,
    215,106,238,171,130,116,160,75,155,137,180,124,68,148,235,165,
    107,166,234,53,236,65,91,31,237,108,74,171,101,60,158,182,
    4,56,37,91,220,5,122,126,51,37,103,99,222,110,73,36,
    11,179,117,112,15,9,140,34,109,11,142,155,184,79,225,72,
    37,15,98,140,94,147,73,100,172,126,195,136,237,26,183,103,
    171,62,156,121,143,161,149,49,126,106,160,61,91,109,237,60,
};
/* Horizontal spans clip to the current half of the LCD. */
static void sky_span(int x,int y,int r,uint16_t colour,int pct)
{
    y+=cv_oy;
    if((unsigned)y>=120)return;
    for(int j=x-r;j<=x+r;j++)if((unsigned)j<240){
        uint16_t *p=cv_px+240*y+j;
        *p=pct>=100?colour:ux_mix(*p,colour,pct);
    }
}
static void sky_halo(int x,int y,int r,uint16_t ink,int pct)
{
    for(int i=-r;i<=r;i++)sky_span(x,y+i,(isqrt32(4*(r*r-i*i))+1)/2,ink,pct);
}
/* Only the wave amplitude follows the envelopes. The phase keeps running
 * through note attacks, rests and changes of instrument. Q8, 320 ms lag. */
static struct {
    unsigned stamp;
    int16_t value[5];
} sky_flow __attribute__((section(".pool")));
static int sky_follow(int i,int target,int dt)
{
    int x=sky_flow.value[i];
    x+=(target*256-x)*dt/(320+dt);
    sky_flow.value[i]=x;
    return (x+128)>>8;
}
static void sky_ribbons(unsigned ms)
{
    static const uint16_t tint[]={RGB(236,144,94),RGB(156,209,232),RGB(227,154,188),RGB(246,210,131)};
    unsigned dt=ms-sky_flow.stamp;
    sky_flow.stamp=ms;
    if(dt>500)dt=40;
    int glow=sky_follow(4,4*clamp(journey.energy+4,0,8),dt);
    for(int k=0;k<4;k++){
        zen_layer_t l=zen_read_layer(k);
        /* Q6 brightness follows the live envelope and the mixed level. */
        int play=sky_follow(k,clamp((4*l.body+l.hit)*trk[k].p[P_LEVEL]/256,0,64),dt);
        for(int x=0;x<240;x++){
            int y=184+12*k+(((8+2*k)*zen_sin((x*44+5)/10+ms/47+199*k)+
                5*zen_sin((x*815+50)/100+256-163*k-ms/38)+
                (glow+play)*zen_sin((x*1076+50)/100+ms/13)/16+
                play*zen_sin((x*2934+50)/100+ms/5)/32+64)>>7);
            for(int j=0;j<63 && y+j<240;j++){
                uint16_t *p=cv_px+240*(y+j-120)+x;
                /* Packed RGB565 interpolation, 14/32 ink. */
                unsigned v=(*p|((unsigned)*p<<16))&0x07e0f81fu;
                v=((v*18+0x00a00004u*14)>>5)&0x07e0f81fu;
                *p=v|(v>>16);
                if(j<11)*p=ux_mix(*p,tint[k],j?(j<5?9:4):46+3*glow/4+27*play/64);
            }
        }
    }
}
static void sky_back(unsigned ms,int top)
{
    for(int y=0;y<120;y+=2){
        int f=sky_y[(y+top)/2];
        for(int x=0;x<240;x+=2){
            int u=sky_x[x/2],w=(int)(amb_hash(x*305+y+top)&255)-128;
            int r=11*256+u*(83+((121*f)>>8))+14*f+3*w;
            int g=25*256+u*(18+((52*f)>>8))+33*f+3*w;
            int b=47*256+u*(18+((5*f)>>8))+43*f+3*w;
            uint16_t *p=cv_px+y*240+x;
            p[0]=p[1]=p[240]=p[241]=RGB((r+512)>>8,(g+512)>>8,(b+512)>>8);
        }
    }
    for(unsigned i=0;i<sizeof sky_stars;i+=2){
        int x=sky_stars[i],y=sky_stars[i+1],r=(i+2)%34==0;
        int light=(58+zen_sin((i/2+1)*163+ms/(4+(239-x)/27))/5)*(244-y)/244;
        /* Drift behind the fixed route. The brightest stars pass faster.
         * A 256-column loop wraps offscreen, with fractional edge coverage
         * so even a one-pixel star slides instead of jumping a column. */
        if(y+1<top || y>top+120)continue;
        unsigned speed=3+((i>>1)&3)+3*r;
        unsigned q=((x+4u)<<8)-((ms*speed)>>4);
        int left=(int)((q>>8)&255)-4, part=(light*(q&255)+128)>>8;
        uint16_t ink=r?RGB(214,234,250):RGB(255,239,212);
        for(int j=-r;j<=r;j++){
            int w=j?0:r;
            sky_span(left-w,y+j,0,ink,light-part);
            if(w){
                sky_span(left,y,0,ink,light);
                sky_span(left+1,y,0,ink,light);
            }
            sky_span(left+1+w,y+j,0,ink,part);
        }
    }
    if(top)sky_ribbons(ms);
}
static void sky_marks(uint8_t *x,int lo,unsigned ms)
{
    uint8_t *y=x+9;
    for(int i=lo+1;i<9;i++){
        int dx=x[i]-x[i-1],dy=y[i]-y[i-1],d=dx*dx+dy*dy,n=isqrt32(d);
        if(n*n<d)n++;
        for(int j=0;j<n;j++)if(i<=4 || j%6<3)
            sky_span((x[i-1]*n+dx*j+n/2)/n,(y[i-1]*n+dy*j+n/2)/n,0,
                i<=4?RGB(167,225,250):RGB(255,227,168),i<=4?76:96);
    }
    for(int i=lo;i<9;i++)if(i!=4){
        uint16_t c=i<4?RGB(177,229,253):RGB(255,219,152);
        sky_halo(x[i],y[i],5,c,14);sky_halo(x[i],y[i],3,RGB(18,35,49),96);
        for(int j=-3;j<=3;j++){
            int r=3-zen_abs(j);
            if(i<4)sky_span(x[i],y[i]+j,r,c,100);
            else{sky_span(x[i]-r,y[i]+j,0,c,100);sky_span(x[i]+r,y[i]+j,0,c,100);}
        }
        sky_span(x[i],y[i],0,c,100);
    }
    static const uint8_t rings[]={22,16,11,8,5},widths[]={8,6,4,2,1,1,0,0,0,0};
    for(int i=0;i<5;i++){
        int r=rings[i];
        sky_halo(x[4],y[4],r+((r*zen_sin(ms/3)+2880)/1152-2),RGB(255,223,154),5+(22-r)*6/5);
    }
    for(int i=-9;i<=9;i++)sky_span(x[4],y[4]+i,widths[zen_abs(i)],RGB(255,248,228),100);
    sky_halo(x[4],y[4],3,0xffff,100);
    for(int i=-1;i<=1;i++)sky_span(x[4],y[4]+i,!i,RGB(255,229,173),100);
    /* The LCD consumes big-endian pixels. Finish blending first. */
    for(int j=0;j<240*120;j++)cv_px[j]=swap16(cv_px[j]);
    if(!cv_oy){
        static const uint32_t logo[]={0xf8000,0x20000,0x2338c,0x24a52,0x24a52,0x2324c};
        for(int j=0;j<6;j++)for(int i=0;i<19;i++)if(logo[j]&(0x80000u>>i))
            cv_rect(9+2*i,8+2*j,2,2,RGB(248,242,229));
    }
}
static void zen_compass(void)
{
    unsigned ms=fm1_ms;
    int lo=4-travel.past;
    compass_move_t live=compass_current();
    compass_project();
    uint8_t xy[18]={0},*py=xy+9;
    for(int t=0;t<9;t++){
        int i=t&1?4-(t+1)/2:4+t/2;
        if(i<lo)continue;
        static const int8_t activity[]={0,9,-7,15,-15,-5};
        const compass_move_t *m=compass_node(&live,i);
        int light=compass_light(m),busy=clamp(activity[m->stage]+2*m->energy,-18,17);
        int x=120+light+light/33,y=105-4*busy+busy/6;
        for(int f=0,u=x,v=y;;f++){
            xy[i]=clamp(u,11,229);py[i]=clamp(v,28,180);
            int j=lo;
            for(;j<9;j++)if(j!=i && xy[j]){
                int dx=xy[j]-xy[i],dy=py[j]-py[i];
                if(dx*dx+dy*dy<225)break;
            }
            if(j==9 || f==50)break;
            u=x+zen_sin(f*391+256)*(48+3*f)/512;
            v=y+zen_sin(f*391)*(48+3*f)/512;
        }
    }
    compass_smooth(xy,lo,ms);
    for(int top=0;top<240;top+=120){
        cv_begin(240,120,0);cv_oy=-top;
        sky_back(ms,top);sky_marks(xy,lo,ms);
        cv_oy=0;cv_blit_cells(0,top);
    }
}
