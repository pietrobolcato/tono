/* SPDX-License-Identifier: GPL-3.0-only
 * Render from actual voice allocations and envelopes. The audio ISR only
 * timestamps the note; muted, stolen and delayed notes follow the shared engine. */
typedef struct {unsigned hit,body,note;} zen_layer_t;
static zen_layer_t zen_read_layer(unsigned k)
{
    unsigned body=0;
    for(unsigned i=0;i<NVOICE;i++){
        const voice_t *v=&trk[k].v[i];
        if(v->active && v->env_out>0 && (unsigned)v->env_out>body)body=v->env_out;
    }
    unsigned dt=fm1_ms-zen_event[k].ms;
    unsigned hit=dt<480?zen_event[k].velocity*(480-dt)/480:0;
    if(trk[k].p[P_MUTE] || !amb.layer[k].level)hit=body=0;
    return (zen_layer_t){hit,clamp(body>>10,0,31),zen_event[k].note};
}
static int zen_sin(unsigned phase){return SINE[phase&1023u]>>8;}
static int zen_abs(int x){return x<0?-x:x;}
typedef struct {uint16_t sky,ink,far,near,accent,light;} zen_colour_t;
enum { Z_DUNES,Z_ALPS,Z_TOWN,Z_QUAY,Z_SEA,Z_WOODS,Z_BRIDGE,Z_BIOMES };
/* Keep the four adjacent route samples used by the parallax planes on the
 * stack. Scenery depends on world position, so revisiting a tile is stable. */
typedef struct {uint8_t biome,lift;} zen_stop_t;
typedef struct {uint8_t weight[Z_BIOMES];int8_t lift;} zen_region_t;
static void zen_stops(zen_stop_t stops[4],unsigned distance,unsigned seed)
{
    unsigned origin=(distance>>9)-1u;
    for(unsigned i=0;i<4;i++){
        unsigned cell=origin+i,h=amb_hash(seed+cell);
        stops[cell&3]=(zen_stop_t){h%Z_BIOMES,(h>>8)&63};
    }
}
static zen_region_t zen_region(const zen_stop_t stops[4],unsigned route)
{
    unsigned cell=route>>9,phase=route&511;
    zen_stop_t a=stops[cell&3],b=stops[(cell+1)&3];
    zen_region_t r={{0},0};
    int into=clamp((int)phase-128,0,255);
    r.weight[a.biome]=255-into;
    r.weight[b.biome]+=into;
    r.lift=(int)a.lift-32+(((int)b.lift-a.lift)*(int)phase>>9);
    return r;
}
static int zen_ridge(unsigned world,zen_region_t r,int depth,int open)
{
    int wave=zen_sin(world*2)+zen_sin(world*5+83)/3;
    int peak=zen_abs((int)(world&127)-64)+zen_abs((int)(world&63)-32)/2;
    int height=135+depth*26+r.lift/2+wave*(14-open/3)/128;
    height-=r.weight[Z_ALPS]*peak*(55-open/2)/(256*64);
    height+=r.weight[Z_SEA]*(160+depth*24-height)/256;
    return height;
}
/* Three-quarter view of the stone portal just outside the cut. The darker
 * inner arch and converging rails give the opening depth before the wipe. */
static void zen_portal(int edge,int side)
{
    if((side<0 && (edge<=0 || edge>=356)) || (side>0 && (edge>=240 || edge<=-116)))return;
    static const uint8_t arch[]={87,65,53,45,39,35,32,30,30,31,34,38,44,53,66,89};
    uint16_t stone=RGB(89,93,91),trim=RGB(145,147,132),bore=RGB(20,25,28);
    for(int col=0;col<27;col++){
        int x=edge+side*(4*col+2)-2;
        int roof=col/6;
        if(col>=23)roof+=8*(col-22);
        cv_rect(x,roof,4,240-roof,stone);
        cv_rect(x,roof,4,4,trim);
        if(col<3 || col>21){
            for(int y=roof+18;y<240;y+=19)cv_rect(x,y,4,1,RGB(64,70,68));
            continue;
        }
        if(col==3 || col>=20){cv_rect(x,roof+135,4,240-roof-135,trim);continue;}
        int soffit=70+arch[col-4];
        cv_rect(x,soffit-10,4,12,col%3?trim:stone);
        cv_rect(x,soffit,4,240-soffit,bore);
        if(col>=6 && col<19){
            int inner=99+arch[col-5];
            cv_rect(x,inner,4,240-inner,RGB(12,17,21));
        }
    }
    int vanishing=edge+side*50;
    cv_line(vanishing,170,edge+side*18,237,RGB(84,84,79));
    cv_line(vanishing+side*2,170,edge+side*75,237,RGB(96,95,85));
}
/* A side window crosses one seeded tunnel per 16 bars. Both portals move
 * along the same foreground track, so entrance and daylight slide past. */
static void zen_tunnel(unsigned time,unsigned seed)
{
    unsigned h=amb_hash(seed+(time>>12));
    int start=512+(int)(h&2047),position=(int)(time&4095)-start;
    int length=440+(int)((h>>12)&255);
    int left=clamp(240-position,0,240),right=clamp(240-position+length,0,240);
    zen_portal(240-position,-1);
    zen_portal(240-position+length,1);
    if(left>=right)return;
    uint16_t wall=RGB(28,32,35),rib=RGB(39,43,46),sill=RGB(20,24,27);
    /* One bit per route cell selects the architecture for its entire tunnel.
     * In a gallery only masonry is painted: the openings retain the live scene. */
    int gallery=((h>>24)&3)==0;
    if(gallery){
        static const uint8_t curve[]={28,19,14,10,7,5,3,2,1,0};
        for(int x=left;x<right;){
            unsigned phase=(unsigned)(x+position-240)%96;
            int w=clamp(3-(int)(phase%3),1,right-x);
            unsigned column=phase/3;
            if(column>=3 && column<23){
                unsigned offset=column-3;
                int top=68+curve[offset<10?offset:19-offset];
                cv_rect(x,0,w,top-3,wall);
                cv_rect(x,top-3,w,3,rib);
            }else cv_rect(x,0,w,166,wall);
            x+=w;
        }
        cv_rect(left,166,right-left,74,wall);
        cv_rect(left,166,right-left,4,rib);
    }else cv_rect(left,0,right-left,240,wall);
    cv_rect(left,0,right-left,25,sill);
    cv_rect(left,180,right-left,2,rib);
    cv_rect(left,212,right-left,28,sill);
    for(int x=240-position;x<right;x+=96){
        if(x>=left)cv_rect(x,25,clamp(right-x,0,4),187,rib);
        int lamp=x+(gallery?81:38);
        if(lamp>=left+8 && lamp+18<=right){
            /* A dim amber pool under a sconce reads as light on stone. */
            cv_rect(lamp-7,88,24,15,RGB(37,37,34));
            cv_rect(lamp-4,87,18,9,RGB(50,44,35));
            cv_rect(lamp-2,83,14,6,rib);
            cv_rect(lamp,86,10,2,RGB(246,200,125));
        }
    }
    if(left)cv_rect(left,0,3,240,rib);
    if(right<240)cv_rect(right-3,0,3,240,rib);
}
static void zen_train(unsigned time,int open,zen_colour_t p)
{
    unsigned distance=time/2,seed=amb.policy.seed;
    zen_stop_t stops[4];zen_stops(stops,distance,seed);
    zen_region_t climate=zen_region(stops,distance);
    int weather=clamp(50+climate.lift*2-open*2+zen_sin(time/32)/8,0,140);
    int cover=clamp(weather,0,100),rain=clamp(weather-104,0,30);
    int dark=clamp(42-open*2,0,90);
    uint16_t sky=ux_mix(p.sky,RGB(19,28,39),dark),land=ux_mix(p.near,RGB(38,47,53),dark/2);
    uint16_t haze=ux_mix(p.far,sky,44),water=ux_mix(land,sky,66),silhouette=ux_mix(TONO_INK,land,22);
    cv_rect(0,0,240,240,sky);
    for(unsigned i=0;cover<65 && i<32;i++){
        unsigned h=amb_hash(seed+i);
        if(dark>(int)(h&127))cv_pset((h>>8)&255,5+((h>>18)&127),ux_mix(sky,p.light,dark));
    }
    int sx=125+zen_sin(time/6)/2,sy=72+zen_sin(time/9+190)/5;
    if(cover<90)tono_disc(sx,sy,10+open/6,ux_mix(ux_mix(p.accent,p.light,dark),sky,cover));
    if(cover<90 && dark>35)tono_disc(sx+15-(dark-35)/7,sy-4,8+open/6,sky);
    /* Three shallow cloud banks drift at different speeds. Their edges are
     * continuous in world space, including when a new tile scrolls on. */
    uint16_t underside=ux_mix(haze,RGB(109,125,135),45);
    uint16_t middle=ux_mix(sky,RGB(88,103,118),48),ceiling=ux_mix(sky,RGB(51,66,79),60);
    for(int x=0;x<240;x+=3){
        unsigned u=x+distance/6+(seed&1023),v=x+distance/10;
        int lower=cover*2-67+zen_sin(u*4)/9+zen_sin(u*11)/26;
        int mid=lower-35+zen_sin(v*7)/12;
        int upper=mid-49+zen_sin(v*3+173)/10;
        if(lower>0)cv_rect(x,0,3,lower,underside);
        if(mid>0)cv_rect(x,0,3,mid,middle);
        if(upper>0)cv_rect(x,0,3,upper,ceiling);
    }
    for(int j=0;j<3;j++){
        unsigned scroll=distance*2/(4-j);
        uint16_t colour=j==0?haze:j==1?p.far:land;
        for(int x=0;x<240;x+=2){
            unsigned world=scroll+x,route=world*(4-j)/2;
            zen_region_t r=zen_region(stops,route);
            int y=zen_ridge(world,r,j,open);
            cv_rect(x,y,2,240-y,colour);
            if(!j && y<117 && r.weight[Z_ALPS]>128)cv_rect(x,y,2,(118-y)/4+1,p.light);
            if(j==1){
                int settlement=r.weight[Z_TOWN]+r.weight[Z_QUAY];
                if(settlement>32)cv_rect(x,y+3,2,1+settlement/74,silhouette);
            }
            if(j==2){
                int bay=r.weight[Z_QUAY]/2+r.weight[Z_SEA];
                int shore=y+(255-bay)/6;
                if(bay){cv_rect(x,shore,2,bay/8,water);
                    if((world&31)<6)cv_rect(x,shore+bay/16,2,1,p.light);}
                int road=r.weight[Z_TOWN]+r.weight[Z_QUAY];
                if(road){int level=207+zen_sin(world*3)/20;
                    cv_rect(x,level,2,road/32,silhouette);
                    if((world&31)<14 && road>64)cv_rect(x,level+road/64,2,1,p.light);}
                int bridge=r.weight[Z_BRIDGE];
                if(bridge>8){
                    int deck=204+(255-bridge)/7;
                    cv_rect(x,deck,2,3,silhouette);
                    if((world&63)<4)cv_rect(x,deck,2,240-deck,silhouette);
                }
            }
        }
        if(!j)continue;
        for(unsigned i=0;i<9;i++){
            unsigned tile=i+scroll/32,world=tile*32,route=world*(4-j)/2,h=amb_hash(seed+tile+311u*j);
            zen_region_t r=zen_region(stops,route);
            int x=(int)(i*32)-(int)(scroll%32),y=zen_ridge(world,r,j,open);
            int town=r.weight[Z_TOWN],quay=r.weight[Z_QUAY],sea=r.weight[Z_SEA];
            if(j==1 && town+quay/2>(int)(h%160)){
                int height=6+(int)((h>>9)&31)*town/256;
                cv_rect(x,y-height,13+(h&7),height+7,silhouette);
                if(h&4)cv_line_t(x,y-height,x+6,y-height-4,silhouette,2);
                for(int w=4;w<height;w+=5){
                    cv_rect(x+3,y-w,3,2,dark>55?p.light:haze);
                    if(h&1)cv_rect(x+9,y-w,2,2,dark>55?p.light:haze);
                }
            }
            if(j!=2)continue;
            if(quay>(int)(h%200)){
                int py=y+8;
                cv_rect(x,py,21,3,silhouette);cv_rect(x+3,py,2,9,silhouette);
                cv_rect(x+16,py,2,8,silhouette);
                if(h&1){cv_rect(x+8,py-15,2,15,silhouette);cv_line(x+8,py-15,x+22,py-20,silhouette);}
            }else if(sea>(int)(h%224) && (h&3)==0){
                int py=y+(255-sea)/6+sea/11;
                cv_line(x,py,x+15,py,silhouette);cv_line(x+7,py-2,x+7,py-14,silhouette);
                cv_line_t(x+5,py-11,x+2,py-4,p.light,2);
            }else if(r.weight[Z_WOODS]+r.weight[Z_ALPS]/3>(int)(h%223)){
                int height=9+((h>>12)&23);
                cv_rect(x,y-height,2,height,silhouette);
                for(int w=0;w<height-5;w+=2)cv_rect(x-w/4,y-height+w,1+w/2,2,silhouette);
            }
        }
    }
    int pole=248-(int)(time&255);
    cv_rect(pole,85,3,151,silhouette);cv_rect(pole-4,89,12,3,silhouette);
    for(int x=pole-256;x<=pole;x+=256){
        cv_line(x,89,x+128,103,silhouette);cv_line(x+128,103,x+256,89,silhouette);
    }

    for(int i=0;i<rain;i++){unsigned h=amb_hash((unsigned)i+105);
        int x=(h+time/2)&255,y=(int)((h/256+time)&255)-8;cv_line(x,y,x-3,y+7,p.light);}
    cv_rect(0,235,240,5,silhouette);
    zen_tunnel(time,seed);

}
static void zen_contour(unsigned time,int open,zen_layer_t l[4],zen_colour_t p)
{
    int cx[4],cy[4],inverse_radius[4],weight[4];unsigned ph=time/2;
    unsigned scale=65536u/(14+open/3);
    for(unsigned k=0;k<4;k++){
        cx[k]=60+zen_sin(ph+k*229)*(34+open/2)/128;
        cy[k]=60+zen_sin(ph/2+k*347)*(38+open/2)/128;
        inverse_radius[k]=65536/(19+(int)l[k].body/3+(int)l[k].hit/8);
        weight[k]=(int)l[k].note%12;
    }
    /* Each layer owns a spatial band. Even the folded and spiralling fields
     * bend around a struck note and keep widening with its sounding envelope. */
    int bend[120];
    for(int x=0;x<120;x++){
        int displacement=0;
        for(unsigned k=0;k<4;k++){
            int center=12+(int)k*26+weight[k]-5;
            int distance=zen_abs(x-center);
            if(distance<24)displacement+=(24-distance)*((int)l[k].hit/3+(int)l[k].body/2)/32;
        }
        bend[x]=displacement;
    }
    unsigned mode=(time>>9)&3,fade=clamp((int)(time&511)-384,0,127);
    uint16_t tones[6]={p.sky,p.ink,p.far,p.near,p.accent,p.light};
    for(int y=-cv_oy/2;y<(120-cv_oy)/2;y++){
        uint16_t *row=cv_px+(cv_oy+2*y)*240;
        int sy=zen_sin(y*9+ph);
        for(int x=0;x<120;x++){
            int field=1000;
            for(unsigned k=0;k<4;k++){
                int dx=x-cx[k],dy=y-cy[k];
                int d=((dx*dx+dy*dy)*inverse_radius[k]>>16)-weight[k]/3;
                if(d<field)field=d;
            }
            int sx=zen_sin(x*8+ph+3*bend[x]),r=zen_abs(x-60)+zen_abs(y-60)+bend[x];
            int shape[4]={field,2*y+sx/5+bend[x]+zen_sin(x*17+y*6+ph)/12,
                          r+zen_sin(sy+3*r+sx+ph)/5,sy/4+zen_sin(x*12+sy/2+ph+4*bend[x])/3};
            int value=shape[mode]+(shape[(mode+1)&3]-shape[mode])*(int)fade/128;
            unsigned band=(unsigned)(value+512)*scale>>12;
            uint16_t pixel=swap16(tones[(band&15)<3?(band&32?1:4):((band>>4)%4==2?3:(band>>4)%4==1?2:0)]);
            row[0]=row[1]=row[240]=row[241]=pixel;row+=2;
        }
    }
}
/* Preserve the actual scenery through the counters. Use spare space beyond
 * this 120-row strip for a tiny copy, never a second framebuffer. */
static void zen_wordmark(void)
{
    enum {W=42,H=13,X=6,Y=5};
    _Static_assert(CV_MAX>=240*120+W*H,"wordmark scratch fits the canvas");
    uint16_t *under=cv_px+240*120;
    uint16_t ink=swap16(TE_DARK?0xffff:0);
    for(int y=0;y<H;y++)for(int x=0;x<W;x++){
        uint16_t *pixel=&cv_px[(Y+y)*240+X+x];
        under[y*W+x]=*pixel;*pixel=0;
    }
    tono_logo(X+1,Y+1,3,0,0xffff);
    for(int y=0;y<H;y++)for(int x=0;x<W;x++){
        uint16_t *pixel=&cv_px[(Y+y)*240+X+x];
        *pixel=*pixel?ink:under[y*W+x];
    }
}
static void amb_draw_zen(void)
{
    zen_layer_t l[4];for(unsigned k=0;k<4;k++)l[k]=zen_read_layer(k);
    int open=clamp(travel.colour/4,-18,18);
    int darkness=clamp(35-3*open,0,96);
    zen_colour_t p={ux_mix(TE_DARK?RGB(64,86,88):ABG,RGB(20,26,32),darkness),
        TE_DARK?TONO_PAPER:TONO_INK,amb_theme()?amb_accent(1):ALINE,
        amb_theme()?ux_mix(amb_accent(1),TONO_INK,52):ADIM,
        amb_theme()?amb_accent(0):TONO_ORANGE,TONO_PAPER};
    unsigned clock=ambr.step?((ambr.step-1)*16+ambr.phase*16/(FS*60u/(unsigned)(amb.global[G_BPM]*4))):0;
    for(int top=0;top<240;top+=120){
        cv_begin(240,120,p.sky);cv_oy=-top;
        if(ambr.zen_train)zen_train(clock,open,p);else zen_contour(clock,open,l,p);
        cv_oy=0;
        if(!top)zen_wordmark();
        cv_blit_cells(0,top);
    }
}
