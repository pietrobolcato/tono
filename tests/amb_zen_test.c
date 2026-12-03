/* SPDX-License-Identifier: GPL-3.0-only */
#define AMB_MAIN unused_amb_main
#include "amb_native_test.c"

/* Compare pixels at a frozen transport position. This isolates the response to a
 * note and to the travel knob from the ordinary motion of each landscape. */
static uint32_t zen_image(unsigned scene,int open)
{
    ambr.zen_train=scene>=4;ambr.step=2+(scene<4?scene*32:(scene-4)*64);
    travel.colour=open*4;amb_draw_zen();
    return st_crc32(host_screen,sizeof host_screen);
}

/* Walk the seeded route for just over two hours at 64 BPM. An old seven-stop
 * trip had the very same biome at every cell seven apart. */
static void check_route(void)
{
    unsigned visited=0,changed=0,seeded=0;
    for(unsigned cell=0;cell<512;cell++){
        unsigned world=cell*512+64;
        zen_stop_t stops[4], others[4];
        zen_stops(stops,world,17);
        zen_stops(others,world,157);
        zen_region_t here=zen_region(stops,world);
        unsigned biome=stops[cell&3].biome;
        assert(here.weight[biome]==255);
        visited|=1u<<biome;
        seeded+=biome!=others[cell&3].biome;
        zen_stops(stops,world+7*512,17);
        changed+=biome!=stops[(cell+7)&3].biome;
        zen_stops(stops,world,17);
        zen_region_t end=zen_region(stops,(cell+1)*512-1);
        zen_stops(stops,(cell+1)*512,17);
        zen_region_t next=zen_region(stops,(cell+1)*512);
        assert(zen_abs(end.lift-next.lift)<=1);
        assert(!memcmp(end.weight,next.weight,sizeof end.weight));
    }
    assert(visited==(1u<<Z_BIOMES)-1 && changed>300 && seeded>300);
}

/* At the right portal daylight is on the left; the exit reverses it. */
static void check_tunnel(void)
{
    unsigned seed=17,h=amb_hash(seed),start=512+(h&2047),length=440+((h>>12)&255);
    int positions[]={-116,120,240,length+120,length+356};
    int left[]={0,0,1,1,0},right[]={0,1,1,0,0};
    uint16_t daylight=0xffff,wall=RGB(28,32,35);
    for(unsigned i=0;i<NELEM(positions);i++){
        cv_begin(240,120,daylight);
        zen_tunnel(start+positions[i],seed);
        cv_blit_cells(0,0);
        assert(swap16(host_screen[50*240+6])==(left[i]?wall:daylight));
        assert(swap16(host_screen[50*240+234])==(right[i]?wall:daylight));
    }
    /* The outer jamb reaches the sloping footing on both approaches. */
    for(int side=-1;side<=1;side+=2){
        cv_begin(240,120,daylight);
        zen_portal(120,side,wall,RGB(39,43,46),RGB(20,24,27));
        cv_blit_cells(0,0);
        int jamb=120+(side<0?-71:70);
        for(int y=150;y<200;y++)
            assert(swap16(host_screen[y*240+jamb])!=daylight);
    }
    unsigned kinds=0;
    for(seed=0;seed<32;seed++){
        h=amb_hash(seed);start=512+(h&2047);
        int gallery=((h>>24)&3)==0;
        kinds|=1u<<gallery;
        for(unsigned advance=0;advance<120;advance+=19){
            unsigned pos=240+advance;
            cv_begin(240,120,daylight);
            zen_tunnel(start+pos,seed);
            cv_blit_cells(0,0);
            /* Follow the same arch as it passes the window. */
            unsigned x=96+35-advance;
            assert((swap16(host_screen[104*240+x])==daylight)==gallery);
            assert(swap16(host_screen[59*240+x])!=daylight);
        }
    }
    assert(kinds==3);

}

/* A weather change alters cloud contrast at a fixed position. Wind carries
 * that same silhouette sideways, including across a cloud-cell boundary. */
static void check_cloud_motion(void)
{
    uint16_t sky=RGB(16,24,32);
    static uint8_t mask[240*120];
    for(unsigned distance=124;distance<132;distance++){
        cv_begin(240,120,sky);
        zen_clouds(distance,17,100,sky,0);
        unsigned count=0;
        for(int i=0;i<240*120;i++){
            mask[i]=cv_px[i]!=swap16(sky);
            count+=mask[i];
        }
        assert(count>240 && count<240*120);
        cv_begin(240,120,sky);
        zen_clouds(distance+1,17,90,sky,0);
        for(int y=0;y<120;y++)for(int x=0;x<239;x++)
            assert((cv_px[y*240+x]!=swap16(sky))==mask[y*240+x+1]);
    }
}

int main(void)
{
    zen_stop_t snowy[4]={{Z_ALPS,0},{Z_SEA,0},{Z_TOWN,0},{Z_WOODS,0}};
    unsigned eligible=0;
    for(unsigned seed=0;seed<96;seed++){
        int cold=zen_snow_weight(snowy,64,seed);
        assert(cold==0 || cold==255);
        eligible+=cold!=0;
        assert(zen_snow_weight(snowy,255,seed)==(cold?128:0));
        assert(zen_snow_weight(snowy,383,seed)==0);
        assert(zen_snow_weight(snowy,650,seed)==0);
    }
    assert(eligible>0 && eligible<96);
    unsigned phases=0;
    for(unsigned dusk=0;dusk<96;dusk++){
        zen_update_moon(4,123);
        zen_update_moon(-25,123);
        unsigned phase=ambr.train_moon_phase;
        phases|=1u<<phase;
        zen_update_moon(-20,123);
        zen_update_moon(-64,777);
        assert(ambr.train_moon_phase==phase);
        cv_begin(240,120,0);
        zen_moon(60,60,phase,0xffff);
        assert((cv_px[60*240+60+(phase<=4?8:-8)]!=0)==(phase!=0));
        assert((cv_px[60*240+60]==swap16(0xffff))==(phase>=2 && phase<=6));
        if(!phase)for(unsigned k=0;k<240*120;k++)assert(!cv_px[k]);
    }
    assert(phases==255);
    check_cloud_motion();
    uint16_t clear=RGB(18,24,32);
    for(unsigned seed=0;seed<8;seed++){
        cv_begin(240,120,clear);
        zen_stratus(199,seed,20*16,clear);
        for(int i=0;i<240*120;i++)assert(cv_px[i]==swap16(clear));
        zen_stratus(199,seed,100*16,clear);
        for(int i=0;i<240*120;i++)assert(cv_px[i]!=swap16(clear));
    }
    /* A growing front crosses the window in sections. At intermediate
     * cover the sun-height strip must still have an opening on the left. */
    cv_begin(240,120,clear);
    zen_stratus(3072,1650,50*16,clear);
    unsigned front_pixels=0;
    for(int x=0;x<240;x++)front_pixels+=cv_px[80*240+x]!=swap16(clear);
    assert(front_pixels>20 && front_pixels<220);
    assert(cv_px[80*240]==swap16(clear));
    /* The underside keeps its altitude while cloud cover thickens.
     * Use the lower display strip to include the wisps below the ceiling. */
    uint8_t underside[240];
    for(int cover=96;cover<=100;cover++){
        cv_begin(240,120,clear);
        cv_oy=-100;
        zen_stratus(199,17,cover*16,clear);
        for(int x=0;x<240;x++){
            int y=119;
            while(y>=0 && cv_px[y*240+x]==swap16(clear))y--;
            assert(y>=0);
            if(cover==96)underside[x]=y;
            else assert(y==underside[x]);
        }
        cv_oy=0;
    }
    cv_begin(240,120,clear);
    cv_oy=-100;
    zen_stratus(199+3*14,17,100*16,clear);
    for(int x=0;x<237;x++){
        int y=119;
        while(y>=0 && cv_px[y*240+x]==swap16(clear))y--;
        assert(y==underside[x+3]);
    }
    cv_oy=0;
    unsigned clear_sky=0,overcast=0,wet=0,observations=0;
    for(unsigned seed=0;seed<32;seed++)for(unsigned t=0;t<65536;t+=32){
        zen_stop_t stops[4];
        zen_stops(stops,t/2,seed);
        int w=zen_weather16(stops,t/2,t,0);
        clear_sky+=!w;overcast+=w>=100*16;wet+=w>104*16;observations++;
    }
    assert(clear_sky>observations/2 && overcast>0 && wet>0);
    printf("Neutral Travel: %u cloudless, %u fully overcast (including rain), %u total samples.\n",clear_sky,overcast,observations);
    unsigned strikes=0;
    for(unsigned t=0;t<32768;t++){
        int flash=zen_lightning(t,29,24,0);
        assert(!zen_lightning(t,29,0,0));
        assert(!zen_lightning(t,29,24,255));
        if(flash)strikes++;
    }
    assert(strikes>0 && strikes<800);
    check_route();
    check_tunnel();
    memset(amb_nor,255,sizeof amb_nor);ui_power_on();amb_init();
    unsigned garden_seed=amb.policy.seed;
    /* The near hill at this mixed dunes/woodland boundary must keep
     * one material under the dunes and trees; only the pole crosses it. */
    amb.policy.seed=6474;ambr.zen_train=1;ambr.train_session_seed=0;
    travel.colour=32;ambr.step=81;ambr.phase=0;
    amb_draw_zen();
    unsigned edges=0;
    for(int x=1;x<240;x++)edges+=host_screen[231*240+x]!=host_screen[231*240+x-1];
    assert(edges<=2);
    amb.policy.seed=garden_seed;
    press(B_PLAY);
    unsigned first=ambr.train_session_seed;
    assert(first && amb.policy.seed==garden_seed);
    uint32_t first_frame=zen_image(4,0);
    press(B_PLAY);press(B_PLAY);
    assert(ambr.train_session_seed==first);
    ui_power_on();amb_init();frames(80);press(B_PLAY);
    assert(ambr.train_session_seed && ambr.train_session_seed!=first && amb.policy.seed==garden_seed);
    assert(zen_image(4,0)!=first_frame);
    ui_power_on();amb_init();
    fm1_in.buttons|=1u<<panel.btn[B_HOME];frame();press(B_ARP);
    fm1_in.buttons&=~(1u<<panel.btn[B_HOME]);frame();
    assert(ambr.zen && ambr.zen_train && !ambr.view);
    ambr.dirty=1;amb_draw();
    uint64_t sent=ui_sent_px;
    ambr.dirty=1;amb_draw();
    assert(ui_sent_px==sent);
    song.playing=1;fm1_in.notes=1;amb_leds();
    for(unsigned i=0;i<FM1_NCOL;i++)
        assert(!(fm1_led[i] | fm1_led_dim[i] | fm1_led_breath[i] | fm1_led_mid[i] | fm1_led_hi[i]));
    song.playing=0;fm1_in.notes=0;
    turn(EN_ALGO,4);assert(travel.wanted==4);
    press(B_SCL);assert(!ambr.zen_train && ambr.zen);
    press(B_SCL);assert(ambr.zen_train && ambr.zen);
    amb_prepare();trk[0].engine=trk[0].eng_req;trk[0].xf_on=0;
    trk_note_on(&trk[0],60,88);
    zen_layer_t layer=zen_read_layer(0);
    assert(layer.hit && layer.note==60);
    fm1_ms+=600;assert(!zen_read_layer(0).hit);
    trk[0].p[P_MUTE]=1;trk_note_on(&trk[0],65,96);
    assert(!zen_read_layer(0).hit);
    trk[0].p[P_MUTE]=0;
    for(unsigned scene=0;scene<11;scene++){
        fm1_ms+=600;
        uint32_t idle=zen_image(scene,0);
        trk_note_on(&trk[0],61,91);
        assert((zen_image(scene,0)!=idle)==(scene<4));
        assert(zen_image(scene,16)!=zen_image(scene,-16));
    }
    /* Slide through each route boundary. A one-tick crossing must not
     * repaint a whole town, sea, or a forest in a single step. */
    static uint16_t previous[240*240];
    ambr.zen_train=1;travel.colour=0;
    for(unsigned boundary=1;boundary<=7;boundary++){
        ambr.step=boundary*64;ambr.phase=FS*60u/(amb.global[G_BPM]*4u)-1;
        amb_draw_zen();memcpy(previous,host_screen,sizeof previous);
        ambr.step++;ambr.phase=0;amb_draw_zen();
        unsigned changed=0;for(unsigned i=0;i<240*240;i++)changed+=previous[i]!=host_screen[i];
        assert(changed<240*240/4);
    }
    press(B_HOME);assert(!ambr.zen && !ambr.view);
    amb_leds();
    assert(fm1_led[panel.btn[B_PLAY]>>3] & (1u<<(panel.btn[B_PLAY]&7)));
    puts("Zen LED blackout and restore, HOME controls, actual onset, decay, muted voice and exit PASS");
    return 0;
}
