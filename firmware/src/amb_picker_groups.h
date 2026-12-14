/* SPDX-License-Identifier: GPL-3.0-only */
/* Presentation order only. Each sound number is a position in the original
 * playable catalogue for that role. Songs use the scene IDs in saved pieces.
 * A group marker begins a new run; it never costs an encoder click. */
enum {
    PG_SYNTH=128, PG_KEYS, PG_STRINGS, PG_WINDS, PG_VOICE, PG_A22, PG_AMBO,
    PG_BELLS, PG_DRUMS, PG_TEXTURE, PG_FIELD, PG_SAMPLE,
    PG_AMBIENT, PG_ACOUSTIC, PG_PULSE, PG_CINEMATIC, PG_SOLAR, PG_DREAM, PG_SAVED, PG_END=255
};
static const char *const amb_group_names[]={
    "SYNTH","KEYS","STRINGS","WINDS","VOICE","A22","AMBO","BELLS","DRUMS",
    "TEXTURE","FIELD","SAMPLE","AMBIENT","ACOUSTIC","PULSE","CINEMATIC","SOLAR","DREAM","SAVED"
};
static const uint8_t pg_pad[]={
    PG_SYNTH,0,2,3,5,6,7,12,14,15,18, PG_KEYS,16,17, PG_STRINGS,4,19,20,
    PG_WINDS,11,13,21,22, PG_VOICE,1,8,9,10,28,29,31,47,48, PG_A22,23,24,25,26,27,
    PG_AMBO,30,32,33,34,35,36,37,38,39,40,41,42,43,44,45,46, PG_END
};
static const uint8_t pg_drone[]={
    PG_SYNTH,0,1,2,3,4,5,6,7,11,12, PG_STRINGS,13, PG_VOICE,8,9,10,
    PG_AMBO,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29, PG_END
};
static const uint8_t pg_bells[]={
    PG_BELLS,0,1,2,3,4,5,6,7,10,11,12,13, PG_KEYS,8,14, PG_STRINGS,9,
    PG_A22,15,16,17,18,19,20, PG_END
};
static const uint8_t pg_bass[]={
    PG_SYNTH,0,1,2,3,4,5,6,7,8,9,10,11,12,14,15,16, PG_STRINGS,13,
    PG_VOICE,17, PG_A22,18,19, PG_END
};
static const uint8_t pg_drums[]={PG_DRUMS,0,1,2,3,4,5,6,7,8,PG_END};
static const uint8_t pg_texture[]={PG_TEXTURE,0,1,2,3,4,8,9, PG_FIELD,6,7, PG_VOICE,5, PG_END};
static const uint8_t pg_sample[]={
    PG_KEYS,2, PG_STRINGS,0,1, PG_WINDS,3,4, PG_DRUMS,5,6,7,8,9,10,
    PG_VOICE,11,13,14, PG_SAMPLE,12, PG_END
};
static const uint8_t pg_lead[]={PG_SYNTH,0,1,4,5,6,7,8, PG_WINDS,2,3, PG_A22,9,10,11, PG_END};
static const uint8_t *const amb_picker_sounds[]={pg_pad,pg_drone,pg_bells,pg_bass,pg_drums,pg_texture,pg_sample,pg_lead};
static const uint8_t pg_songs[]={
    PG_AMBIENT, AMB_SCENE_GARDEN,
    PG_ACOUSTIC, AMB_SCENE_LAST_TRAM, AMB_SCENE_FIRST_FERRY, AMB_SCENE_WINDOW_LIGHT,
        AMB_SCENE_LINEN_AND_BOW, AMB_SCENE_GLASS_LANDING,
    PG_PULSE, AMB_SCENE_INN, AMB_SCENE_EVENING_ARRAY, AMB_SCENE_FUMAROLE, AMB_SCENE_303_FELLOWS,
        AMB_SCENE_ANALOG_DAYS, AMB_SCENE_ANALOG_WARM, AMB_SCENE_NIGHT_WIRE, AMB_SCENE_BLUE_HOUR,
        AMB_SCENE_KILN, AMB_SCENE_NIGHT_BUS, AMB_SCENE_BLUE_PLATFORM, AMB_SCENE_COPPER_DIAL, AMB_SCENE_LAST_BUS_EAST,
    PG_CINEMATIC, AMB_SCENE_UMBRA_MERIDIAN, AMB_SCENE_EMBER_MERIDIAN, AMB_SCENE_LONG_LEE,
        AMB_SCENE_COLD_DESERT, AMB_SCENE_PIECE_A, AMB_SCENE_PIECE_B,
    PG_SOLAR, AMB_SCENE_SOLAR_BLUE_HOUR, AMB_SCENE_SOLAR_LAST_LIGHT, AMB_SCENE_SOLAR_OCHRE,
        AMB_SCENE_SOLAR_SAILS, AMB_SCENE_SOLAR_DUST, AMB_SCENE_SOLAR_SILK,
        AMB_SCENE_SOLAR_HOLLOW, AMB_SCENE_SOLAR_CLOCK, AMB_SCENE_SOLAR_RELAY,
        AMB_SCENE_SOLAR_BOW, AMB_SCENE_SOLAR_ANSWER, AMB_SCENE_SOLAR_CHOIR,
        AMB_SCENE_SOLAR_LIGHT,
    PG_DREAM, AMB_SCENE_DREAM_MOON, AMB_SCENE_DREAM_HELLO, AMB_SCENE_DREAM_IDEA,
        AMB_SCENE_DREAM_BLAST, AMB_SCENE_DREAM_AFTER,
    PG_AMBO, AMB_SCENE_LAMPS, AMB_SCENE_RAIN_ON_GLASS, AMB_SCENE_LOW_TIDE_GLASS,
    PG_VOICE, AMB_SCENE_AME, AMB_SCENE_YORU, AMB_SCENE_SAL, AMB_SCENE_PATIO, AMB_SCENE_KAMI,
        AMB_SCENE_TONI, AMB_SCENE_LENGUA, AMB_SCENE_LOGGIA, AMB_SCENE_APHELION, AMB_SCENE_NEEDLE,
        AMB_SCENE_COMPLINE, AMB_SCENE_TRABALENGUAS, AMB_SCENE_WARM_ORBIT, AMB_SCENE_SUELA, AMB_SCENE_KIPPU,
    PG_END
};
_Static_assert(AMB_SCENE_COUNT < PG_SYNTH,"scene IDs must fit below the group markers");
enum { AMB_PICKER_SONGS = AMB_SCENE_COUNT-AMB_SCENE_LAST_TRAM+2 };

/* Find the selection by rank or by its catalogue ID. Optionally return the
 * label at the same time so both directions share the same group boundaries. */
static unsigned amb_picker_lookup(const uint8_t *bank,unsigned value,int by_id,const char **label)
{
    unsigned rank=0,group=PG_SYNTH;
    for(;*bank!=PG_END;bank++){
        unsigned id=*bank;
        if(id>=PG_SYNTH){group=id;continue;}
        if((by_id?id:rank)==value){
            if(label)*label=amb_group_names[group-PG_SYNTH];
            return by_id?rank:id;
        }
        rank++;
    }
    if(label)*label="AUTO";
    return rank;
}
/* The optional last group is Auto for sounds, or the occupied user slots for
 * songs. Rank is the visible item position, including anywhere in Saved. */
static unsigned amb_group_jump(const uint8_t *bank,unsigned rank,int clicks,int extra)
{
    uint8_t first[PG_SAVED-PG_SYNTH+2];
    unsigned count=0,item=0,current=0;
    for(;;bank++){
        if(*bank>=PG_SYNTH){
            if(*bank==PG_END && !extra)break;
            if(item<=rank)current=count;
            first[count++]=(uint8_t)item;
            if(*bank==PG_END)break;
        }else item++;
    }
    return first[amb_wrap((int)current+clicks,count)];
}
static const char *amb_piece_group(unsigned scene)
{
    if(scene>=AMB_SCENE_COUNT)return amb_group_names[PG_SAVED-PG_SYNTH];
    const char *label;
    amb_picker_lookup(pg_songs,scene,1,&label);
    return label;
}
