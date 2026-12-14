/* SPDX-License-Identifier: GPL-3.0-only */
#define AMB_MAIN unused_tono_main
#define AMB_TEST_PRODUCTION_LIBRARY
#include "amb_native_test.c"
int main(void)
{
    memset(amb_nor,255,sizeof amb_nor);ui_power_on();amb_init();ambr.view=0;
    assert(amb_journey_style()==WALK_REPRISE && amb_factory_controls.walk[4]==WALK_REPRISE);
    for(unsigned i=0;i<AMB_PICKER_SONGS;i++){
        unsigned scene=i<2?AMB_SCENE_GARDEN+i:i-2+AMB_SCENE_LAST_TRAM;
        amb_stage_factory(scene);
        assert(amb_pending_song.compact.walk[4]==WALK_REPRISE);
    }
    amb_fixture_scene(AMB_SCENE_GARDEN);
    press(B_GLO);press(B_SCL);assert(ambr.page==6);
    assert(amb_journey_style()==WALK_REPRISE);
    turn(EN_SELECT,-1);assert(amb_journey_style()==0);
    /* Panel order differs from permanent on-flash IDs. */
    turn(EN_SELECT,1);assert(amb_journey_style()==WALK_REPRISE && amb_walk_config()[4]==3);
    assert(!strcmp(amb_walk_styles[amb_journey_style()],"Forgotten Memory"));
    turn(EN_SELECT,1);assert(amb_journey_style()==1);
    turn(EN_SELECT,1);assert(amb_journey_style()==2);
    turn(EN_SELECT,1);assert(amb_journey_style()==0);
    turn(EN_SELECT,-1);assert(amb_journey_style()==2);
    turn(EN_SELECT,-2);assert(amb_journey_style()==WALK_REPRISE);
    ambr.view=3;ambr.slot=0;amb_save();assert(amb_occupied(0));
    amb_fixture_scene(AMB_SCENE_LAST_TRAM);assert(amb_journey_style()==WALK_REPRISE);
    amb_walk_adjust(4,-1);assert(amb_journey_style()==0);
    assert(amb_stage_slot(0));amb_install(&amb_pending);
    assert(amb_journey_style()==WALK_REPRISE);
    for(unsigned role=0;role<8;role++){
        unsigned count=amb_playable_patch_count(role);
        for(unsigned i=0;i<count;i++){
            unsigned p=amb_playable_patch(role,i);
            amb_patch(0,role,p);unsigned next=through_sound(0,1,7);
            if(role==6)assert(next==(unsigned)amb.layer[0].base[P_E0]);
            else assert(next<amb_patch_count(role));
            through_handoff(0,next);
        }
    }
    amb_fixture_scene(AMB_SCENE_GARDEN);
    amb_walk_config()[4]=WALK_REPRISE;
    for(unsigned k=0;k<4;k++)amb.layer[k].generated=0;
    uint8_t roles[4];for(unsigned k=0;k<4;k++)roles[k]=amb.layer[k].role;
    for(unsigned i=0;i<40;i++){lane_clock[1].serial++;amb_change_role();}
    for(unsigned k=0;k<4;k++)assert(amb.layer[k].role==roles[k]);
    /* A performer's edit takes priority over an already planned downbeat. */
    amb_walk_config()[4]=WALK_REPRISE;
    amb_journey_recentre();
    amb_landscape_start();
    amb_journey_phrase(WALK_REPRISE,4);
    unsigned k=0;
    while(k<4 && !(travel.pending_layers&(1u<<k)))k++;
    assert(k<4);
    amb_patch(k,3,0);
    if(through_seats[k].from_role==3 && !through_seats[k].from_patch)amb_patch(k,3,1);
    unsigned edited=amb.layer[k].patch;
    amb_journey_orchestrate(0);
    assert(amb.layer[k].role==3 && amb.layer[k].patch==edited);

    /* A written singer keeps the line, lyrics, and voice across knob turns
     * and automatic role changes in either direction. */
    amb_fixture_scene(AMB_SCENE_SUELA);
    amb_walk_config()[4]=WALK_REPRISE;
    unsigned patch=amb.layer[0].patch;
    uint8_t notes[16];char words[UTA_CAP];
    memcpy(notes,amb.layer[0].notes,sizeof notes);
    memcpy(words,uta_live[0],sizeof words);
    for(unsigned i=0;i<80;i++){
        amb_landscape_turn(i<40?1:-1);
        lane_clock[1].serial++;
        amb_change_role();
    }
    assert(amb_uta(&amb.layer[0]) && amb.layer[0].patch==patch);
    assert(!memcmp(amb.layer[0].notes,notes,sizeof notes));
    assert(!memcmp(uta_live[0],words,sizeof words));
    amb_fixture_scene(AMB_SCENE_GARDEN);
    amb_walk_config()[4]=WALK_REPRISE;
    amb_journey_recentre();
    amb_layer_t *lead=&amb.layer[1];
    lead->lfo_dest=3;lead->lfo_depth=42;lead->base[P_LRATE]=-12;
    amb_controls.second[1].dest=2;amb_controls.second[1].depth=38;
    amb_controls.trem[1].depth=79;amb.layer_eq[1][0]=-8;amb.grain[1][0]=37;
    lead->base[P_E3]=9;lead->base[P_DLY]=63;lead->base[P_REV]=46;
    amb_layer_t opening=*lead;
    amb_landscape_start();
    through_handoff(1,through_sound(1,1,12));
    assert(reprise.away & 2);
    assert(lead->lfo_depth==42 && lead->base[P_LRATE]==-12 && amb_controls.second[1].depth==38);
    assert(amb.layer_eq[1][0]==-8 && amb.grain[1][0]==37 && amb_controls.trem[1].depth==79);
    assert(lead->base[P_DLY]==63 && lead->base[P_REV]==46);
    lead->base[P_REV]=91; /* A live edit belongs to the player. */
    amb_landscape_turn(-1);
    assert(!reprise.away && lead->patch==opening.patch && lead->base[P_REV]==91);
    assert(!memcmp(lead->base+P_E0,opening.base+P_E0,8*sizeof *lead->base));
    assert(lead->level==opening.level);
    /* Opening notes are performance data. Ignore duplicate polyphonic
     * strikes, preserve gaps and leave authored routes in charge. */
    ambr.view=0;amb_journey_recentre();amb_landscape_start();song.playing=1;
    dialogue_tick=0;amb_listen(0,60,78);amb_listen(0,64,78);
    dialogue_tick=3;amb_listen(0,65,86);
    dialogue_tick=7;amb_listen(0,62,61);
    assert(reprise.cell.count==3 && reprise.cell.visited==1);
    assert(reprise.cell.notes[0]==60 && reprise.cell.notes[2]==62);
    assert(reprise.cell.offset[1]==3 && reprise.cell.offset[2]==7);
    reprise.stage=RP_ANSWER;reprise.bar=1;amb_dialogue_flush(16);
    assert(reprise.player==2);
    amb_controls.reply[1]=1;assert(!reprise_answer(1,16));
    amb_controls.reply[1]=0;lead->generated=0;assert(!reprise_answer(1,16));
    lead->generated=1;lead->lfo_dest=4;assert(!reprise_answer(1,16));
    lead->lfo_dest=3;amb_controls.second[1].dest=9;assert(!reprise_available(1));
    amb_controls.second[1].dest=2;
    assert(reprise_available(1));
    amb_walk_clock(WALK_BARS,0);assert(travel.paused && !reprise_answer(1,16));
    amb_walk_clock(WALK_BARS,1);
    song.playing=0;amb_journey_recentre();amb_landscape_start();
    assert(!reprise.cell.count);
    song.playing=1;
    for(unsigned i=0;i<3;i++){dialogue_tick=i*16;amb_listen(0,65-i,89);}
    assert(reprise.cell.count==3 && reprise.cell.offset[1]==7 && reprise.cell.offset[2]==14);
    song.playing=0;
    /* Exact return, including a borrowed role, while a live fader and
     * an unrelated layer's LFO continue. Do not restart the sequencer. */
    amb_fixture_scene(AMB_SCENE_GARDEN);amb_walk_config()[4]=WALK_REPRISE;
    amb_journey_recentre();amb_landscape_start();ambr.step=256;
    opening=*lead;
    amb_replace_role(1,7,2);
    assert(lead->role==7 && (reprise.away&2));
    lead->level=43;amb_controls.second[0].depth=19;
    amb_landscape_turn(-1);
    assert(lead->role==opening.role && lead->mode==opening.mode && lead->patch==opening.patch);
    assert(lead->level==43 && ambr.step==256 && amb_controls.second[0].depth==19);
    assert(!reprise.away);
    /* A returning singer keeps the opening. Instrumental guests have
     * memory across returns even when there is only one free chair. */
    amb_fixture_scene(AMB_SCENE_GARDEN);amb_walk_config()[4]=WALK_REPRISE;
    amb_patch(0,0,AMB_ARIA_SLOT);assert(amb_opera(&amb.layer[0]));
    amb_patch(1,0,5);lead->generated=1;lead->mode=2;
    amb.layer[2].level=amb.layer[3].level=0;
    amb_journey_recentre();amb_landscape_start();
    unsigned seen=0,prev=255,older=255,unique=0;
    for(unsigned i=0;i<32;i++){
        reprise_plan(0);reprise_commit(0);
        unsigned n=lead->patch;
        assert(n!=5 && n<NELEM(amb_pad_patches));
        assert(n!=prev && n!=older);
        older=prev;prev=n;
        if(!(seen&(1u<<n)))unique++;
        seen|=1u<<n;
        reprise_plan(1);reprise_commit(0);
        reprise_plan(0);reprise_commit(0);
        assert(lead->patch==5 && !reprise.away);
    }
    assert(unique>=6);
    /* Regression for the long rest on First Ferry. Leave explicit
     * selections and the ordinary Travel order available. */
    amb_fixture_scene(AMB_SCENE_FIRST_FERRY);
    amb_walk_config()[4]=WALK_REPRISE;amb_controls.walk[5]=6;
    amb.policy.active[0]=8;amb.policy.active[1]=6;amb.policy.active[2]=2;
    lane_clock[0].serial=2;amb_pattern_tick();
    assert(amb.policy.active[1]!=6 && amb.policy.active[1]!=7);
    amb_policy_choose(&amb.policy,1,7,0);assert(amb.policy.active[1]==7);
    amb_walk_config()[4]=0;amb.policy.active[1]=6;
    amb_pattern_tick();assert(amb.policy.active[1]==7);
    /* Start Rotate from every combination, including deliberately
     * sparse ones. One family changes, and a queued edit wins. */
    amb_walk_config()[4]=WALK_REPRISE;
    for(unsigned r=0;r<amb_style_count(0);r++)
        for(unsigned m=0;m<amb_style_count(1);m++)
            for(unsigned a=0;a<amb_style_count(2);a++){
                amb.policy.active[0]=r;amb.policy.active[1]=m;amb.policy.active[2]=a;
                for(unsigned t=1;t<=12;t++){
                    unsigned f=(t-1)%3;
                    uint8_t before[3];memcpy(before,amb.policy.active,3);
                    lane_clock[0].serial=t;reprise.stage=t%6;
                    amb_pattern_tick();
                    for(unsigned j=0;j<3;j++)assert((before[j]!=amb.policy.active[j])==(j==f));
                    unsigned n=amb.policy.active[f];
                    assert(n<amb_style_count(f));
                    if(!f)assert(n!=4 && n!=7);
                    if(f==1)assert(n!=1 && n!=6 && n!=7);
                    if(f==2)assert(n==0 || n==1 || n==3);
                    if(amb.policy.active[0]==8)assert(amb.policy.active[1]!=4 && amb.policy.active[1]!=5);
                }
            }
    lane_clock[0].serial=2;
    unsigned last=amb.policy.active[1];
    amb_policy_choose(&amb.policy,1,7,1);
    amb_pattern_tick();
    assert(amb.policy.active[1]==last && amb.policy.pending[1]==7);
    amb_policy_boundary(&amb.policy,64);assert(amb.policy.active[1]==7);
    /* A homecoming can bring back an authored acid phrase. A long
     * shared rest is never recalled by the single-family rotation. */
    reprise.stage=RP_RETURN;travel.chapter=17;
    reprise.home[1]=AMB_ACID_PHRASE;
    amb_pattern_tick();assert(amb.policy.active[1]==AMB_ACID_PHRASE);
    reprise.home[1]=7;amb_pattern_tick();assert(amb.policy.active[1]!=7);
    puts("Forgotten Memory panel, save, legacy travel, all starting banks, protected edits and voice scores PASS");
}
