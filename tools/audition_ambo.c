/* SPDX-License-Identifier: GPL-3.0-only */
/* Offline audition. "chord N file.wav" plays identical notes for each preset.
 * "mix", "four" and "bank" write emulator-only fixtures in user slot 1. */
#define AMB_MAIN unused_amb_main
#define AMB_TEST_PRODUCTION_LIBRARY
#include "../tests/amb_native_test.c"

static void setup_space(void)
{
    amb.global[G_RTYPE]=2; amb.global[G_RSIZE]=88; amb.global[G_RDAMP]=64;
    amb.global[G_RMOD]=27; amb.global[G_RPRE]=0; amb.global[G_CDEPTH]=57;
    amb.global[G_CRATE]=42; amb.global[G_WIDTH]=103;
    amb_controls.walk[0]=0;
    amb_anchor_master(&amb);
}

static void place(unsigned k, unsigned role, unsigned patch, unsigned level)
{
    amb_patch(k,role,patch);
    amb_layer_t *l=&amb.layer[k];
    l->base[P_MUTE]=0;
    l->level=level;
    l->speed=0; l->density=100;
    amb_base_revision[k]++;
}

static void fixture(FILE *f, int four)
{
    static const uint8_t bass[16]={36,0,0,43,0,36,0,46,36,0,43,0,39,0,0,43};
    place(0,0,amb_bank[0].count+AMBO_PRIS_SLOT,88);
    place(1,1,four?amb_bank[1].count+AMBO_PRIS_SLOT:0,77);
    place(2,four?0:3,four?amb_bank[0].count+AMBO_PRIS_SLOT:19,65);
    place(3,four?1:4,four?amb_bank[1].count+AMBO_PRIS_SLOT:0,60);
    for(unsigned k=0;k<4;k++){
        amb_layer_t *l=&amb.layer[k];
        l->generated=1;
        l->mode=k==0?3:0;
        if(k<2 || four)l->speed=k==0?2:1;
    }
    if(!four){
        amb.layer[2].generated=amb.layer[3].generated=0;
        memcpy(amb.layer[2].notes,bass,sizeof bass);
        for(unsigned i=0;i<16;i++)amb.layer[2].velocity[i]=i%4?76:101;
        amb.layer[3].drums[0]=0x0101; amb.layer[3].drums[1]=0x1010;
        amb.layer[3].drums[2]=0x4444; amb.layer[3].drums[3]=0x8000;
    }
    assert(amb_valid(&amb));
    ambr.slot=0; amb_save();
    assert(fwrite(amb_nor,1,sizeof amb_nor,f)==sizeof amb_nor);
}

static int valid_slot(unsigned slot)
{return slot==AMBO_PRIS_SLOT || (slot>=AMBO_OLD_SLOTS && slot<AMBO_OLD_SLOTS+NELEM(ambo_presets)-1);}

static void audition(FILE *f, unsigned id, int note, int held)
{
    place(0,0,amb_bank[0].count+id,91);
    ambr.solo=0; amb.layer[0].base[P_PAN]=0;
    amb_base_revision[0]++;
    amb_prepare();
    amb_render(FS/2);
    const unsigned frames=(held ? 40 : note < 0 ? 16 : 24)*FS;
    wav_hdr(f,frames);
    for(unsigned t=0;t<frames;t+=CTL){
        if(t==0 && note>=0)trk_note_on(&trk[0],note,94);
        if(held && t==30*FS/CTL*CTL)trk_note_off(&trk[0],note);
        if(t==0 && note<0){trk_note_on(&trk[0],48,94); trk_note_on(&trk[0],55,80); trk_note_on(&trk[0],64,76);}
        if(note<0 && t==12*FS/CTL*CTL){trk_note_off(&trk[0],48);trk_note_off(&trk[0],55);trk_note_off(&trk[0],64);}
        int32_t out[2*CTL];
        mix_block(out,CTL); amb_output(out,CTL);
        for(unsigned i=0;i<CTL && t+i<frames;i++)wav_put(f,out[2*i],out[2*i+1]);
    }
}

/* A stopped slot for comparison on the target CPU. MIDI channels 1..4
 * play the four patches through exactly the same centred layer settings. */
static void comparison_slot(FILE *f, const unsigned patches[4], int solo_first)
{
    for(unsigned k=0;k<4;k++){
        place(k,0,amb_bank[0].count+patches[k],91);
        amb.layer[k].base[P_PAN]=0;
        if(solo_first && k)amb.layer[k].base[P_MUTE]=1;
        amb_base_revision[k]++;
    }
    assert(amb_valid(&amb));
    ambr.slot=0;amb_save();
    assert(fwrite(amb_nor,1,sizeof amb_nor,f)==sizeof amb_nor);
}

int main(int argc,char **argv)
{
    unsigned patches[4]={AMBO_PRIS_SLOT,AMBO_PRIS_SLOT,AMBO_PRIS_SLOT,AMBO_PRIS_SLOT};
    int is_compare=(argc==3 || argc==7) && !strcmp(argv[1],"compare");
    if(is_compare && argc==7)for(unsigned k=0;k<4;k++){
        char *end;
        unsigned long value=strtoul(argv[2+k],&end,10);
        if(!argv[2+k][0] || *end || !valid_slot((unsigned)value))return 2;
        patches[k]=(unsigned)value;
    }
    int is_bank=argc==3 && !strcmp(argv[1],"bank");
    if(is_bank){
        const char *const sound[]={"AMBO A432","AMBO H963","AMBO DEEP","AMBO ZERO"};
        for(unsigned k=0;k<4;k++){
            unsigned i=0;
            while(i<NELEM(ambo_presets) && strcmp(ambo_presets[i].name,sound[k]))i++;
            if(!i || i==NELEM(ambo_presets))return 2;
            patches[k]=AMBO_OLD_SLOTS+i-1;
        }
    }
    int is_chord=argc==4 && !strcmp(argv[1],"chord");
    int is_held=argc==5 && !strcmp(argv[1],"held");
    int is_note=is_held || (argc==5 && !strcmp(argv[1],"note"));
    if(!is_bank && !is_note && !is_chord && !is_compare && (argc!=3 || (strcmp(argv[1],"mix") && strcmp(argv[1],"four"))))return 2;
    unsigned id=(is_chord || is_note)?(unsigned)atoi(argv[2]):0;
    if((is_chord || is_note) && !valid_slot(id))return 2;
    memset(amb_nor,255,sizeof amb_nor); ui_power_on(); amb_init(); amb_fixture_scene(AMB_SCENE_GARDEN);
    setup_space();
    FILE *f=fopen(argv[argc-1],"wb");if(!f)return 1;
    if(is_chord || is_note)audition(f,id,is_note?atoi(argv[3]):-1,is_held);
    else if(is_compare || is_bank)comparison_slot(f,patches,is_bank);
    else fixture(f,!strcmp(argv[1],"four"));
    return fclose(f);
}
