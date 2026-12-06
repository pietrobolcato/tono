/* SPDX-License-Identifier: GPL-3.0-only */
/* Two parts of a conversation. The voices take a breath in different places.
 * Lead and reply each advance through their own written line one syllable at
 * a time. The masks below are kick, snare, closed hat and tom, low bit first. */
static void amb_rap_score(amb_piece_t *p,unsigned japanese)
{
    static const uint8_t notes[2][3][16]={
        {
            {50,50,0,50,0,51,50,0,50,0,0,0,0,0,0,0},
            {0,0,0,0,0,0,0,0,0,0,60,0,60,62,0,60},
            {45,0,0,0,0,52,0,0,43,0,0,48,0,0,0,43}
        },{
            {57,57,0,55,57,0,57,57,0,57,0,0,0,0,0,0},
            {0,0,0,0,0,0,0,0,0,0,0,64,64,0,67,64},
            {0,0,57,0,0,64,0,0,67,0,0,64,0,0,69,0}
        }
    };
    static const uint16_t drums[2][4]={
        {0x0481,0x1010,0x4444,0x8000},
        {0x2009,0x0100,0x5454,0x0020}
    };
    p->global[G_BPM]=japanese?106:92;
    for(unsigned k=0;k<4;k++){
        amb_layer_t *l=&p->layer[k];
        if(k==2)amb_fill_patch(l,p->key,k,japanese?2:3,japanese?2:12);
        if(k==3)amb_fill_patch(l,p->key,k,4,japanese?3:0);
        l->generated=0;l->density=100;
        l->speed=k==2;
        l->swing=japanese?3:22;
        if(k<3){
            memcpy(l->notes,notes[japanese][k],sizeof l->notes);
            for(unsigned s=0;s<16;s++)
                l->velocity[s]=!l->notes[s]?0:s%4==0?104:s%4==2?83:72;
            l->base[P_VOICE]=V_MONO;
        }else memcpy(l->drums,drums[japanese],sizeof l->drums);
        if(k<2){
            l->base[P_VLANG]=japanese?LG_JA:LG_ES;l->base[P_VLYR]=0;
            l->base[P_E2]=k?10:0;l->base[P_E3]=k?2:-2;
            l->base[P_E4]=k?63:66;l->base[P_E5]=k?46:19;l->base[P_E6]=77;
            l->base[P_ATK]=1;l->base[P_DEC]=48;l->base[P_SUS]=k?89:75;l->base[P_REL]=k?21:30;
            l->base[P_ED_PIT]=k?0:9;
            l->base[P_REV]=k?22:9;l->base[P_PAN]=k?35:-4;
            l->level=k?90:111;
        }else{
            l->base[P_REV]=japanese?23:9;l->base[P_DLY]=k==2 && japanese?20:0;
            l->base[P_CHOR]=0;l->level=k==2?94:103;
            if(k==2){
                l->base[P_TRANS]=japanese?-12:0;l->base[P_REL]=japanese?39:32;
                l->base[P_PAN]=japanese?-20:0;
            }else{
                l->base[P_PAN]=0;l->base[P_E2]-=9;
                if(japanese)l->base[P_E3]=18;
            }
        }
    }
}

static void amb_rap_stage(unsigned japanese)
{
    static const char *const words[][2]={
        {"suela de papel piso la pared","si cae el sol subo yo"},
        {"yoru no kippu tsuki made iku","mado ni hoshi ga odoru"}
    };
    for(unsigned k=0;k<2;k++){
        str_cpy(uta_pending[k],words[japanese][k],UTA_CAP);
        amb_pending_song.compact.manual_arp[k].enabled=1;
        amb_pending_song.compact.manual_arp[k].order=ARP_PLAYED;
    }
    amb_pending_song.compact.manual_arp[2].enabled=0;
    amb_pending_song.compact.melody[2]=AMB_MELODY_DRIFT|(2u<<2);
}
