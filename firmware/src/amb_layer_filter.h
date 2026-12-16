/* SPDX-License-Identifier: GPL-3.0-only */
/* Full-rate, contiguous output for the spectrum. Only the visible layer
 * records; while the UI reads a complete frame the audio writer parks. */
static volatile int16_t amb_wave[AMB_SCOPE_N];
static volatile uint32_t amb_wave_ms;
static void amb_scope_sound(const int32_t *b,unsigned n)
{
    unsigned pos=amb_scope_fill;
    for(unsigned i=0;i<n && pos<AMB_SCOPE_N;i++)amb_wave[pos++]=clamp(b[i]>>3,-32767,32767);
    amb_wave_ms=fm1_ms;amb_scope_fill=pos;
}
/* Matched one-pole coefficients, Q15, at the engine sample rate. */
static void amb_filter_process(unsigned k,int32_t *b,unsigned n,unsigned setting)
{
    static const uint16_t coefficient[]={371,578,921,1438,2253,3530,4351,5345,6681,8126,9817,11843,14230,19423,24873,29414};
    static int32_t last[NTRK][6] __attribute__((section(".lowbuf")));
    unsigned previous=amb_filter_previous[k];
    unsigned next=(setting&48)?setting:0;
    unsigned fade=next?(previous?0:1):(previous?2:0);
    if(!next)setting=previous;
    amb_filter_previous[k]=next;
    unsigned mode=(setting>>4)&3,shape=(setting>>8)&15;
    int band=mode==3 && (setting&64);
    unsigned slope=band?(setting>>12)&7:mode==3?0:((setting>>6)&3)|((setting>>10)&4);
    int svf=shape || mode==3 || slope>=2;
    unsigned pos=amb_scope_fill;
    int capture=amb_scope_target==k+1 && amb_scope_page==5 && pos<AMB_SCOPE_N;
    if(mode){
        int a22=amb_stereo_engine(trk[k].engine);
        unsigned channels=a22?2:trk[k].engine==ENGI_DRUM && dx_xon?6:1;
        int a=coefficient[setting&15];
        static const uint8_t pitch[]={20,29,38,48,57,66,71,75,80,85,89,94,99,108,117,127};
        const tsvf_t *coef=0;int damping=amb_filter_damping(shape,mode==3);
        int freq=pitch[setting&15]<<8;
        if(setting>>16){
            int hz=amb_frequency_hz(setting&15,setting>>16),i=0;
            while(i<14 && amb_filter_hz[i+1]<hz)i++;
            int t=(hz-amb_filter_hz[i])*256/(amb_filter_hz[i+1]-amb_filter_hz[i]);
            a=coefficient[i]+((coefficient[i+1]-coefficient[i])*t>>8);
            freq=pitch[i]*256+(pitch[i+1]-pitch[i])*t;
        }
        if(svf)coef=amb_cached_coef(k,1,freq,&damping,band?0:slope);
        /* Blend only the changing insert. Keep its cutoff, poles and
         * state running continuously, including on a returning phrase. */
        int blend=k<4 && !ambr.handoff[k]?expression[k].soften[EX_FILTER]>>7:0;
        int32_t dry[CTL];
        for(unsigned c=0;c<channels;c++){
            int32_t *buf=!c?b:a22?voice_bank[k].a22.side:c==1?dx_sl:c==2?dx_sr:dx_sb[c-3];
            int32_t *state=amb_filter_state[k][c];
            if(fade){
                if(fade==1){state[0]=0;state[1]=clamp(buf[0],-524288,524287)*512;}
            }
            if(fade || blend)memcpy(dry,buf,sizeof *dry*(n<CTL?n:CTL));
            if(svf){
                int gain=mode==3 && !band?(int8_t)(setting>>8)>>4:0;
                if(!band && slope>=3 && ((previous^setting)&0x10f0)){state[2]=0;state[3]=clamp(buf[0],-524288,524287)*512;}
                amb_filter_stages(buf,n,state,coef,damping,mode==3?((setting&64)?FT_BANDPASS:FT_BELL):mode-1,slope,amb_peak_q12[gain+6]-4096);
            }else{
                int32_t low=state[1]>>9;
                for(unsigned i=0;i<n;i++){
                    int32_t x=buf[i];
                    low+=(int32_t)((((int64_t)x-low)*a)>>15);
                    buf[i]=mode==1?low:x-low;
                }
                state[0]=0;state[1]=clamp(low,-524288,524287)*512;
            }
            /* Enter and leave the insert continuously over one control block. */
            if(blend)for(unsigned i=0;i<n && i<CTL;i++)
                buf[i]+=((dry[i]-buf[i])*blend)>>7;
            if(fade)for(unsigned i=0;i<n && i<CTL;i++){
                int weight=fade==1?(int)(i+1):(int)(CTL-1-i);
                buf[i]=dry[i]+(((buf[i]-dry[i])*weight)>>CTL_LOG2);
            }
            if(n)amb_slope_edge(buf,n,&last[k][c],previous && next && ((previous^next)&0x70c0));
        }
    }
    if(capture)amb_scope_sound(b,n);
}
