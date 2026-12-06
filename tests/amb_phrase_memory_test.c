#define AMB_MAIN amb_test_main
#include "amb_native_test.c"
/* The original acoustic asset groups sixteen samples of the same oscillator
 * phase. This test-only reader is deliberately independent of both playback codecs. */
static unsigned reference_acoustic(const uint8_t *data,const uint16_t *offsets,
                                   const uint32_t *widths,unsigned frame,unsigned period)
{
    unsigned cycle=frame/period, group=(cycle/16)*period+frame%period;
    unsigned width_word=widths[group/8], pos=offsets[group/8];
    for(unsigned i=0;i<group%8;i++){pos+=1+2*(width_word&15);width_word>>=4;}
    unsigned width=width_word&15, bit=(cycle%16)*width;
    unsigned p=pos+1+bit/8, bits=data[p]|((unsigned)data[p+1]<<8);
    return data[pos]+((bits>>(bit%8))&((1u<<width)-1));
}

int main(void)
{
    const unsigned pitches[]={60,62,64,65,67,69,71,72};
    ui_power_on();amb_init();amb.key=0;amb.chord=0;amb_pool_set(4095);
    for(unsigned mode=AMB_LOCKED;mode<=AMB_MARKOV;mode++){
        unsigned chosen[96];
        amb.policy.active[1]=mode;
        for(unsigned pass=0;pass<2;pass++){
            memset(amb_memory,0,sizeof amb_memory);
            for(unsigned i=0;i<96;i++){
                unsigned stock=i<16?pitches[i%8]:70;
                unsigned note=amb_remember(0,stock,0);
                if(pass)assert(note==chosen[i]);else chosen[i]=note;
                if(mode==AMB_LOCKED)assert(note==pitches[i%8]);
                if(i<(mode==AMB_MARKOV?16:8))assert(note==stock);
                if(pass)amb_remember(1,61,0);
            }
        }
        if(mode==AMB_DRIFT){unsigned mutations=0;for(unsigned i=16;i<96;i++)mutations+=chosen[i]==70;assert(mutations);}
        if(mode==AMB_MARKOV){unsigned changes=0;for(unsigned i=17;i<96;i++)changes+=chosen[i]!=chosen[i-1];assert(changes>5);}
    }
    for(unsigned id=AMB_SCENE_NIGHT_WIRE;id<=AMB_SCENE_KILN;id++){
        amb_piece_t p;amb_make_scene(&p,id);assert(amb_valid(&p));
        assert(!memcmp(p.policy.active,amb_generate_recipes[5+id-AMB_SCENE_NIGHT_WIRE].values,3));
        for(unsigned k=0;k<4;k++)assert(p.layer[k].generated);
    }
    for(unsigned i=0;i<NELEM(amb_generate_recipes);i++)
        for(unsigned j=0;j<i;j++)
            assert(memcmp(amb_generate_recipes[i].values,amb_generate_recipes[j].values,4));
    unsigned scene=AMB_SCENE_GARDEN;
    do{
        amb_piece_t p;amb_make_scene(&p,scene);
        unsigned found=0;
        for(unsigned i=0;i<NELEM(amb_generate_recipes);i++)
            if(!memcmp(p.policy.active,amb_generate_recipes[i].values,3) &&
               p.policy.variation==amb_generate_recipes[i].values[3])found++;
        assert(found==1);
        scene=amb_next_piece(scene,1);
    }while(scene!=AMB_SCENE_GARDEN);
    for(unsigned source=2;source<=6;source++){
        const amb_recording_t *r=&amb_recordings[source];
        for(unsigned i=0;i<r->length;i++){
            unsigned code;
            switch(source){
            case 2: code=amb_pcm_violin[i];break;
            case 3: code=reference_acoustic(amb_pcm_cello,amb_pcm_cello_offsets,amb_pcm_cello_widths,i,amb_pcm_cello_period);break;
            case 4: code=reference_acoustic(amb_pcm_piano,amb_pcm_piano_offsets,amb_pcm_piano_widths,i,amb_pcm_piano_period);break;
            case 5: code=amb_pcm_tenor[i];break;
            default: code=reference_acoustic(amb_pcm_flute,amb_pcm_flute_offsets,amb_pcm_flute_widths,i,amb_pcm_flute_period);break;
            }
            assert(amb_recorded_at(0,source,r->pcm,i)==amb_pcm_decode[code]);
        }
    }
    amb_factory(AMB_SCENE_GARDEN);ambr.view=2;ambr.page=2;
    press(B_SAVE);assert(ambr.view==2 && ambr.local_preset==AMB_ALL_GENERATE+1);
    turn(EN_SELECT,1);press(B_REC);
    uint8_t *user=amb_user_recipe(1);assert(amb_recipe_used(user));
    assert(!memcmp(user,amb.policy.active,3) && (user[3]&127)==amb.policy.variation);
    amb_factory(AMB_SCENE_KILN);ambr.view=2;ambr.page=2;
    press(B_SAVE);turn(EN_PRESET,1);press(B_REC);assert(ambr.overwrite);
    press(B_HOME);assert(!ambr.local_preset && user[0]==8);
    ambr.view=2;ambr.page=2;seq_start();
    turn(EN_PRESET,-3);press(B_REC);assert(ambr.generate_queued>AMB_FACTORY_GENERATE);
    amb_commit_generate();assert(amb.policy.active[0]==8 && amb.policy.variation==35);
    /* SAVE captures a pending manual style even before the settle timer. */
    turn(EN_K2,2);press(B_SAVE);turn(EN_SELECT,1);press(B_REC);press(B_REC);
    assert(user[1]==2);seq_stop();
    /* Decoded Radio Check fingerprint from the 0.56 factory speech bank. */
    amb_sample_seek_init();
    uint32_t hash=2166136261u;
    const amb_recording_t *r=&amb_recordings[14];
    for(unsigned b=0;b<(r->length+31)/32;b++){
        const uint8_t *block=r->pcm+b*8;
        amb_seek_t state=speech_seek[b/2];
        if(b%2)state=amb_speech_block(block-8,state,0);
        int16_t out[32];amb_speech_block(block,state,out);
        for(unsigned i=0;i<32;i++)hash=(hash^(uint8_t)(out[i]/256))*16777619u;
    }
    assert(hash==0x9b74e45du);
    puts("Three phrase modes, every factory Generate setup, and lossless strings, flute and speech verified");
}
