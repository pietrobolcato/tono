/* SPDX-License-Identifier: GPL-3.0-only */
#define AMB_MAIN unused_tono_main
#define AMB_TEST_PRODUCTION_LIBRARY
#include "amb_native_test.c"
int main(void)
{
    memset(amb_nor,255,sizeof amb_nor);ui_power_on();amb_init();ambr.view=0;
    amb_fixture_scene(AMB_SCENE_GARDEN);
    press(B_GLO);press(B_SCL);assert(ambr.page==6);
    /* Panel order differs from permanent on-flash IDs. */
    turn(EN_SELECT,1);assert(amb_journey_style()==WALK_REPRISE && amb_walk_config()[4]==3);
    assert(!strcmp(amb_walk_styles[amb_journey_style()],"Giga Memory"));
    turn(EN_SELECT,1);assert(amb_journey_style()==1);
    turn(EN_SELECT,1);assert(amb_journey_style()==2);
    turn(EN_SELECT,1);assert(amb_journey_style()==0);
    turn(EN_SELECT,-1);assert(amb_journey_style()==2);
    turn(EN_SELECT,-2);assert(amb_journey_style()==WALK_REPRISE);
    ambr.view=3;ambr.slot=0;amb_save();assert(amb_occupied(0));
    amb_fixture_scene(AMB_SCENE_LAST_TRAM);assert(amb_journey_style()==0);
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
    puts("Giga Memory panel, save, legacy travel, all starting banks, protected edits and voice scores PASS");
}
