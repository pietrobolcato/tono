/* SPDX-License-Identifier: GPL-3.0-only */
#define AMB_MAIN unused_amb_main
#include "amb_native_test.c"

static void choose_slot(unsigned slot)
{
    ambr.view=0;
    ambr.piece_preview=AMB_SCENE_COUNT+slot;
    press(B_REC);
    assert(ambr.piece_preview==255);
}

static void downbeat(unsigned bar)
{
    ambr.step=bar*16;
    amb_step();
}

/* Exercise both recall styles at every duration, from a faster source to a
 * slower destination. Use real generators in opposite directions, including
 * Garden's delayed note queue and its sounding notes' matching offs. */
static void verify_handoffs(void)
{
    for(unsigned mode=1;mode<=2;mode++)for(unsigned length=0;length<4;length++){
        unsigned bars=4u<<length;
        song.playing=0;amb_fixture_scene(AMB_SCENE_303_FELLOWS);
        amb.global[G_BPM]=121;
        song.playing=1;ambr.piece_preview=AMB_SCENE_GARDEN;
        amb_knob(0,-9);amb_knob(0,(int)mode);amb_knob(1,-9);amb_knob(1,(int)length);
        amb_rec();
        assert(recall_bars==bars && recall_layers==mode);
        unsigned sparse=0,full=0;
        for(unsigned bar=0;bar<bars;bar++){
            amb_recall_downbeat();
            for(unsigned t=0;t<16;t++)amb_recall_mix(bar*16+t);
            int delta=((int)amb_pending.global[G_BPM]-121)*(int)(bar+1==bars?16*bar:16*bar+15);
            assert(amb.global[G_BPM]==121+delta/(16*((int)bars-1)));
            for(unsigned k=0;k<4;k++){
                int incoming=mode==RECALL_BY_LAYER?!!(recall_mask&(1u<<k)):bar>=bars/2;
                assert(amb_layer_score(k)==(incoming?&amb_pending:&amb));
                for(unsigned t=0;t<16;t++)if(amb_recall_allows(k,bar*16+t)){
                    if(bar>=bars/4 && bar<bars/2)sparse++;
                    if(bar<bars/4)full++;
                }
            }
            if(mode==RECALL_BY_LAYER && !bar){
                unsigned k=0;while(!(recall_mask&(1u<<k)))k++;
                assert(amb_layer_score(k)->policy.active[0]==8 && amb.policy.active[0]!=8);
                amb_apply_patch(k);
                garden_layer_t *g=&garden_layer[k];g->ready=1;g->role=amb.layer[k].role;
                g->now=g->next_event=0;g->event[0]=(garden_event_t){1,100,62,76,0,0};
                garden_advance(k,4);assert(g->event[0].playing);
                garden_advance(k,100);assert(!g->event[0].velocity);
            }
        }
        assert(mode==RECALL_BY_LAYER?sparse==full:sparse<full/4);
        amb_memory[0].style=AMB_DRIFT;amb_memory[0].count=6;amb_memory[0].rng=1234;
        ambr.recent_valid[0]=1;ambr.recent[0][3]=66;
        amb_recall_downbeat();
        assert(!recall_score_mask && !amb_pending_ready && amb.policy.active[0]==8);
        assert(amb_memory[0].count==6 && amb_memory[0].rng==1234);
        assert(ambr.recent_valid[0] && ambr.recent[0][3]==66);
    }
}
static void verify_paired_pieces(void)
{
    for(unsigned mode=RECALL_TOGETHER;mode<=RECALL_THIN_BUILD;mode++){
        song.playing=0;amb_fixture_scene(AMB_SCENE_PIECE_A);
        for(int direction=1;direction>=-1;direction-=2){
            unsigned target=direction>0?AMB_SCENE_PIECE_B:AMB_SCENE_PIECE_A;
            song.playing=1;
            turn(EN_PRESET,direction);assert(ambr.piece_preview==target);
            amb_knob(0,-9);amb_knob(0,(int)mode);amb_knob(1,-9);amb_knob(1,1);
            press(B_REC);assert(amb_pending_ready);
            for(unsigned bar=0;bar<=(mode==RECALL_TOGETHER?0:8);bar++)amb_recall_downbeat();
            assert(!amb_pending_ready && amb_valid(&amb) && amb.global[G_BPM]==68);
            assert(amb.layer[0].patch==0 && amb.layer[0].role==3 && amb.layer[1].patch==2);
            assert(amb.layer[2].patch==(direction>0?AMB_PAD_LOWER_CHOIR:13));
            assert(amb.layer[3].patch==(direction>0?AMB_PAD_UPPER_CHOIR:4));
        }
    }
}
int main(void)
{
    memset(amb_nor,255,sizeof amb_nor);ui_power_on();amb_init();
    amb_fixture_scene(AMB_SCENE_GARDEN);
    amb.master=600;
    amb.global[G_BPM]=101;
    amb_pool_set(0x295);
    for(unsigned k=0;k<4;k++){
        amb.layer[k].generated=0;
        amb.layer[k].level=50+k;
        amb.layer[k].notes[2]=64+k;
        amb.layer[k].velocity[2]=65;
        amb_controls.trem[k].depth=20+k;
        amb_controls.layer_thinning[k]=10+k;
        amb.grain[k][1]=18+k;
        amb.layer_eq[k][0]=3+k;
    }
    ambr.slot=0;amb_save();
    assert(amb_occupied(0));
    amb_piece_t destination=amb;
    amb_fixture_scene(AMB_SCENE_GARDEN);
    amb_piece_t original=amb;

    song.playing=1;
    turn(EN_PRESET,1);
    turn(EN_K1,1);
    turn(EN_K2,1);assert(recall_length==2);
    turn(EN_K2,-1);assert(recall_length==1);
    choose_slot(0);
    assert(amb_pending_ready && !recall_bar && recall_bars==8);
    press(B_HOME);assert(!amb_pending_ready && !memcmp(&amb,&original,sizeof amb));

    choose_slot(0);
    for(unsigned bar=1;bar<=8;bar++){
        downbeat(bar);
        assert(recall_bar==bar && amb_pending_ready);
        assert(__builtin_popcount((unsigned)recall_mask)==(bar+1)/2);
        for(unsigned k=0;k<4;k++){
            assert(amb.layer[k].reserved==(bar<=4?original:destination).layer[k].reserved);
            if(!(recall_mask&(1u<<k))){assert(amb.layer[k].level==original.layer[k].level);continue;}
            assert(amb.layer[k].level==50+k && !amb.layer[k].generated);
            assert(amb.layer[k].notes[2]==64+k && amb.grain[k][1]==18+k);
            assert(amb_controls.trem[k].depth==20+k && amb_controls.layer_thinning[k]==10+k);
            assert(amb.layer_eq[k][0]==3+k);
        }
        int origin=original.global[G_BPM],difference=destination.global[G_BPM]-origin;
        assert(amb.master==(int)original.master+((int)destination.master-original.master)*(int)(bar-1)/7);
        assert(amb.global[G_BPM]==origin+difference*(int)(bar-1)/7);
        for(unsigned t=1;t<16;t++)amb_recall_mix((bar-1)*16+t);
        if(bar==8)assert(!memcmp(amb.global,destination.global,sizeof amb.global));
        assert(recall_score_mask==recall_mask);
    }
    downbeat(9);assert(!amb_pending_ready && !recall_mask && !recall_bar);
    assert(!memcmp(&amb,&destination,sizeof amb));
    ambr.piece_preview=AMB_SCENE_GARDEN;amb_rec();downbeat(10);
    assert(amb_pending_ready && recall_bar==1);
    song.playing=0;amb_clock(CTL);
    assert(!amb_pending_ready && !recall_bar && amb.global[G_BPM]==original.global[G_BPM]);

    /* Stopped transport and the ordinary Recall option remain immediate and next-bar. */
    choose_slot(0);assert(!amb_pending_ready && amb.master==600);
    song.playing=1;ambr.piece_preview=AMB_SCENE_GARDEN;turn(EN_K1,-1);press(B_REC);
    assert(amb_pending_ready && !recall_bars);downbeat(1);
    assert(!amb_pending_ready && amb.master==original.master);

    /* A saved personal take can coexist with the outgoing take until the
     * last bar. Existing voices continue reading the bank they started on. */
    song.playing=0;amb_fixture_scene(AMB_SCENE_GARDEN);
    amb_patch(0,6,AMB_MIC_SOURCE);amb_patch(1,6,AMB_MIC_SOURCE);
    amb_take_t *live=amb_current_take();
    live->format=1;live->root=60;live->length=256;
    for(unsigned i=0;i<8;i++)live->block[i][1]=4;
    ambr.slot=1;amb_save();assert(amb_occupied(1));
    live->block[0][1]=7;
    voice_t old={0},next={0},other={0};
    unsigned outgoing=take_active;
    trk[0].p[P_E0]=trk[1].p[P_E0]=AMB_MIC_SOURCE;
    amb_sample_on(&trk[0],&old);
    song.playing=1;ambr.piece_preview=AMB_SCENE_COUNT+1;
    turn(EN_K1,1);turn(EN_K2,-1);press(B_REC);
    downbeat(1);assert(recall_mask==1 && take_active==outgoing);
    amb_sample_on(&trk[0],&next);amb_sample_on(&trk[1],&other);
    assert(old.s[2]==outgoing && other.s[2]==outgoing && next.s[2]==(outgoing^1));
    assert(take_banks[old.s[2]].block[0][1]==7 && take_banks[next.s[2]].block[0][1]==4);
    press(B_HOME);assert(amb_pending_ready && recall_bar==1);
    for(unsigned bar=2;bar<=5;bar++)downbeat(bar);
    assert(!amb_pending_ready && !take_incoming_layers && take_active==(outgoing^1));
    assert(amb_current_take()->block[0][1]==4);
    verify_handoffs();
    verify_paired_pieces();
    puts("PASS both handoff styles and tempo ramps, destination Garden, layered saved song, transport, cancellation, global downbeat, insert recall and per-voice take selection");
}
