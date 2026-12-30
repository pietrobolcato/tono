/* SPDX-License-Identifier: GPL-3.0-only */
/* AMB+ native instrument. Saved parameter baselines are separate from runtime
 * modulation and scheduling. No extra playable browser implementation. */
#ifdef SYM_DEVICE
#include "sym_dialogue.h"
#endif
#include "amb_controls.h"
#include "amb_prefix.h"
#include "amb_policy.h"
#include "amb_harmony.h"
#include "amb_music.h"
#define AMB_VERSION 5u
#define AMB_LAYERS 4u
#define AMB_CHANT 5u
#define AMB_ARP 6u
#define AMB_SLOTS 32u
#define AMB_MAX_TAIL_MS 30000
#define AMB_SAMPLE_ROLE 6u

typedef struct {
    uint8_t role, patch, engine, generated;
    uint8_t macro[4], density, swing, fill, mutation;
    uint8_t follow, mode, speed, level;
    uint8_t lfo_dest, lfo_depth, solo_plus1, reserved; /* layer 0 carries piece solo (0=none, 1..4) */
    uint8_t notes[16], velocity[16];
    uint16_t drums[4];
    int16_t base[P_COUNT];
} amb_layer_t;
typedef struct {
    uint32_t magic, version;
    amb_policy_t policy;
    uint16_t master;
    uint8_t key, scale, chord, auto_index, evolve[4];
    int8_t eq[4];
    int16_t global[G_COUNT];
    amb_layer_t layer[4];
    int8_t layer_eq[4][4];
    uint16_t release_ms; /* v4 append-only; v1..3 retain their 1400-byte prefix */
    uint8_t master_anchor[4]; /* HOME primary values, encoded relative to GP.min */
    int8_t grain[4][4]; /* mix, window, pitch and scatter */
} amb_piece_t;
_Static_assert(sizeof(amb_piece_t) <= ST_PAYLOAD_MAX, "whole AMB+ piece fits existing A/B object");
static int amb_pitched(const amb_layer_t *l){return l->role!=4 && l->role!=5;}
static int amb_arp_active(const amb_layer_t *l){return l->generated && l->mode==AMB_ARP;}
static const uint8_t amb_master_macros[4]={G_RSIZE,G_DMIX,G_CDEPTH,G_DJF};
static void amb_anchor_master(amb_piece_t *p)
{
    for(unsigned i=0;i<4;i++){
        unsigned id=amb_master_macros[i];
        p->master_anchor[i]=(uint8_t)(p->global[id]-GP[id].min);
    }
}
typedef struct {
    uint32_t rng;
    int8_t history[16];
    uint8_t count,head,pos,style,previous,older,pitch;
} amb_memory_t;
static amb_memory_t amb_memory[4];
static amb_piece_t amb;
static unsigned amb_tempo(void)
{
    unsigned bpm=midi_clock.bpm;
    return bpm?bpm:(unsigned)amb.global[G_BPM];
}
static unsigned amb_unit(void){return FS*15u/amb_tempo();}
/* In external mode queue rhythmic events in fractions of a sixteenth.
 * Audio gates, handoff tails and envelopes always use real frames. */
static unsigned amb_grid(void){return midi_clock.mode?MC_STEP:amb_unit();}
static unsigned amb_gate_frames(unsigned units)
{
    return midi_clock.mode?units*amb_unit()/MC_STEP:units;
}
typedef struct {
    uint8_t order,spread,source,layer_time,gate,latched[8];
} amb_arp_t;
/* Keep the original four values stable in saved songs. */
enum { ARP_UP, ARP_DOWN, ARP_UP_DOWN, ARP_PLAYED, ARP_DOWN_UP, ARP_RANDOM, ARP_ORDERS };
/* Keep the original Train bit and dry monitor flag. Bit 2 selects Afterglow. */
enum { ZEN_CONTOUR=0, ZEN_TRAIN=1, ZEN_AFTERGLOW=4, ZEN_COMPASS=5 };
/* Optional trailer after the established piece or complete piece+take record.
 * Theme belongs to the device. Musical preferences start with the composition. */
typedef struct {
    uint8_t tag, schema;
    uint8_t walk[6], lanes[6]; /* Retired pattern and role clocks retain their save offsets. */
    int8_t octave[4];
    uint8_t flags, thinning; /* bits 0/2 Zen scene, bit 1 dry monitor */
    uint8_t layer_thinning[4]; /* Optional song trailer extension, zero preserves the score. */
    int8_t ceiling, release; /* offsets from the 0.69 limiter defaults */
    uint8_t filter[4]; /* mode in the high nibble, cutoff index in the low */
    uint8_t slope[2]; /* Four packed two-bit selectors each: synth and layer FX. */
    amb_lfo_settings_t second[4];
    uint8_t fx_shape[4]; /* low nibble: resonance/width, high nibble: signed gain */
    int8_t bell_gain[4];
    amb_trem_t trem[4];
    uint8_t sound_preset[4]; /* Member position, legacy menu position, or 0x80 | articulation ID. */
    uint8_t slope18, freq_bank[2], eq_isolator; /* one bit per layer and filter; word-aligned record */
    uint8_t breaks[4]; /* Legacy break schedule. Validated on load, never run. */
    uint8_t melody[4]; /* Low two bits mode, next two bits loop interval, top nibble strength minus one. */
    amb_arp_t arp[4];
    /* 1 is the original Arp, including saves with dormant melody settings.
     * 2 explicitly feeds the live melody into the same arpeggiator. */
    struct {uint8_t enabled,style,order,amount;} manual_arp[4];
    uint8_t reply[4]; /* caller+1, Echo, next bar; zero defaults to independent */
} amb_song_controls_t;
enum { WALK_REPRISE=3 }; /* Stable saved ID, independent of panel order. */
/* Saves without a controls record retain their original behaviour. */
static const amb_song_controls_t amb_legacy_controls={
    .tag='T',.schema=1,.flags=1, /* Train Ride */
    .walk={1,8,16,4,WALK_REPRISE,0}
};
static amb_song_controls_t amb_controls __attribute__((section(".pool")));
static struct amb_melody_pass {
    /* Only the active pattern engine owns this layer's scratch. */
    union {
        struct {uint32_t loop;int8_t offset[16];};
        struct {uint32_t keys;uint8_t held[8],position;} arp;
    };
} melody_pass[4] __attribute__((section(".lowbuf")));
static struct amb_manual_run {
    unsigned countdown,interval;
    uint8_t left,hits,anchor,velocity,slot;
} manual_run[4] __attribute__((section(".pool")));
static uint8_t amb_lfo_page[4], amb_last_second[4], amb_next_link[4];
static amb_song_controls_t amb_reset_controls __attribute__((section(".lowbuf")));
#include "amb_grain.h"

static unsigned amb_slope(unsigned layer,unsigned fx)
{if(amb_controls.slope18 & (1u<<(fx*4+layer)))return 5;
 return (amb_controls.slope[fx]>>(2*layer))&3;}
static void amb_set_slope(unsigned layer,unsigned fx,unsigned value)
{
    unsigned bit=1u<<(fx*4+layer);
    amb_controls.slope18=(amb_controls.slope18&~bit)|(value==5?bit:0);
    value&=3;
    unsigned shift=2*layer;
    amb_controls.slope[fx]=(amb_controls.slope[fx]&~(3u<<shift))|(value<<shift);
}
static unsigned amb_layer_filter_setting(unsigned k);
static unsigned amb_frequency_bank(unsigned k)
{return (amb_controls.freq_bank[k>>1]>>((k&1)*4))&15;}
static void amb_set_frequency_bank(unsigned k,unsigned bank)
{unsigned shift=(k&1)*4;uint8_t *v=&amb_controls.freq_bank[k>>1];*v=(*v&~(15<<shift))|(bank<<shift);}
static uint32_t amb_tail_filter[NTRK] __attribute__((section(".pool")));
static int8_t amb_tail_octave[4];
static uint32_t amb_filter_previous[NTRK] __attribute__((section(".lowbuf")));
static int32_t amb_filter_state[NTRK][6][8] __attribute__((section(".lowbuf")));

static uint8_t amb_tail_isolator[NTRK],amb_piece_isolator;
/* The restart gesture restores layer-local values from the last loaded song. */
static struct { amb_layer_t layer[4]; int8_t layer_eq[4][4],grain[4][4]; } amb_reset_piece __attribute__((section(".pool")));
/* Main-loop edits publish a revision; audio copies a full deep baseline only
 * when it changes. Macro destinations are restored explicitly every block. */
static volatile uint32_t amb_base_revision[4];
typedef struct { uint8_t pending, quiet_steps; } amb_grid_cue_t;
static struct {
    uint32_t phase, step, off[4], due[4], due_step[4], play_t, last_draw, notice_ms;
    uint8_t due_mask[4];
    amb_grid_cue_t grid_cue[4];
    /* Single-writer counters. One Master tap reaches all layers at the same
     * boundary even if the audio interrupt lands during an input frame. */
    volatile uint8_t octave_taps[5];
    uint8_t octave_seen[5];
    uint32_t factory_take,train_session_seed;
    uint8_t train_nights,train_moon_phase,train_moon_up;
    uint32_t applied_revision[4];
    int master_offset[4];
    uint8_t last_routed_param[4]; /* parameter ID plus one */
    uint8_t last_edit_route[4]; /* destination plus one; zero before a knob edit */
    uint8_t handoff[NTRK],overlap[4],fade_slot[4],playhead[4],playhead_valid[4];
    uint32_t tail_left[NTRK],tail_total[NTRK];
    int32_t tail_env[NTRK][NVOICE],tail_gain[NTRK];
    uint8_t piece_transition;uint16_t piece_master;int8_t piece_eq[4],tail_eq[NTRK][4];
    uint32_t level_feedback_ms;uint8_t level_feedback_target,level_feedback_active;
    amb_walk_t harmony_walk;
    int32_t evolve_smooth[4];
    uint16_t recent_slide[4];
    uint8_t acid_window[4],recent[4][16], recent_vel[4][16], recent_valid[4], reset_pending, detail, foundation_pending[4];
    uint8_t zen,zen_scene;
    uint8_t evolve_open,evolve_queued,evolve_role,evolve_patch,evolve_layer,evolve_mode;
    int8_t evolve_direction;
    uint8_t evolve_previous,evolve_anchor;
    uint32_t evolve_serial,evolve_chapter,evolve_destination;
    uint8_t evolve_sounds[2],evolve_roles[2];
    uint8_t help, local_preset, preset_position;
    uint8_t loading, last_play, target, edit_layer, view, page, bank, fx, lane, cursor, recording;
    uint8_t proposal, chord_q, piece_preview, slot, overwrite, dirty, panic, play_used, home_used;
    volatile uint8_t generate_queued; /* One-based recipe published to the transport. */
    uint8_t gen_candidate[3], gen_edit[3];
    uint32_t gen_time[3];
    uint8_t accent[4];
    uint8_t held_n[4], held[4][4];
    int voicing[4];
    int8_t solo;
    int16_t macro_smooth[4][4];
    int32_t master_smooth;
    uint16_t master_raw, gain_origin, pot_origin, last_gain;
    uint8_t gain_target, master_clutch;
    uint16_t master_steps, master_limit; /* session only, never read from a song */
    uint32_t control_until, control_activity;
    char notice[38];
} ambr;
static const uint16_t AMB_SCALE[4] = {0x5adu,0xab5u,0x6adu,0xad5u}; /* minor/major/dorian/lydian */
static const uint8_t AMB_AUTO[8] = {0,1,2,4,8,16,32,64};
static const char *const AMB_ROLE[] = {"PAD","DRONE","BELLS","BASS","DRUMS","TEXTURE","SAMPLE","LEAD"};
static const char *const AMB_EDIT[7] = {"MODE","SOUND","ENVELOPE","LFO","PATTERN","FX","LAYER EQ"};
static const char *const AMB_GLO[] = {"DRIFT","HARMONY","GENERATE","MASTER FX","EQ","THEME","COMPASS","TIMING"};
/* Timing is a detail of Compass. Both share one position in the SCL cycle. */
static const uint8_t amb_global_order[]={6,0,1,2,3,5};
static unsigned amb_global_index(unsigned page)
{
    return page>=6?0:page>=4?page:page+1;
}
static const char *const AMB_MOOD[7] = {"homeward","warmer","brighter","suspended","deeper","open","darker"};
#include "amb_nostalgic.h"
_Static_assert(sizeof(amb_piece_t)==1440 && AMB_VERSION==5, "upgrade embedded song before changing format");
enum { AMB_SCENE_GARDEN = 11, AMB_SCENE_INN = 12, AMB_SCENE_TIDE_ATLAS = 14, AMB_SCENE_LAST_TRAM = 16, AMB_SCENE_FIRST_FERRY = 17, AMB_SCENE_EVENING_ARRAY, AMB_SCENE_FUMAROLE, AMB_SCENE_WINDOW_LIGHT, AMB_SCENE_LINEN_AND_BOW, AMB_SCENE_UMBRA_MERIDIAN, AMB_SCENE_LONG_LEE, AMB_SCENE_EMBER_MERIDIAN, AMB_SCENE_COLD_DESERT, AMB_SCENE_303_FELLOWS, AMB_SCENE_ANALOG_DAYS, AMB_SCENE_ANALOG_WARM, AMB_SCENE_NIGHT_WIRE, AMB_SCENE_BLUE_HOUR, AMB_SCENE_KILN, AMB_SCENE_PIECE_A, AMB_SCENE_PIECE_B, AMB_SCENE_GLASS_LANDING, AMB_SCENE_NIGHT_BUS, AMB_SCENE_BLUE_PLATFORM, AMB_SCENE_AME, AMB_SCENE_COPPER_DIAL, AMB_SCENE_YORU, AMB_SCENE_LAST_BUS_EAST, AMB_SCENE_LAMPS, AMB_SCENE_RAIN_ON_GLASS, AMB_SCENE_LOW_TIDE_GLASS, AMB_SCENE_SAL, AMB_SCENE_PATIO, AMB_SCENE_KAMI, AMB_SCENE_TONI, AMB_SCENE_LENGUA, AMB_SCENE_LOGGIA, AMB_SCENE_APHELION, AMB_SCENE_NEEDLE, AMB_SCENE_COMPLINE, AMB_SCENE_TRABALENGUAS, AMB_SCENE_WARM_ORBIT, AMB_SCENE_SUELA, AMB_SCENE_KIPPU,
        AMB_SCENE_SOLAR_BLUE_HOUR, AMB_SCENE_SOLAR_LAST_LIGHT, AMB_SCENE_SOLAR_OCHRE,
        AMB_SCENE_SOLAR_SAILS, AMB_SCENE_SOLAR_DUST, AMB_SCENE_SOLAR_SILK,
        AMB_SCENE_SOLAR_HOLLOW, AMB_SCENE_SOLAR_CLOCK, AMB_SCENE_SOLAR_RELAY,
        AMB_SCENE_SOLAR_BOW, AMB_SCENE_SOLAR_ANSWER, AMB_SCENE_SOLAR_CHOIR,
        AMB_SCENE_SOLAR_LIGHT, AMB_SCENE_DREAM_MOON, AMB_SCENE_DREAM_HELLO,
        AMB_SCENE_DREAM_IDEA, AMB_SCENE_DREAM_BLAST, AMB_SCENE_DREAM_AFTER, AMB_SCENE_COUNT };
/* Each factory title can carry two lines of preview copy. */
#define AMB_SONG(name, line1, line2) name /* pack.py stores the two lines in the LCD text stream. */
/* Archived recipes remain addressable by their original IDs in the host
 * regression harness. Their titles never appear on the device. */
#ifdef AMB_RETAIN_ARCHIVED_SCENES
#define AMB_ARCHIVED(name) name "\0\0",
#else
#define AMB_ARCHIVED(name)
#endif
static const char *const AMB_SCENE[] = {
    AMB_ARCHIVED("Morning Air")AMB_ARCHIVED("Rain Study")AMB_ARCHIVED("Dark Water")AMB_ARCHIVED("Low Sun")
    AMB_ARCHIVED("Glass Room")AMB_ARCHIVED("Night Garden")AMB_ARCHIVED("Window Seats")AMB_ARCHIVED("Stone Cloister")
    AMB_ARCHIVED("Tidal Loom")AMB_ARCHIVED("Kite Strings")AMB_ARCHIVED("Departure Hall")
    AMB_SONG("Garden","Soft Rhodes and bells","over a drifting pedal"),
    AMB_SONG("Nostalgic New Inn","Cloudy chords, soft echoes","and a quiet beat"),
    AMB_ARCHIVED("Pear Orchard")AMB_ARCHIVED("Tide Atlas")AMB_ARCHIVED("Pocket Orrery")
    AMB_SONG("Last Tram","Nocturnal sax and piano","over a low pedal and tape hiss"),
    AMB_SONG("First Ferry","Dawn flute, cello and tines","over a soft water wake"),
    AMB_SONG("Berlin Mornings","Berlin School analogue pulse,","warm strings and distant keys"),
    AMB_SONG("Acid Konichiwa","Beatless acid, suspended chords","and watery stereo echoes"),
    AMB_SONG("Window Light","Four interlocking voices","of one evolving grand piano"),
    AMB_SONG("Iceland Memories","Felted piano and its answer","with cello and solo violin"),
    AMB_SONG("Symphony for Mars","Wordless voice over deep synth","and distant bell echoes"),
    AMB_SONG("Tales of Sand Dunes","Weathered flute and dry wind","over distant low impacts"),
    AMB_SONG("Symphony for a Warmer Mars","Warmer synths and more room","between wordless vocal lines"),
    AMB_SONG("Tales of Cold Desert Dunes","Slow FM swells and ice chimes", "over bowed-metal wind"),
    AMB_SONG("303 Fellows","Soft acid bass and linen chords","with harp and ocean beads"),
    AMB_SONG("Analog Days Quartet","Wurli and felt piano trade lines","over a soft pad and a low pulse"),
    AMB_SONG("Analog Days Warm","Electric keys with warm brass","and rounded analog sub bass"),
    AMB_SONG("Night Wire","An eight-note acid pulse","under slow Berlin strings"),
    AMB_SONG("Blue Hour Acid","Electric piano and brushed drums","answer a wandering acid bass"),
    AMB_SONG("Kiln Echoes","Hollow knocks drift out of step","above a dark, quiet drone"),
    AMB_SONG("Solar A","Round sub and slow brass","beneath rising strings"),
    AMB_SONG("Solar B","Two choirs over the same bass","and a dark sustained pad"),
    AMB_SONG("Glass Landing","Nylon harp rises and returns","over linen, cello and piano"),
    AMB_SONG("Night Bus","A descending dub bass","with offbeat keys and brushes"),
    AMB_SONG("The Blue Platform","Acid bass skips on a dusty beat","beneath slow chords"),
    AMB_SONG("Ame no Oto","Piano answers a rain song","over softly brushed drums"),
    AMB_SONG("Copper Dial","Dub bass slips into the gaps","in a clipped Wurli riff"),
    AMB_SONG("Yoru ga Akeru","Nylon harp ripples under","a voice singing of daybreak"),
    AMB_SONG("Last Bus East","Brushes tick around an acid riff","over a low drone"),
    AMB_SONG("Lamps on the Water","Bright tines answer the Rhodes","over a slow bass swell"),
    AMB_SONG("Rain on Glass","Glassy phrases drift over","a rising tone and a deep drone"),
    AMB_SONG("Low Tide Glass","Three notes fall between","a high pad and a low D"),
    AMB_SONG("Sal en la Ventana","Nylon strings answer the voice","above a bowed low note"),
    AMB_SONG("Patio de Hojalata","A wooden knock skips around","a low voice and rounded bass"),
    AMB_SONG("Radio de Papel","A voice bends around glass","while hollow bass taps answer"),
    AMB_SONG("Toni, Pino, Gino, Nino","A low hum and clicking tongues","carry a call from left to right"),
    AMB_SONG("Lengua de Madera","Four mouths trade a skipping","beat on tum, ka and cha"),
    AMB_SONG("Under the Loggia","A mezzo climbs above the cello","as piano and harp trade notes"),
    AMB_SONG("Blue Aphelion","A lone high voice hangs above","glass pings and a low swell"),
    AMB_SONG("Thread the Needle","A voice leaps two octaves","over plucked bass and keys"),
    AMB_SONG("Four at Compline","Four vowel lines enter in turn","and lean into the same chord"),
    AMB_SONG("Trabalenguas","A fourth tongue doubles back","through the gaps in the beat"),
    AMB_SONG("Warm Orbit","A low swell carries the aria","Soft tines echo in the gaps"),
    AMB_SONG("Suela de Papel","A low voice scuffs the beat","a second voice talks back"),
    AMB_SONG("Yoru no Kippu","Two voices trade moon tickets","over a plucked night train"),
    AMB_SONG("The Blue Hour","A high line bends as the bass","drops beneath a held chord"),
    AMB_SONG("The Last Light","One thin note rises as","the low strings fade away"),
    AMB_SONG("Ochre","A low chord settles while","the top string changes colour"),
    AMB_SONG("Two Sails","Two close voices drift apart","then cross on the way home"),
    AMB_SONG("Dust at Noon","A reed calls over a fifth","and meets its own echo"),
    AMB_SONG("Sun Through Silk","A bright string opens into","a faint octave of light"),
    AMB_SONG("Hollow Earth","A vowel takes shape above","a low rumbling note"),
    AMB_SONG("Glass Clock","Metallic taps leave a long","trail over a shifting bass"),
    AMB_SONG("Night Relay","A quick pulse changes shape","above a slow bass line"),
    AMB_SONG("The Long Bow","Four strings swell and recede","in a single long breath"),
    AMB_SONG("A Crooked Answer","A low call returns at an angle","in the higher voices"),
    AMB_SONG("Vapour Choir","Voices gather in the haze","then melt into a chord"),
    AMB_SONG("Held Light","A bright thread hangs above","the slow turn of a chord"),
    AMB_SONG("Moon","Two close voices rise","above a low open fifth"),
    AMB_SONG("Hello Again","Glass tones carry the chord","above a still bass"),
    AMB_SONG("A Little Idea","A short round pluck leaves","an echo inside the chord"),
    AMB_SONG("Blast Off","A bright brass swell rises","over two octaves of C"),
    AMB_SONG("Happily Ever After","The bass climbs beneath","a quick pulse of light")
};
#undef AMB_SONG
#undef AMB_ARCHIVED
/* A variation inherits its parent score and seed. The picker keeps the two
 * titles distinct and saved songs still contain all four realized layers. */
static unsigned amb_score_parent(unsigned scene)
{
    if(scene<AMB_SCENE_TRABALENGUAS)return scene;
    return scene==AMB_SCENE_WARM_ORBIT?AMB_SCENE_APHELION:AMB_SCENE_LENGUA;
}
static unsigned amb_scene_catalog_index(unsigned scene)
{
    return scene>=AMB_SCENE_LAST_TRAM?scene-AMB_SCENE_LAST_TRAM+2:(scene==AMB_SCENE_INN);
}
static const char *amb_scene_text(unsigned scene)
{
#ifdef AMB_RETAIN_ARCHIVED_SCENES
    return AMB_SCENE[scene];
#else
    return AMB_SCENE[amb_scene_catalog_index(scene)];
#endif
}
static const char *const AMB_MACRO[][4] = {
    {"WARMTH","MOTION","SUSTAIN","SPACE"},{"WARMTH","DRIFT","SUSTAIN","SPACE"},
    {"SOFT","MOTION","SHIMMER","SPACE"},{"ROUND","PULSE","GLIDE","SPACE"},
    {"SOFT","DENSITY","DUST","SPACE"},{"BLUR","MOTION","GRAIN","SPACE"},
    {"PITCH","BLUR","MOTION","SPACE"},{"WARMTH","MOTION","GLIDE","SPACE"}};
#include "amb_palette.h"
static int amb_second_editor(void){return amb_lfo_page[ambr.edit_layer];}
static amb_lfo_settings_t *amb_edit_second(void){return &amb_controls.second[ambr.edit_layer];}
static int amb_edit_rate(const amb_layer_t *l){return amb_second_editor()?amb_edit_second()->rate:l->base[P_LRATE];}
/* Session-only performance offsets. Neither modulation slot is rewritten. */
enum { EX_LFO1, EX_LFO2, EX_GRAIN, EX_TREM, EX_DELAY, EX_ROOM, EX_CHORUS,
       EX_PAN, EX_DRIVE, EX_FILTER, EX_EQ, EX_COUNT };
static struct {
    int16_t soften[EX_COUNT]; /* Q7 attenuation, 128 = silent */
    uint16_t touched,source;
    uint8_t lfo_edit,glide_edit;
} expression[4] __attribute__((section(".pool")));

static unsigned amb_expression_sound(const amb_layer_t *l)
{
    return 1+l->role*256+l->patch;
}
static int amb_expression_depth(unsigned k,unsigned effect,int depth)
{
    return depth-((depth*expression[k].soften[effect]+8192)>>14);
}
static uint8_t *amb_dest_ptr(amb_layer_t *l){expression[ambr.edit_layer].lfo_edit|=1u<<amb_second_editor();return amb_second_editor()?&amb_edit_second()->dest:&l->lfo_dest;}
static unsigned amb_edit_dest(const amb_layer_t *l){return amb_second_editor()?amb_edit_second()->dest:l->lfo_dest;}
static uint32_t amb_edit_random(void){unsigned k=ambr.edit_layer;return amb_second_editor()?amb_second[k].rnd:trk[k].lfo_rnd;}
static void amb_tick_second(unsigned k)
{
    if(k>=4)return;
    const amb_lfo_settings_t *cfg=&amb_controls.second[k];
    if(!cfg->depth){amb_second_cut[k]=amb_second[k].pitch=0;return;}
    uint32_t old=amb_second[k].phase,r=amb_second[k].rnd;
    uint32_t ph=lfo_next_phase(old,cfg->rate,trk[k].p[P_LPHASE],r,k+4);
    if(ph<old || !r){r=r?r:0x9e3779b9u+k;r^=r<<13;r^=r>>17;r^=r<<5;amb_second[k].rnd=r;}
    amb_second[k].phase=ph;
    int val=amb_second[k].val=lfo_shape(cfg->wave,r,ph);
    int faded=mulq15(val,trk[k].lfo_fade);
    int depth=amb_expression_depth(k,1,cfg->depth);
    amb_second_cut[k]=cfg->dest==0?(faded*(depth/2))>>7:0;
    amb_second[k].pitch=cfg->dest==1?(faded*(depth/12)*3)>>15:0;
}
static void amb_say(const char *s) { str_cpy(ambr.notice,s,sizeof ambr.notice); ambr.dirty = 1; ambr.notice_ms=fm1_ms; }
static unsigned amb_wrap(int n, unsigned count) { n %= (int)count; return (unsigned)(n < 0 ? n + (int)count : n); }
/* Two formerly reserved bytes store the shared scale pool without changing
 * the piece size/sector layout. Zero means the chosen stock scale (v1/v2). */
static uint16_t amb_pool(void)
{
    unsigned m=amb.layer[0].reserved | ((unsigned)amb.layer[1].reserved<<8);
    return (uint16_t)(m?m:AMB_SCALE[amb.scale]);
}
static void amb_piece_pool_set(amb_piece_t *p,unsigned pool)
{
    pool=(pool|1u)&0xfffu;p->layer[0].reserved=(uint8_t)pool;
    p->layer[1].reserved=(uint8_t)(pool>>8);
}
static void amb_pool_set(unsigned pool){amb_piece_pool_set(&amb,pool);}
/* Store a tagged four-layer mask in the last layer's unused save byte. */
static unsigned amb_sound_locks(void)
{
    unsigned saved=amb.layer[3].reserved;
    return (saved&0xf0u)==0xa0u?saved&15u:0;
}
/* All harmony edits use the same natural note/release path as AUTO. */
static void amb_revoice(void)
{
    int pcs[4],old[4];unsigned i;uint8_t busy=ambr.loading;
    ambr.loading=1;
    for(i=0;i<4;i++)old[i]=ambr.voicing[i]?ambr.voicing[i]:48+(int)i*7;
    amb_voice_lead(old,pcs,amb_chord_tones(amb_pool(),amb.key,amb.chord,pcs),ambr.voicing,48,77);
    ambr.loading=busy;
}
static int amb_acid(const amb_layer_t *l)
{
    return (l->role==3 && l->patch==11) || (l->role==7 && l->patch==1);
}
static int amb_mono_role(const amb_layer_t *l){return l->role==3 || l->role==7;}
static int amb_home_glide(const amb_layer_t *l,unsigned knob)
{return ambr.view==0 && knob==2 && amb_mono_role(l) && !amb_acid(l);}
static int amb_acid_phrase(const amb_piece_t *score,const amb_layer_t *l){return score->policy.active[1]>=AMB_ACID_PHRASE && score->policy.active[1]!=AMB_COUNTERPOINT && amb_mono_role(l);}
static const char *const acid_macro[]={"CUTOFF","RES","ENV MOD","DECAY"};
#include "amb_uta.h"
static void amb_fill_patch(amb_layer_t *l,unsigned key,unsigned k,unsigned role,unsigned patch)
{
    unsigned i;patch%=amb_patch_count(role);
    if(role==5)patch=amb_texture_current(patch);
    const amb_recipe_t *r=amb_recipe(role,patch);
    const engine_t *e=ENGINES[role==6?ENGI_AMB_SAMPLE:r->engine];
    const preset_t *pr=&e->presets[role==6?0:r->preset];
    l->role=(uint8_t)role;l->patch=(uint8_t)patch;l->engine=(uint8_t)(role==6?ENGI_AMB_SAMPLE:r->engine);
    for(i=0;i<P_E0;i++)l->base[i]=TP[i].def;
    for(i=0;i<8;i++)l->base[P_E0+i]=pr->e[i];
    l->base[P_ATK]=r->attack;l->base[P_DEC]=pr->env[1];l->base[P_SUS]=pr->env[2];l->base[P_REL]=r->release;
    l->base[P_ED_FLT]=pr->fenv;l->base[P_VOICE]=PR_MONO(pr)?V_LEGATO:V_POLY;
    l->base[P_LEVEL]=r->level;l->base[P_REV]=r->reverb;l->base[P_DLY]=r->delay;
    l->base[P_CHOR]=(int16_t)(pr->fx[1]?pr->fx[1]-1:24);
    l->base[P_ROOT]=(int16_t)key;l->base[P_SCALE]=2;l->base[P_QUANT]=0;
    l->base[P_AMODE]=l->base[P_AHOLD]=0;
    l->base[P_LRATE]=12+(int)(patch%4)*3;l->base[P_LD_FLT]=6;l->base[P_LPHASE]=-1;
    l->base[P_DIST]=role==4?4:0;l->base[P_PAN]=(int)k*22-33;
    if(role==0 || role==1 || role==5){l->base[P_SUS]=118;l->base[P_REL]=116;l->density=(uint8_t)(role==5?100:84);}
    if(role==5)l->mode=0;
    if((role!=0 && l->mode==AMB_CHANT) || (!amb_pitched(l) && l->mode==AMB_ARP))l->mode=2;
    l->base[P_FCUT]=clamp(r->color+25,0,127);l->base[P_FRES]=12;
    if(r->engine==0 && role!=6)l->base[P_E4]=r->color;
    if(role==0 && patch>=13 && patch<=15){
        /* The stock brass, triangle lead and organ provide the oscillator
         * shapes. Voice them as held chords with restrained beating and drive. */
        static const struct {uint8_t cents,mix,res,drive,chorus;int8_t interval,filter_env;} warm[]={
            {5,54,21,22,17,0,16}, {3,32,13,28,8,-12,6}, {4,28,24,13,19,0,9}
        };
        unsigned n=patch-13;
        l->base[P_VOICE]=V_POLY;l->base[P_E1]=warm[n].cents;l->base[P_E2]=warm[n].mix;
        l->base[P_E5]=warm[n].res;l->base[P_E6]=warm[n].drive;l->base[P_E7]=warm[n].interval;
        l->base[P_ED_FLT]=warm[n].filter_env;l->base[P_CHOR]=warm[n].chorus;
    }
    if(role==1 || role==3)l->base[P_TRANS]=-12;
    if(role==3){l->base[P_VOICE]=V_MONO;l->base[P_GLIDE]=clamp(25+patch*5,0,100);}
    if(role==3 && patch==16)l->base[P_TRANS]=0;
    if(role==3 && patch==17){l->base[P_E2]=28;l->base[P_E6]=44;}
    if(role==7 && patch==8){l->base[P_E2]=47;l->base[P_E3]=28;}
    if(role==3 && patch>=15)l->base[P_GLIDE]=9;
    if(role==3 && patch==13){l->base[P_TRANS]=0;l->base[P_GLIDE]=9;}
    if(role==7){l->base[P_VOICE]=V_MONO;l->base[P_GLIDE]=patch==1?45:18;l->mode=2;}
    if((role==3 && patch==11) || (role==7 && patch==1)){
        l->base[P_FRES]=63;l->base[P_ED_FLT]=58;l->base[P_GLIDE]=42;
    }
    if(l->engine==ENGI_SINEFM){l->base[P_CHOR]=0;l->base[P_DRIFT]=127;}
    if(l->engine==ENGI_AMBO){
        l->base[P_ATK]=2;l->base[P_SUS]=127;l->base[P_REL]=127;
        l->base[P_CHOR]=0;l->base[P_REV]=8;l->base[P_FCUT]=127;
        l->base[P_FRES]=l->base[P_LD_FLT]=0;
    }
    if(l->engine==ENGI_SOFTPULSE){l->base[P_DIST]=l->base[P_CHOR]=0;}
    else if(role==4){l->base[P_E2]=r->color;l->base[P_E3]=38+patch*4;l->base[P_E7]=0;}
    l->lfo_dest=0;l->lfo_depth=0;
    if(l->engine==ENGI_AMB_SAMPLE){l->base[P_LN7]=100;l->base[P_LN6]=20;}
    if(role==0 && patch>=AMB_PAD_LOWER_CHOIR && patch<=AMB_PAD_UPPER_CHOIR){
        l->base[P_E0]=AMB_LOWER_CHOIR_SOURCE+patch-AMB_PAD_LOWER_CHOIR;
        l->base[P_E7]=112;l->base[P_CHOR]=32;
    }
    if(role==5 && patch>=8 && patch<12){
        static const uint8_t texture[][5]={{27,42,29,6,107},{62,71,38,69,48},{80,64,32,19,11},{53,56,52,0,101}};
        const uint8_t *v=texture[patch-8];
        l->base[P_E1]=v[0];l->base[P_E2]=v[1];l->base[P_E3]=v[2];l->base[P_E4]=0;l->base[P_E5]=v[3];l->base[P_E6]=v[4];
    }
    if(role==5 && patch==25){
        l->base[P_E1]=78;l->base[P_E2]=65;l->base[P_E3]=54;l->base[P_E6]=29;
        l->lfo_dest=3;l->lfo_depth=96;l->base[P_LRATE]=46;
    }else if(role==5 && patch==26){
        l->base[P_E0]=31;l->base[P_E1]=102;l->base[P_E2]=89;l->base[P_E5]=76;
        l->base[P_E7]=58;l->lfo_dest=3;l->lfo_depth=83;l->base[P_LRATE]=32;
    }else if(role==5 && patch==27){
        l->base[P_E1]=62;l->base[P_E3]=36;l->base[P_LRATE]=24;
    }else if(role==5 && patch==31){
        static const int16_t wet[]={NZ_FIELD_RAIN,102,102,70,46,0,0,35};
        memcpy(l->base+P_E0,wet,sizeof wet);
        l->base[P_VOICE]=V_LEGATO;l->base[P_LD_FLT]=l->base[P_CHOR]=l->base[P_FRES]=0;
        l->base[P_FCUT]=123;
    }else if(role==5 && patch==30){
        static const int16_t rain[]={NZ_RAIN,20,52,72,38,16,0,100};
        memcpy(l->base+P_E0,rain,sizeof rain);
        l->base[P_VOICE]=V_LEGATO;l->base[P_LD_FLT]=l->base[P_CHOR]=l->base[P_FRES]=0;
        l->base[P_FCUT]=110;
    }else if(role==5 && patch>=28){
        l->base[P_E0]=AMB_FIELD_SOURCE+patch-28;l->base[P_E1]=4;
        l->base[P_E6]=3;l->base[P_E7]=r->color;l->base[P_LN6]=2;
        l->base[P_CHOR]=0;l->lfo_depth=0;
    }else if(role==5 && patch>=22){
        l->base[P_E0]=13+(patch-22);l->base[P_E1]=4;l->base[P_E6]=4;
        if(patch==23){l->base[P_E1]=2;l->base[P_E2]=-9;l->base[P_E6]=76;}
    }else if(role==5 && patch>=12){
        static const int8_t texture[][3]={
            {0,-2,39},{1,0,55},{2,-5,25},{3,3,52},{4,-4,26},
            {5,-3,55},{0,-14,65},{1,8,58},{2,-13,36},{4,-16,60}
        };
        const int8_t *bed=texture[patch-12];
        l->base[P_E0]=AMB_TEXTURE_SOURCE+bed[0];l->base[P_E1]=2;l->base[P_E2]=bed[1];
        l->base[P_E6]=bed[2];l->base[P_E7]=r->color;
    }
    if(role==7 && patch==2){l->base[P_E5]=9;l->base[P_ED_FLT]=12;}
    if(role==7 && patch==5){l->lfo_dest=3;l->lfo_depth=24;l->base[P_LRATE]=18;}
    if(role==6){l->base[P_E4]=0;l->base[P_E5]=100;l->base[P_E6]=40;l->base[P_E7]=85;l->base[P_LN7]=100;l->base[P_LN6]=20;}
    if(l->engine==ENGI_AMB_A22){
        for(i=0;i<4;i++)l->base[P_ATK+i]=pr->env[i];
        l->base[P_LD_FLT]=l->lfo_depth=0;
        l->base[P_FRES]=l->base[P_CHOR]=l->base[P_GLIDE]=0;
    }
    if(amb_uta(l) || (l->engine==ENGI_VOICE && r->preset>=FMT_MEZZO)){
        l->base[P_VLANG]=LG_JA;l->base[P_VLYR]=0;
        l->base[P_E0]=l->base[P_E7]=0;
        if(r->preset>=FMT_MEZZO){
            l->base[P_VOICE]=V_MONO;l->base[P_CHOR]=0;
            l->base[P_LRATE]=15;
        }
        l->base[P_ATK]=18;l->base[P_SUS]=112;l->base[P_REL]=64;l->base[P_FCUT]=119;
    }
    for(i=0;i<4;i++)l->macro[i]=64;
}
/* Keep existing v1-v4 saved PHASE texture edits literal; only fresh factory
 * selections use the revised unpitched recipes. Their names stay truthful. */
static int amb_legacy_texture(const amb_layer_t *l)
{return l->role==5 && l->engine==2 && (l->patch==2 || l->patch==4);}
static int amb_legacy_glass(const amb_layer_t *l)
{return l->role==0 && l->patch==3 && l->engine==ENGI_FM6;}
static const char *amb_patch_name(const amb_layer_t *l)
{return amb_legacy_texture(l)?(l->patch==2?"Glass Wind":"Distant Voices"):amb_recipe(l->role,l->patch)->name;}
static unsigned amb_patch_preset(const amb_layer_t *l)
{return amb_legacy_glass(l)?12u:amb_legacy_texture(l)?(l->patch==2?6u:8u):l->role!=6?amb_recipe(l->role,l->patch)->preset:0;}
static uint8_t ensemble_row;
static int8_t dialogue_trim[4];
static unsigned amb_melody_mode(unsigned k);
static int amb_reply_page(void){return ambr.view==5;}
static void amb_dialogue_clear(void);
static void amb_listen(unsigned k,unsigned note,unsigned velocity);
/* One twelve-bar ring. Low bits record attacks, high bits held lines.
 * No simulated events are sent to the synth by the display. */
static uint8_t amb_played[192] __attribute__((section(".lowbuf")));
static uint32_t dialogue_tick;
static void amb_strike(unsigned k,unsigned note,unsigned velocity)
{
    if(k<4)amb_played[dialogue_tick%192]|=1u<<k;
    amb_listen(k,note,velocity);
    trk_note_on(&trk[k],note,velocity);
}
static void amb_release(unsigned k);
static int amb_tail_releasing(unsigned k){return k<NTRK && ambr.handoff[k];}
static int amb_tail_any(void){return ambr.handoff[0] || ambr.handoff[1] || ambr.handoff[2] || ambr.handoff[3] || ambr.handoff[4] || ambr.handoff[5];}
/* The old and new instruments are usually unrelated. Correct both
 * smoothstep gains towards equal power (53/64 ~= 2*sqrt(2)-2).
 * The centre is -3 dB per side. Endpoints remain exact and flat.
 * Keep the original envelope for Release and waiting voices. */
static unsigned amb_overlap_gain(unsigned x)
{return x+((x*(32768u-x)>>15)*53u>>6);}
static int32_t amb_tail_envelope(unsigned k,unsigned voice)
{
    unsigned gain=ambr.tail_gain[k];
    if(k>=4)gain=amb_overlap_gain(gain);
    return mulq16(ambr.tail_env[k][voice],gain<<1);
}
static int amb_tail_finished(unsigned k){return !ambr.tail_left[k];}
static unsigned amb_track_active(unsigned k)
{unsigned i,n=0;for(i=0;i<NVOICE;i++)n+=trk[k].v[i].active!=0;return n;}
static void garden_cancel(unsigned k);
static unsigned amb_fade_ticks(unsigned ms)
{return (ms*FS+1000u*CTL-1)/(1000u*CTL);}
static void amb_begin_change(unsigned k)
{
    unsigned i;
    garden_cancel(k);
    amb_memory[k].style=0;
    ambr.grid_cue[k]=(amb_grid_cue_t){0};
    if(ambr.handoff[k])return;
    if(!amb_track_active(k)){amb_release(k);ambr.due[k]=0;ambr.tail_left[k]=0;return;}
    /* A replacement uses the selected duration for short and long synth
     * releases. Capture the current envelope, never raise it or add voices.
     * Smooth endpoints and the ordinary per-sample amp ramp avoid a cut.
     * Internal FM envelopes are held while oscillators keep running. */
    unsigned current=amb_fade_level(k,65536);
    ambr.fade_slot[k]=0;
    ambr.tail_left[k]=ambr.tail_total[k]=amb_fade_ticks(amb.release_ms)*CTL;
    ambr.tail_gain[k]=32767;amb_tail_octave[k]=amb_bar_octave[k];amb_tail_filter[k]=amb_layer_filter_setting(k);memcpy(ambr.tail_eq[k],amb.layer_eq[k],4);amb_tail_isolator[k]=(amb_controls.eq_isolator>>k)&1;
    for(i=0;i<NVOICE;i++)ambr.tail_env[k][i]=mulq16(trk[k].v[i].env,current);
    ambr.handoff[k]=1;amb_release(k);trk_all_off(&trk[k]);
    ambr.due[k]=0;ambr.dirty=1;
}
/* Release-only slots 5 and 6 use the existing mixer. They never accept
 * sequencer notes and stay inside the live voice governor. */
static int amb_crossfade(void){return !(amb_controls.walk[5]&1);}
static void amb_sound_change(unsigned k)
{
    ambr.last_edit_route[k]=0;amb_next_link[k]=0;
    amb_begin_change(k);
    ambr.overlap[k]=amb_crossfade();
}
static void amb_fresh_sound(unsigned k)
{
    amb_sound_change(k);
    memset(&expression[k],0,sizeof expression[k]);
    /* The outgoing tail already owns its FX. Start the incoming insert chain dry. */
    amb_controls.sound_preset[k]=0;
    amb_controls.trem[k]=(amb_trem_t){0};
    amb_controls.layer_thinning[k]=0;
    amb_set_slope(k,0,0);amb_set_slope(k,1,0);
    amb_set_frequency_bank(k,0);amb_controls.eq_isolator&=~(1u<<k);amb_controls.filter[k]=amb_controls.fx_shape[k]=0;amb_controls.bell_gain[k]=0;
    memset(&amb_controls.second[k],0,sizeof amb_controls.second[k]);
    memcpy(amb.grain[k],(int8_t[]){0,50,0,20},4);
    memset(amb.layer_eq[k],0,4);
    amb_bar_octave[k]=0;
    ambr.octave_seen[k+1]=ambr.octave_taps[k+1];
}
static int amb_fading_in(unsigned k){return k<4 && ambr.fade_slot[k];}
static int amb_fade_level(unsigned k,int level)
{
    if(k>=4)return level;
    if(!ambr.handoff[k] && ambr.tail_left[k])
        return mulq16(level,65536u-((3u*ambr.tail_gain[k])>>1));
    unsigned slot=ambr.fade_slot[k];
    if(!slot)return level;
    return mulq16(level,amb_overlap_gain(32768u-ambr.tail_gain[slot])*2u);
}
static __attribute__((noinline)) int amb_move_release(unsigned k)
{
    unsigned dst;
    for(dst=4;dst<NTRK && ambr.handoff[dst];dst++){}
    if(dst==NTRK)return 0;
    track_t *from=&trk[k],*to=&trk[dst];
    /* Everything through the oscillator and LFO state, excluding events. */
    amb_bar_octave[dst]=amb_tail_octave[k];
    memcpy(to,from,(unsigned)((uint8_t*)from->held-(uint8_t*)from));
    to->eng_req=to->engine;
    to->mo_cur=from->mo_cur;to->mo_prev=from->mo_prev;
    to->xf_on=to->xf=to->xin=0;
    to->p[P_LEVEL]=from->p[P_LEVEL];
    if(from->engine==ENGI_FM6){
        memcpy(FM6_NOTES(dst),FM6_NOTES(k),sizeof FM6_NOTES(k));
        memcpy(fm6_patch[dst],fm6_patch[k],sizeof fm6_patch[k]);
        fm6_pgen[dst]=fm6_pgen[k];fm6_eff[dst]=fm6_eff[k];fm6_lfo[dst]=fm6_lfo[k];
        fm6_slot[dst]=fm6_slot[k];fm6_trim[dst]=fm6_trim[k];fm6_tgen[dst]=fm6_tgen[k];
    }else if(from->engine==ENGI_AMB_SAMPLE){
        amb_pcm_invalidate(dst);
    }else if(amb_stereo_engine(from->engine)){
        voice_bank[dst].a22=voice_bank[k].a22;
        memcpy(tf_side[dst],tf_side[k],sizeof tf_side[k]);
    }else if(from->engine==7){
        drw_t[dst]=drw_t[k];memcpy(drw_v[dst],drw_v[k],sizeof drw_v[k]);
    }else if(from->engine==ENGI_DRUM){
        memcpy(drum_kit[dst],drum_kit[k],sizeof drum_kit[k]);
    }else if(from->engine==ENGI_VOICE){
        uta_seed[dst]=uta_seed[k];
        uta_hold[dst]=uta_hold[k];
        opera[dst]=opera[k];
        sing[dst]=sing[k];sing_x[dst]=sing_x[k];sing_w[dst]=sing_w[k];
        memcpy(lyr_txt[dst],lyr_txt[k],sizeof lyr_txt[k]);lyr_gen[dst]=lyr_gen[k];
    }
    tf_ic1[dst]=tf_ic1[k];tf_ic2[dst]=tf_ic2[k];tf_on[dst]=tf_on[k];tf_ft[dst]=tf_ft[k];
    if(tf_cmb[k]){memcpy(comb_buf[dst],comb_buf[k],sizeof comb_buf[k]);comb_w[dst]=comb_w[k];}
    tf_cmb[dst]=tf_cmb[k];ap_ph[dst]=ap_ph[k];
    /* The incoming engine must not ramp down from the previous mixer level. */
    mp_seen[k]=mp_seen[dst]=0;
    ambr.tail_total[dst]=ambr.tail_total[k];ambr.tail_left[dst]=ambr.tail_left[k];
    ambr.tail_gain[dst]=ambr.tail_gain[k];memcpy(ambr.tail_env[dst],ambr.tail_env[k],sizeof ambr.tail_env[k]);
    amb_grain[dst]=amb_grain[k];amb_grain[k].valid=amb_grain[k].phase=amb_grain[k].period=0;
    amb_trem_audio[dst]=amb_trem_audio[k];
    amb_trem_phase[dst]=amb_trem_phase[k];
    memcpy(amb_trem_dip[dst],amb_trem_dip[k],sizeof amb_trem_dip[k]);
    memcpy(amb_grain_controls[dst],amb_grain_controls[k],4);
    memcpy(amb_bell_state[dst],amb_bell_state[k],sizeof amb_bell_state[k]);amb_bell_gain[dst]=amb_bell_gain[k];amb_synth_slope[dst]=amb_synth_slope[k];amb_synth_edge[dst]=amb_synth_edge[k];amb_filter_previous[dst]=amb_filter_previous[k];amb_tail_filter[dst]=amb_tail_filter[k];memcpy(amb_filter_state[dst],amb_filter_state[k],sizeof amb_filter_state[k]);
    memcpy(ambr.tail_eq[dst],ambr.tail_eq[k],4);amb_tail_isolator[dst]=amb_tail_isolator[k];
    ambr.tail_left[k]=0;
    ambr.handoff[dst]=1;ambr.fade_slot[k]=dst;
    for(unsigned i=0;i<NVOICE;i++)from->v[i].active=0;
    ambr.handoff[k]=ambr.overlap[k]=0;
    return 1;
}
static int amb_piece_waiting(void)
{
    unsigned k;for(k=0;k<4;k++)if(ambr.handoff[k] && (ambr.tail_left[k] || amb_track_active(k)))return 1;
    return 0;
}
static void amb_apply_patch(unsigned k)
{
    amb_layer_t *l=&amb.layer[k];track_t *t=&trk[k];
    /* A rest or two occupied release slots can leave no partner.
     * Reuse the idle tail clock for a quarter-level entrance, reaching
     * unity by 2 s. Counterpoint already shapes its own guest entrances. */
    if(song.playing && ambr.overlap[k] && !ambr.fade_slot[k] && amb.policy.active[1]!=AMB_COUNTERPOINT){
        ambr.tail_left[k]=ambr.tail_total[k]=amb_fade_ticks(amb.release_ms<2000?amb.release_ms:2000)*CTL;
        ambr.tail_gain[k]=32768;
    }else ambr.tail_left[k]=0;
    load_begin(t,LOAD_SOUND);t->eng_req=l->engine;
    t->preset=(uint8_t)amb_patch_preset(l);
    memcpy(t->p,l->base,sizeof t->p);fm6_track_loaded(t);
    uta_hold[k]=0;
    if(amb_uta(l)){uta_seed[k]=amb_hash(fm1_ms+k*0x9e3779b9u+amb.policy.seed);lyr_set(k,uta_line(k));}
    else if(l->engine==ENGI_VOICE && t->preset>=FMT_MEZZO){memset(&opera[k],0,sizeof opera[k]);lyr_set(k,"a");}
    panic_req|=(uint8_t)(1u<<k);load_end(t);ambr.handoff[k]=0;amb_filter_previous[k]=0;memset(&amb_synth_edge[k],0,sizeof amb_synth_edge[k]);memset(amb_bell_state[k],0,sizeof amb_bell_state[k]);memset(amb_filter_state[k],0,sizeof amb_filter_state[k]);
    amb_trem_dip[k][0]=amb_trem_dip[k][1]=0;
    amb_grain[k].mix=amb_grain[k].valid=amb_grain[k].phase=0;
    for(unsigned j=0;j<4;j++)ambr.macro_smooth[k][j]=l->macro[j]*256;
    amb_base_revision[k]++;ambr.overlap[k]=0;ambr.foundation_pending[k]=(uint8_t)(l->role<2 || l->role==5);
    ambr.dirty=1;
}
static void amb_patch(unsigned k,unsigned role,unsigned patch)
{
    unsigned loading=ambr.loading;ambr.loading=1;amb_fresh_sound(k);memset(ambr.recent[k],0,16);ambr.recent_valid[k]=0;
    amb_layer_t *layer=&amb.layer[k];
    int same_role=layer->role==role,mode=layer->mode,density=layer->density;
    int muted=layer->base[P_MUTE];
    manual_run[k].left=0;
    if(!same_role){
        memset(&amb_controls.manual_arp[k],0,sizeof amb_controls.manual_arp[k]);
        amb_controls.melody[k]=0;memset(&melody_pass[k],0,sizeof melody_pass[k]);
    }
    amb_fill_patch(&amb.layer[k],amb.key,k,role,role==6?0:patch);
    if(same_role){layer->mode=mode;layer->density=density;}
    if(role==6)amb.layer[k].base[P_E0]=amb_sample_source(patch);
    amb.layer[k].base[P_MUTE]=muted;
    if(!ambr.handoff[k])amb_apply_patch(k);
    ambr.loading=loading;ambr.dirty=1;
}
#include "amb_auto_travel.h"
/* Recipes have stable indices. The live browser offers six choices. */
typedef struct {const char *name;uint8_t values[4];} amb_generator_recipe_t;
static const amb_generator_recipe_t amb_generate_recipes[]={
    {"Garden Original",{8,0,0,35}},
    {"Open Garden",{8,0,0,15}},
    {"Acid Hocket",{1,8,3,25}},
    {"Passing Lights",{2,2,1,55}},
    {"Slipstream",{6,5,1,55}},
    {"Night Circuit",{1,AMB_LOCKED,0,25}},
    {"Blue Changes",{1,AMB_MARKOV,1,38}},
    {"Kiln Drift",{2,AMB_DRIFT,1,32}},
    {"Nostalgic New Inn",{0,0,0,40}},
    {"Last Tram",{2,4,1,40}},
    {"First Ferry",{2,4,1,28}},
    {"Berlin Mornings",{1,2,0,30}},
    {"Acid Konichiwa",{2,2,1,26}},
    {"Window Light",{3,2,3,30}},
    {"Iceland Memories",{5,2,3,32}},
    {"Mars Symphonies",{5,2,0,36}},
    {"Tales of Sand Dunes",{4,0,0,34}},
    {"Cold Desert Dunes",{5,2,3,38}},
    {"303 Fellows",{1,8,0,28}},
    {"Analog Days",{1,5,0,24}},
    {"Slow Pulse",{7,AMB_LOCKED,0,24}},
    {"Sparse Echo",{4,AMB_LOCKED,0,32}},
    {"Broken Talk",{6,AMB_LOCKED,4,25}},
};
static const amb_generator_recipe_t amb_take_recipe={"Counterpoint Auto",{5,AMB_COUNTERPOINT,0,53}};
static const amb_generator_recipe_t amb_orch_recipe={"Orchestra",{5,2,AMB_ORCHESTRA,36}};
static const struct {
    const amb_generator_recipe_t *recipe;
    const char *first,*second;
} amb_generate_menu[]={
    {&amb_take_recipe,"Layers pass a melody back and forth.","Your notes stay in SEQ."},
    {&amb_generate_recipes[0],"Each layer loops at its own pace.","Listen as the loops drift apart."},
    {&amb_generate_recipes[21],"A short motif keeps returning","with long gaps between notes."},
    {&amb_generate_recipes[2],"Bass or lead plays short runs","with accents and slides."},
    {&amb_generate_recipes[13],"Pulses of three and seven cross.","One part fills gaps in another."},
    {&amb_orch_recipe,"One melody calls. Others answer.","The lead rotates every 8 bars."},
};
enum { AMB_FACTORY_GENERATE=NELEM(amb_generate_recipes), AMB_MENU_GENERATE=NELEM(amb_generate_menu),
       AMB_USER_GENERATE=4, AMB_ALL_GENERATE=AMB_MENU_GENERATE+AMB_USER_GENERATE };
/* PER4: SAMPLE has fewer than 128 factory stars. Its unused upper 16 bytes
 * hold four global recipes; bit 7 in Variation distinguishes an occupied slot. */
static uint8_t *amb_user_recipe(unsigned slot){return &favorites.factory[ENGI_SAMPLE][16+4*slot];}
static int amb_recipe_used(const uint8_t *v)
{
    return v[0]<NELEM(AMB_RHYTHMS) && v[1]<NELEM(AMB_PHRASES) && v[2]<NELEM(AMB_INTERPLAY) && v[3]>=128 && v[3]<=228;
}
/* Only explicit confirmation of the Auto preset changes the players.
 * K2, saved generator slots and the automatic pool never start a take. */
enum { AMB_LOCAL_RECIPE=AMB_FACTORY_GENERATE+1, AMB_CP_TAKE };
static void cp_start(unsigned seed);
static uint8_t amb_user_queue[4];
static unsigned amb_gen_style(unsigned k)
{
    if(ambr.generate_queued==AMB_CP_TAKE)return amb_user_queue[k];
    return ambr.gen_edit[k]?ambr.gen_candidate[k]:amb.policy.pending[k]!=255?amb.policy.pending[k]:amb.policy.active[k];
}
static void amb_apply_generate(const uint8_t values[4])
{
    memcpy(amb.policy.active,values,3);
    memset(amb.policy.pending,255,3);
    amb.policy.variation=values[3];
}
static void amb_commit_generate(void)
{
    unsigned queued=ambr.generate_queued;
    if(!queued)return;
    const uint8_t *values=queued>AMB_FACTORY_GENERATE?amb_user_queue:amb_generate_recipes[queued-1].values;
    amb_apply_generate(values);
    if(queued==AMB_CP_TAKE)cp_start(amb_hash(amb.policy.seed+fm1_ms));
    ambr.generate_queued=0;
    ambr.dirty=1;
}
/* The audio clock publishes small events. Only the display formats their labels. */
enum { AUTO_ROLE, AUTO_SOUND, AUTO_RHYTHM, AUTO_PHRASE, AUTO_INTERPLAY, AUTO_PRESET, AUTO_TRAVEL };
typedef struct { uint8_t kind, layer, role, before, after, tail; } amb_auto_event_t;
static struct {
    amb_auto_event_t events[16];
    volatile uint8_t head,tail;
    uint8_t travel,showing;
    uint32_t started;
} amb_notices __attribute__((section(".lowbuf")));
static void amb_auto_event(unsigned kind,unsigned k,unsigned before,unsigned after)
{
    if(before==after)return;
    unsigned head=amb_notices.head,next=(head+1)&15;
    if(next==amb_notices.tail)return;
    amb_notices.events[head]=(amb_auto_event_t){kind,k,amb.layer[k].role,before,after,
        kind<=AUTO_SOUND && ambr.handoff[k]?(ambr.overlap[k]?1:2):0};
    RING_PUBLISH();amb_notices.head=next;ambr.dirty=1;
}
static unsigned amb_sound_index(unsigned k)
{return amb.layer[k].role==6?(unsigned)amb.layer[k].base[P_E0]:amb.layer[k].patch;}
static unsigned amb_play_mode(unsigned k);
#include "amb_landscape.h"
#include "amb_explore.h"
/* UI scheduler. BARS publishes during the final sixteenth before the due
 * downbeat; the existing music engine applies both colour and harmony there.
 * Seconds use elapsed transport time and the same musical handoff as a turn. */
/* The preview choice is latched on REC. The transport owns progress. */
enum { RECALL_TOGETHER, RECALL_BY_LAYER, RECALL_THIN_BUILD };
static const char *const amb_handoff_names[]={"Recall","By layer","Thin & build"};
static uint8_t recall_layers,recall_length=1,recall_score_mask;
static volatile uint8_t recall_bars,recall_bar,recall_mask;
static void amb_auto_tick(void)
{
    unsigned clock=amb_walk_value(0);
    if(!clock || !song.playing || ambr.loading || recall_bar){amb_auto_reset();return;}
    /* Hold the next decision while the player inspects a route. The
     * sequencer, effects, Drift and transport keep running. */
    if(travel.jump || travel.aim.left || (amb_compass_pick() && !explore_open()))return;
    if(!travel.ready){
        ambr.loading=1;amb_landscape_start();ambr.loading=0;
    }
    unsigned now=clock==WALK_BARS?ambr.step:fm1_ms;
    if(auto_walk.armed && (int32_t)(now-auto_walk.due)<0)return;
    unsigned dice=amb_hash(amb.policy.seed+(++auto_walk.serial)*65537u);
    /* With one bar per stage the next deadline can precede the audio
     * downbeat by one step. Let an already queued manual turn land first. */
    if(auto_walk.armed && !(!amb_notices.travel && (reprise.next!=reprise.stage || travel.pending_layers))){
        int before=travel.wanted;
        amb_notices.travel=1;amb_landscape_turn(1);
        if(amb_landscape_name(before)!=amb_landscape_name(travel.wanted))
            amb_auto_event(AUTO_TRAVEL,0,before+20,travel.wanted+20);
    }
    unsigned lo=amb_walk_value(1),hi=amb_walk_value(2);
    unsigned delay=lo+((dice>>2)%(hi>=lo?hi-lo+1:1));
    auto_walk.started=now;
    auto_walk.due=clock==WALK_BARS?(now/16+delay)*16:now+amb_clock_interval(clock)*delay;
    auto_walk.armed=1;
}

#include "amb_first_ferry.h"
#include "amb_three_songs.h"
#include "amb_linen_and_bow.h"
#include "amb_umbra_meridian.h"
#include "amb_desert_songs.h"
#include "amb_303_fellows.h"
#include "amb_analog_days.h"
#include "amb_memory_songs.h"
#include "amb_songbook.h"
static void amb_encore_score(amb_piece_t *p,unsigned scene);
enum { AMB_FACTORY_TAIL_MS=9000 };
static void amb_make_scene(amb_piece_t *p,unsigned scene)
{
#ifdef AMB_RETAIN_ARCHIVED_SCENES
    static const uint8_t roles[6][4]={{0,1,2,4},{0,5,2,4},{1,0,3,5},{0,3,2,5},{2,0,3,4},{5,1,2,4}};
    static const uint8_t roots[6]={0,5,2,7,3,9};
#else
    static const uint8_t roles[4]={0,1,2,4};
#endif
    /* Key, scale, tempo, harmonic interval, conductor, room, echo and four chairs.
     * The last column of each chair is its level in this arrangement. */
    typedef struct {uint8_t key,scale,bpm,auto_index,styles[3],room,echo;
                    uint8_t chair[4][4];} arrangement_t;
    static const arrangement_t arrangements[]={
#ifdef AMB_RETAIN_ARCHIVED_SCENES
        {2,1,58,4,{1,5,0},96,28,{{2,8,2,93},{0,9,1,73},{1,11,2,56},{2,9,2,67}}},
        {2,2,62,5,{1,5,0},104,12,{{0,10,1,94},{1,8,3,67},{2,9,3,46},{5,0,2,28}}},
        {5,3,80,3,{5,5,3},82,58,{{0,12,1,67},{2,10,0,82},{3,8,2,77},{5,3,1,38}}},
        {9,1,92,2,{1,2,0},64,32,{{2,9,0,91},{0,11,2,75},{3,8,1,75},{4,2,0,50}}},
        {0,1,54,5,{2,5,0},97,22,{{2,8,0,85},{0,9,2,56},{2,8,0,62},{0,14,3,65}}},
#endif
        {2,2,72,4,{8,0,0},102,57,{{0,16,1,89},{2,11,2,94},{3,9,1,67},{4,8,1,84}}},
#ifdef AMB_RETAIN_ARCHIVED_SCENES
        /* Pear Orchard: two independent tine voices over a sustained Skylight drone. */
        {5,3,66,4,{8,0,0},87,33,{{0,17,1,87},{2,12,2,81},{1,12,2,48},{2,13,3,59}}},
#endif
        /* Tide Atlas: bowed bass register, nylon and linen against an ocean drum. */
        {4,2,57,5,{5,3,0},99,25,{{0,18,1,82},{2,9,1,85},{1,13,2,71},{5,12,2,29}}},
#ifdef AMB_RETAIN_ARCHIVED_SCENES
        /* Pocket Orrery: crossing short pulses, with the shaker as quiet clockwork. */
        {7,1,91,3,{3,2,1},64,39,{{2,12,0,87},{0,14,2,68},{3,10,1,73},{5,15,1,29}}},
#endif
        /* Last Tram: nocturnal sax, piano and pedal with the air of a tape machine. */
        {9,0,63,4,{2,4,1},96,19,{{0,21,1,100},{2,14,0,91},{3,9,1,53},{5,1,1,16}}},
        {2,0,88,5,{3,2,0},110,42,{{3,1,0,83},{0,4,1,81},{2,12,1,58},{1,7,2,49}}},
        {5,2,70,4,{2,2,1},105,43,{{3,5,1,78},{0,6,2,67},{1,4,2,53},{5,12,2,23}}},
        {3,1,67,3,{1,2,3},72,0,{{2,14,0,90},{2,14,1,67},{2,14,1,67},{2,14,2,37}}}
    };
#ifdef AMB_RETAIN_ARCHIVED_SCENES
    _Static_assert(AMB_SCENE_LINEN_AND_BOW==8+NELEM(arrangements),"factory catalog");
#else
    _Static_assert(NELEM(arrangements)==6,"factory arrangement templates");
#endif
    #ifdef AMB_RETAIN_ARCHIVED_SCENES
    unsigned requested=scene%AMB_SCENE_COUNT;
#else
    unsigned requested=scene;
#endif
    unsigned variation=requested;
    requested=amb_score_parent(requested);
    unsigned songbook=requested-AMB_SCENE_BLUE_PLATFORM;
    if(songbook<NELEM(amb_songbook))requested=amb_songbook[songbook].scene;
    scene=requested;
    if(requested==AMB_SCENE_LINEN_AND_BOW)scene=AMB_SCENE_WINDOW_LIGHT;
    if(requested==AMB_SCENE_UMBRA_MERIDIAN || requested==AMB_SCENE_EMBER_MERIDIAN)scene=AMB_SCENE_TIDE_ATLAS;
    if(requested==AMB_SCENE_LONG_LEE || requested==AMB_SCENE_COLD_DESERT || requested==AMB_SCENE_303_FELLOWS || requested==AMB_SCENE_ANALOG_DAYS || requested>=AMB_SCENE_ANALOG_WARM)scene=0;
    if(scene==AMB_SCENE_INN){
        uint8_t *out=(uint8_t *)p;
        /* Small words occupy one byte. Larger literals and repeated word runs
         * preserve every byte of the owner's original saved song. */
        for(unsigned at=0;at<sizeof amb_nostalgic;){
            unsigned token=amb_nostalgic[at++];
            if(token<127){*out++=(uint8_t)token;*out++=0;}
            else if(token==127){memcpy(out,amb_nostalgic+at,2);at+=2;out+=2;}
            else{
                unsigned back=2*(1+(((token>>5)&3)<<8)+amb_nostalgic[at++]);
                unsigned words=(token&31)+2;
                while(words--){memcpy(out,out-back,2);out+=2;}
            }
        }
        /* Only the factory copy gets the new default handoff. */
        p->release_ms=AMB_FACTORY_TAIL_MS;
        return;
    }
    unsigned arrangement_scene=scene==AMB_SCENE_FIRST_FERRY?AMB_SCENE_TIDE_ATLAS:scene;
#ifdef AMB_RETAIN_ARCHIVED_SCENES
    const arrangement_t *arr=scene<6?0:&arrangements[arrangement_scene-6-(arrangement_scene>AMB_SCENE_INN)-(arrangement_scene>AMB_SCENE_FIRST_FERRY)];
    unsigned root=scene<6?roots[scene]:0;
    unsigned fallback_bpm=72+scene*5;
#else
    /* The production picker never offers the archived arrangement rows. */
    const arrangement_t *arr=0;
    if(arrangement_scene==AMB_SCENE_GARDEN)arr=&arrangements[0];
    else if(arrangement_scene==AMB_SCENE_TIDE_ATLAS)arr=&arrangements[1];
    else if(arrangement_scene>=AMB_SCENE_LAST_TRAM)
        arr=&arrangements[arrangement_scene-AMB_SCENE_LAST_TRAM+2-(arrangement_scene>AMB_SCENE_FIRST_FERRY)];
    unsigned root=0;
    unsigned fallback_bpm=72;
#endif
    unsigned i,j;
    memset(p,0,sizeof *p);p->magic=AMB_MAGIC;p->version=AMB_VERSION;
    amb_policy_init(&p->policy,0x414d4200u+requested);p->release_ms=AMB_FACTORY_TAIL_MS;p->master=760;
    p->key=arr?arr->key:root;p->scale=arr?arr->scale:0;p->auto_index=arr?arr->auto_index:3;
    if(arr)memcpy(p->policy.active,arr->styles,3);
    p->evolve[0]=100;p->evolve[1]=35;p->evolve[2]=20;p->evolve[3]=15;
    for(i=0;i<G_COUNT;i++)p->global[i]=GP[i].def;
    p->global[G_BPM]=arr?arr->bpm:fallback_bpm;p->global[G_RSIZE]=arr?arr->room:94;p->global[G_RDAMP]=arr?62:82;
    p->global[G_DMIX]=arr?arr->echo:45;p->global[G_DFDBK]=55;p->global[G_DTIME]=7;p->global[G_RTYPE]=0;
    p->global[G_CLIP]=14;p->global[G_CDEPTH]=35;p->global[G_CRATE]=17;p->global[G_DMOD]=22;
    for(i=0;i<4;i++){
#ifdef AMB_RETAIN_ARCHIVED_SCENES
        unsigned role=arr?arr->chair[i][0]:roles[scene][i];
        unsigned patch=arr?arr->chair[i][1]:(scene+i*2)%8;
#else
        unsigned role=arr?arr->chair[i][0]:roles[i];
        unsigned patch=arr?arr->chair[i][1]:i*2;
#endif
        amb_layer_t *l=&p->layer[i];l->generated=1;l->mode=role==0?3:2;
        l->density=(uint8_t)(i==3?20:35);l->follow=100;l->speed=arr?arr->chair[i][2]:1;
        for(j=0;j<16;j++)l->velocity[j]=76;
        amb_fill_patch(l,p->key,i,role,patch);
        l->level=arr?arr->chair[i][3]:(uint8_t)l->base[P_LEVEL];
    }
    /* Pitch and timing come from the live conductor for every factory layer. */
    if(scene==AMB_SCENE_GARDEN){
        p->eq[2]=-5;p->global[G_WIDTH]=102;p->global[G_RMOD]=126;
        p->master=1010;p->global[G_RTYPE]=5;p->global[G_DTYPE]=4;p->global[G_DFDBK]=59;
        p->layer[1].density=40;p->layer[3].density=35;p->policy.variation=35;
        p->layer[0].base[P_FCUT]=78;p->layer[2].base[P_TRANS]=0;p->layer[2].base[P_GLIDE]=20;
        for(i=0;i<4;i++)p->layer[i].base[P_PAN]=0;
        p->layer[0].base[P_PAN]=-8;p->layer[1].base[P_PAN]=10;
    }
    for(i=0;i<4;i++){p->grain[i][1]=50;p->grain[i][3]=20;}
    amb_anchor_master(p);
    if(scene==AMB_SCENE_LAST_TRAM){
        p->layer[0].mode=AMB_CHANT;
        p->layer[0].density=45;
        p->layer[0].base[P_SUS]=108;p->layer[0].base[P_REL]=60;
        p->layer[0].base[P_REV]=52;
        p->layer[1].density=24;p->layer[1].base[P_TRANS]=-12;
        p->layer[2].mode=4;
    }
#ifdef AMB_RETAIN_ARCHIVED_SCENES
    if(scene==6)p->layer[0].density=46;
    if(scene==7)p->layer[0].mode=AMB_CHANT;
    if(scene==10){
        /* Two pianos on five- and eleven-step loops. The lower, closer
         * instrument and the distant answer share a major pentatonic pool. */
        p->layer[0].reserved=0x95;p->layer[1].reserved=0x02;
        p->layer[0].base[P_TRANS]=-12;p->layer[0].base[P_PAN]=-18;
        p->layer[2].base[P_PAN]=26;p->layer[2].base[P_E2]=38;
        p->layer[2].base[P_REV]=87;p->layer[2].base[P_DLY]=12;
        p->layer[1].mode=2;p->layer[3].mode=2;
        p->policy.variation=18;p->evolve[1]=15;p->evolve[2]=12;
    }
#endif
    if(scene==AMB_SCENE_FIRST_FERRY)amb_first_ferry(p);
    else if(scene>=AMB_SCENE_EVENING_ARRAY)amb_finish_new_song(p,scene);
    if(requested==AMB_SCENE_LINEN_AND_BOW)amb_linen_and_bow(p);
    if(requested==AMB_SCENE_UMBRA_MERIDIAN || requested==AMB_SCENE_EMBER_MERIDIAN)amb_umbra_meridian(p);
    if(requested==AMB_SCENE_EMBER_MERIDIAN)amb_ember_meridian(p);
    if(requested==AMB_SCENE_LONG_LEE)amb_finish_desert(p,&sand_dunes_recipe);
    if(requested==AMB_SCENE_COLD_DESERT)amb_finish_desert(p,&cold_desert_recipe);
    if(requested==AMB_SCENE_303_FELLOWS)amb_303_fellows(p);
    if(requested==AMB_SCENE_ANALOG_DAYS || requested==AMB_SCENE_ANALOG_WARM)
        amb_analog_days(p,requested==AMB_SCENE_ANALOG_WARM);
    if(requested>=AMB_SCENE_NIGHT_WIRE)amb_memory_song(p,requested-AMB_SCENE_NIGHT_WIRE);
    if(songbook<NELEM(amb_songbook))amb_songbook_parts(p,songbook);
    if(variation>=AMB_SCENE_TRABALENGUAS)amb_encore_score(p,variation);
}
static const uint8_t recall_mix_ids[]={
    G_BPM,G_SWING,G_DFDBK,G_DCOLOR,G_DMIX,G_RSIZE,G_RDAMP,G_CRATE,G_CDEPTH,
    G_DREL,G_DJF,G_CLIP,G_PUNCH,G_DUCK,G_CSTER,G_WIDTH,G_RMOD,G_RRATE,
    G_RPRE,G_RFILT,G_RWIDE,G_DSPRY,G_DMOD
};
typedef struct {
    int16_t global[NELEM(recall_mix_ids)],master;
    uint8_t anchor[4];
    int8_t eq[4];
} amb_recall_mix_t;


typedef struct {amb_piece_t piece;amb_take_t take;} amb_take_song_t;
_Static_assert(sizeof(amb_take_song_t)<=ST_PAYLOAD_MAX,"voice take fits an existing song");
typedef struct {
    union {
        amb_take_song_t legacy;
        struct { amb_piece_t piece; amb_song_controls_t compact; amb_recall_mix_t mix; };
    };
    amb_song_controls_t extended;
} amb_song_record_t;
_Static_assert(sizeof(amb_song_controls_t)==168 && sizeof(amb_take_song_t)==3648 &&
               sizeof(amb_song_record_t)<=ST_PAYLOAD_MAX,"preserve full-length takes and old wire offsets");
static amb_song_record_t amb_pending_song __attribute__((section(".pool")));
#define amb_pending amb_pending_song.piece
/* After amb_stage_take the audio bank owns the incoming sample. The space
 * beyond the compact controls is free throughout a gradual recall. */
#define recall_mix amb_pending_song.mix

/* Both scores use the live handoff harmony and mix.
 * A layer's generator, seed and special phrasing come from its own score. */
static const amb_piece_t *amb_layer_score(unsigned k)
{
    return (recall_score_mask&(1u<<k))?&amb_pending:&amb;
}
static int amb_recall_allows(unsigned k,unsigned step)
{
    if(recall_layers!=RECALL_THIN_BUILD || !recall_bar)return 1;
    unsigned phase=((recall_bar-1u)*16u+(step&15u))/(2u*recall_bars);
    if(phase==2 || phase==3)return !(step%4u || (k+step/4u)%3u);
    if(phase==4)return k<2;
    return phase!=5 || k!=3;
}
static uint8_t amb_load_controls,amb_load_take,amb_capture_page,amb_replace_take;
static uint32_t amb_input_seen,amb_input_ms;

static volatile uint8_t amb_pending_ready;
static void journey_fx_reset(void);
static void amb_release(unsigned k);
static const amb_song_controls_t *amb_recall_controls(void)
{
    if(!amb_load_controls)return &amb_legacy_controls;
    return amb_load_take?&amb_pending_song.extended:&amb_pending_song.compact;
}
static void amb_stage_take(void)
{
    take_rec.running=amb_capture_page=amb_replace_take=0;
    take_generation[take_active^1]++;
    take_banks[take_active^1]=amb_pending_song.legacy.take;
    RING_PUBLISH();
}
/* The song owns its mix. Only an explicit whole-mix turn can raise the
 * listening limit. Apply it before smoothing, including on outgoing tails. */
static unsigned amb_capped_master(unsigned gain)
{
    return gain>ambr.master_limit?ambr.master_limit:gain;
}
static unsigned amb_master_goal(void)
{
    return amb_capped_master(ambr.piece_transition?ambr.piece_master:amb.master);
}
static void amb_install(const amb_piece_t *p)
{
    const amb_song_controls_t *incoming=amb_recall_controls();
    unsigned arrived=recall_mask;
    if(amb_load_take){
        if(!recall_bar)amb_stage_take();
        take_active^=1;
        amb_load_take=0;
    }
    take_incoming_layers=0;
    unsigned k;
    ambr.loading=1;
    for(k=0;k<4;k++)if(!(arrived&(1u<<k)))amb_sound_change(k);
    /* Crossfade the sounding level too. The saved target stays intact,
     * and a live MASTER turn takes over at the current audible level. */
    ambr.master_steps=!arrived && song.playing && amb_tail_any() && amb_crossfade() &&
        (ambr.master_steps || amb_master_goal()!=amb_capped_master(p->master))?amb_fade_ticks(amb.release_ms):0;
    if(!arrived && amb_tail_any() && !amb_crossfade()){
        if(!ambr.piece_transition){ambr.piece_master=amb.master;memcpy(ambr.piece_eq,amb.eq,4);amb_piece_isolator=amb_controls.eq_isolator&16;}
        ambr.piece_transition=1;
        /* Silent old layers also wait for the coordinated piece handoff. */
        for(k=0;k<4;k++)if(!ambr.handoff[k]){ambr.handoff[k]=1;ambr.tail_left[k]=ambr.tail_total[k]=0;amb_tail_filter[k]=amb_layer_filter_setting(k);memcpy(ambr.tail_eq[k],amb.layer_eq[k],4);amb_tail_isolator[k]=(amb_controls.eq_isolator>>k)&1;}
    }else ambr.piece_transition=0;
    amb_dialogue_clear();amb_reset_controls=*incoming;
    for(k=0;k<4;k++)if(!(arrived&(1u<<k))){memset(&melody_pass[k],0,sizeof melody_pass[k]);manual_run[k].left=0;}
    amb_controls=*incoming;
    amb_notices.head=amb_notices.tail=amb_notices.showing=amb_notices.travel=0;
    if(arrived!=15)memset(amb_second,0,sizeof amb_second);
    amb_limiter_settings(amb_controls.ceiling,amb_controls.release);amb_load_controls=0;
    for(k=0;k<4;k++)amb_bar_octave[k]=amb_controls.octave[k];
    memcpy(ambr.octave_seen,(const void *)ambr.octave_taps,sizeof ambr.octave_seen);
    ambr.zen_scene=amb_controls.flags&(ZEN_TRAIN|ZEN_AFTERGLOW);
    amb_monitor_requested=(amb_controls.flags>>1)&1u;
    ambr.generate_queued=0;
    memset(ambr.gen_edit,0,sizeof ambr.gen_edit);
    ambr.evolve_open=ambr.evolve_queued=0;memset(&travel,0,sizeof travel);amb_auto_reset();amb_paused_rhythm_bar=0;
    uta_edit=0;
    memcpy(uta_live,uta_pending,sizeof uta_live);
    memcpy(uta_reset,uta_pending,sizeof uta_reset);
    amb=*p;
    journey.depart=journey.scene_pending=0;
    journey_fx_reset();
    memset(expression,0,sizeof expression);
    /* Older songs used bit 1 for Endless. Never take over a written
     * part just because a player had selected that distance setting. */
    if(!(amb.policy.memory&J_MEMORY)){
        amb.policy.memory=J_LEGACY;
        amb_controls.walk[5]&=~2u;
    }
    memcpy(amb_reset_piece.layer,p->layer,sizeof amb_reset_piece.layer);
    memcpy(amb_reset_piece.layer_eq,p->layer_eq,sizeof amb_reset_piece.layer_eq);
    memcpy(amb_reset_piece.grain,p->grain,sizeof amb_reset_piece.grain);
    if((arrived&recall_score_mask)!=15){
        memset(amb_memory,0,sizeof amb_memory);
        memset(ambr.recent,0,sizeof ambr.recent);
        memset(ambr.recent_valid,0,sizeof ambr.recent_valid);
        memset(ambr.playhead_valid,0,sizeof ambr.playhead_valid);
    }
    memset(&ambr.harmony_walk,0,sizeof ambr.harmony_walk);ambr.reset_pending=0;
    ambr.solo=(int8_t)amb.layer[0].solo_plus1-1;ambr.chord_q=ambr.proposal=255;
    for(k=0;k<4;k++)if(!(arrived&(1u<<k)) && !ambr.handoff[k])amb_apply_patch(k);
    if(arrived!=15){
        if(amb.policy.active[0]==8)for(k=0;k<4;k++)ambr.voicing[k]=50+(int)k*7;
        amb_revoice();
    }recall_bars=recall_bar=recall_mask=recall_score_mask=0;ambr.loading=0;ambr.dirty=1;
}
static int amb_melody_layer(const amb_layer_t *l)
{
    return !l->generated && l->role!=4 && l->role!=5;
}
enum { AMB_MELODY_DRIFT = 3 };
#include "amb_warm_orbit.h"
#include "amb_rap_scores.h"
static void amb_encore_score(amb_piece_t *p,unsigned scene)
{
    if(scene==AMB_SCENE_WARM_ORBIT){amb_warm_orbit(p);return;}
    if(scene>=AMB_SCENE_SUELA){amb_rap_score(p,scene-AMB_SCENE_SUELA);return;}
    static const uint8_t tongue[]={67,67,0,64,67,0,67,67,0,64,67,0,67,67,64,0};
    static const uint8_t accents[]={106,45,0,67,90,0,63,40,0,100,51,0,81,43,67,0};
    amb_layer_t *l=&p->layer[3];
    static const amb_score_param_t mouth[]={
        {P_VLANG,LG_JA},{P_VLYR,0},{P_E2,5},{P_E3,5},{P_E4,52},{P_E5,37},{P_E6,83},
        {P_ATK,0},{P_DEC,18},{P_SUS,32},{P_REL,11},{P_CHOR,0},{P_DLY,0},{P_REV,9}
    };
    amb_score_params(l->base,mouth,NELEM(mouth));
    l->level=110;l->speed=0;l->swing=8;
    memcpy(l->notes,tongue,sizeof tongue);memcpy(l->velocity,accents,sizeof accents);
}
/* Factory arrangements can start with their own editable Travel choices.
 * The same staged control record is used for immediate and bar-boundary recalls. */
#if defined(AMB_RETAIN_ARCHIVED_SCENES) || defined(AMB_FACTORY_SOURCE)
/* Both score families use Fast (2–4 bars), Endless, Crossfade,
 * Written Evolve and Auto FX. The songbook packer stores these per song. */
static const amb_song_controls_t amb_factory_controls={
    .tag='T',.schema=1,.flags=ZEN_TRAIN,
    .walk={WALK_BARS,2,4,8,WALK_REPRISE,2|JFX_ON}
};
#include "amb_solar_scores.h"
static void amb_stage_factory(unsigned scene)
{
    memset(uta_pending,0,sizeof uta_pending);
    amb_load_take=0;amb_load_controls=1;
    amb_pending_song.compact=amb_factory_controls;
    if(scene>=AMB_SCENE_SOLAR_BLUE_HOUR && scene<AMB_SCENE_COUNT){
        amb_solar_score(scene-AMB_SCENE_SOLAR_BLUE_HOUR);
        return;
    }
    amb_make_scene(&amb_pending,scene);
    amb_pending.policy.memory=J_DEFAULT;
    if(scene>=AMB_SCENE_BLUE_PLATFORM){

        for(unsigned k=0;k<4;k++)
            if(amb_melody_layer(&amb_pending.layer[k]))
                amb_pending_song.compact.melody[k]=AMB_MELODY_DRIFT;
        if(scene==AMB_SCENE_AME || scene==AMB_SCENE_YORU){
            unsigned dawn=scene==AMB_SCENE_YORU;
            str_cpy(uta_pending[dawn?3:0],uta_phrases[dawn?5:3],UTA_CAP);
        }
    }
    if(scene>=AMB_SCENE_TONI && scene<AMB_SCENE_COUNT){
        unsigned parent=amb_score_parent(scene);
        if(parent<=AMB_SCENE_LENGUA){
            for(unsigned k=0;k<4;k++){
                str_cpy(uta_pending[k],amb_vocal_text[parent-AMB_SCENE_TONI][k],UTA_CAP);
                /* Phrase Arp gates each attack for one cell, so the tongues
                 * actually release in the spaces between written notes. */
                if(k==1 || (parent==AMB_SCENE_LENGUA && k<3)){
                    amb_pending_song.compact.manual_arp[k].enabled=1;
                    amb_pending_song.compact.manual_arp[k].order=ARP_PLAYED;
                }
            }
        }
        for(unsigned k=0;k<4;k++)
            if(amb_melody_layer(&amb_pending.layer[k]))
                amb_pending_song.compact.melody[k]=AMB_MELODY_DRIFT | (2u<<2);
    }
    if(scene==AMB_SCENE_TRABALENGUAS){
        str_cpy(uta_pending[3],"tsi ki te ke chi ki tu ku",UTA_CAP);
        amb_pending_song.compact.manual_arp[3].enabled=1;
        amb_pending_song.compact.manual_arp[3].order=ARP_PLAYED;
    }else if(scene>=AMB_SCENE_SUELA && scene<AMB_SCENE_COUNT)amb_rap_stage(scene-AMB_SCENE_SUELA);
    if(scene==AMB_SCENE_RAIN_ON_GLASS || scene==AMB_SCENE_LOW_TIDE_GLASS){
        /* The first quartet layer drifts every 16 loops, the others every four. */
        for(unsigned k=0;k<4;k++)
            amb_pending_song.compact.melody[k]=AMB_MELODY_DRIFT|((k==0?3:1)<<2);
    }
    if(scene==AMB_SCENE_GLASS_LANDING || scene==AMB_SCENE_NIGHT_BUS || scene==AMB_SCENE_RAIN_ON_GLASS){
        amb_arp_t *a=&amb_pending_song.compact.arp[0];
        int night=scene==AMB_SCENE_NIGHT_BUS;
        a->order=night?ARP_DOWN:ARP_UP_DOWN;
        a->spread=!night;
        a->layer_time=night;
        a->gate=night?5:8;
        /* A slow, editable amplitude swell leaves room for the piano reply. */
        if(scene==AMB_SCENE_GLASS_LANDING)amb_pending_song.compact.trem[0]=(amb_trem_t){.rate=-49,.depth=78};
    }
}
#else
#include "amb_factory_bank.h"
#endif
static void amb_start_factory(unsigned scene)
{
    unsigned i,j;ambr.gain_target=255;amb_install(&amb_pending);amb_pending_ready=0;
    trk_live=4;song.sel=0;ambr.target=ambr.edit_layer=0;ambr.phase=ambr.step=0;ambr.last_play=0;
    ambr.local_preset=0;ambr.piece_preview=255;ambr.preset_position=(uint8_t)scene;
    for(i=0;i<4;i++)for(j=0;j<4;j++)ambr.macro_smooth[i][j]=64*256;
    amb_say(amb_scene_text(scene));
}
static void amb_factory(unsigned scene)
{
    amb_stage_factory(scene);amb_start_factory(scene);
}
static void amb_scan_slots(void);
/* Follow the transport across song recalls and all views. A quick save
 * stop is part of the same performance. A longer stop holds the final
 * reading until the next start. Unsigned deltas survive clock wrap. */
static struct {
    uint32_t elapsed,stamp;
    uint8_t state;
} session_time __attribute__((section(".pool")));
static void amb_session_tick(int playing,uint32_t now)
{
    uint32_t delta=now-session_time.stamp;
    if(session_time.state==1){
        session_time.elapsed+=delta;
        session_time.state=playing?1:2;
        session_time.stamp=now;
    }else{
        if(delta>=5000u)session_time.state=0;
        if(playing){
            session_time.elapsed=session_time.state?session_time.elapsed+delta:0;
            session_time.stamp=now;session_time.state=1;
        }
    }
}
static void amb_init(void)
{
    memset(&session_time,0,sizeof session_time);
    tono_a22_init();
#if defined(USB_DUPLEX) && FELUCCA_UAC
    usb_duplex_switch(1);
#endif
    amb_sample_seek_init();tono_init_tables();rain_init();
    memset(&ambr,0,sizeof ambr);ambr.master_raw=1024;
    /* Software-only renders have no pot. The panel sets the listening
     * limit in master_boot before the first audio interrupt. */
    ambr.master_limit=1023;
    amb_factory(AMB_SCENE_GARDEN);amb_scan_slots();
    ambr.dirty=1; kb_mask=0;perf_mask=0;song.grid=2;
}
static void amb_release(unsigned k)
{
    unsigned i;
    for(i=0;i<ambr.held_n[k];i++) trk_note_off(&trk[k],ambr.held[k][i]);
    ambr.held_n[k]=0;ambr.off[k]=0;
}
static void amb_note(unsigned k,unsigned note,unsigned vel,unsigned duration)
{
    unsigned n=ambr.held_n[k];
    if(trk[k].engine==ENGI_VOICE && trk[k].preset>=FMT_MEZZO)opera[k].next_duration=duration;
    amb_strike(k,note,vel);
    if(n<4) ambr.held[k][ambr.held_n[k]++]=(uint8_t)note;
    ambr.off[k]=duration;
}
/* Audio sees only copies plus bounded macro/evolution offsets. Saved base
 * arrays, source IDs and manual patterns are never written here. */
/* Wire IDs are stable across saves. The first four are the original routes. */
static const uint8_t amb_route_param[]={
    P_E0,P_E1,P_E2,P_E3,P_E4,P_E5,P_E6,P_E7,
    P_ATK,P_DEC,P_SUS,P_REL,P_FTYPE,P_FRES,P_DIST,P_DTYPE,P_DTONE,
    P_CHOR,P_DLY,P_REV,P_APDEP,P_APRATE,P_APWAVE,P_GLIDE,P_VOICE,P_TRANS,
    P_LRATE,P_LWAVE,P_LN0+DV_KICK,P_LN0+DV_SNARE,P_LN0+DV_HATC,P_LN0+DV_TOM,P_LN7,P_LN6
};
enum { ROUTE_PARAM=4, ROUTE_MACRO=4+NELEM(amb_route_param), ROUTE_EQ=ROUTE_MACRO+4,
       ROUTE_MODE=ROUTE_EQ+4, ROUTE_SPEED, ROUTE_DENSITY, ROUTE_FOLLOW, ROUTE_SWING,
       ROUTE_FILL, ROUTE_MUTATE, ROUTE_NOTE, ROUTE_VEL, ROUTE_GRAIN, ROUTE_HOME_DENSITY=ROUTE_GRAIN+4,
       ROUTE_FX_TYPE, ROUTE_FX_FREQ, ROUTE_FX_RES, ROUTE_FX_GAIN, ROUTE_FX_SLOPE,
       ROUTE_SYN_GAIN, ROUTE_SYN_SLOPE, ROUTE_TREM_RATE, ROUTE_TREM_DEPTH, ROUTE_TREM_SHAPE, ROUTE_TREM_PHASE, ROUTE_DELAY_TYPE, ROUTE_EQ_TYPE,
       ROUTE_ARP_SOURCE, ROUTE_ARP_TIMING, ROUTE_ARP_GATE, ROUTE_ARP_ORDER, ROUTE_ARP_RANGE,
       ROUTE_MELODY_MODE, ROUTE_ARP_STYLE, ROUTE_ARP_HITS, ROUTE_SLIDE, ROUTE_HIT, ROUTE_HOLD=ROUTE_HIT+4, ROUTE_COUNT };
static const param_desc_t *amb_param_desc(const amb_layer_t *l,unsigned id);
static int amb_lfo_offset(unsigned k,int span)
{
    int phase=trk[k].lfo_val*amb_expression_depth(k,0,amb.layer[k].lfo_depth)/32767;
    int scaled=phase*span;
    return (scaled+(scaled<0?-100:100))/200;
}
static int amb_routed(unsigned k,unsigned route,int base,int lo,int hi)
{
    /* Two states cross at half depth, just like Arp Style and Timing. */
    int span=hi-lo==1?2:hi-lo;
    int delta=amb.layer[k].lfo_dest==route?amb_lfo_offset(k,span):0;
    const amb_lfo_settings_t *other=&amb_controls.second[k];
    if(other->depth && other->dest==route){
        int scaled=(amb_second[k].val*amb_expression_depth(k,1,other->depth)/32767)*span;
        delta+=(scaled+(scaled<0?-100:100))/200;
    }
    return delta?clamp(base+delta,lo,hi):base;
}
/* Pattern Mode uses a contiguous knob range, including Arp on pitched layers. */
static int amb_arp_switch(unsigned k,unsigned route,int base)
{
    /* A two-position switch should cross at half depth on either side. */
    return amb_routed(k,route,base,0,1);
}
static unsigned amb_play_mode(unsigned k)
{
    const amb_layer_t *l=&amb.layer[k];
    unsigned skip=l->role!=0 && amb_pitched(l);
    unsigned max=amb_pitched(l)?AMB_ARP-skip:4;
    unsigned mode=amb_routed(k,ROUTE_MODE,l->mode-(skip && l->mode==AMB_ARP),0,max);
    return mode+(skip && mode==max);
}
static const uint16_t amb_filter_hz[]={80,125,200,315,500,800,1000,1250,1600,2000,2500,3150,4000,6300,10000,16000};
static unsigned amb_frequency_hz(unsigned index,unsigned bank)
{return bank?clamp((int)(((bank-1)*16+index+1)*100),100,16000):amb_filter_hz[index];}
static int amb_turn_hz(int hz,int delta)
{return clamp(((hz+(delta>0?0:99))/100+delta)*100,100,16000);}
static unsigned amb_order_code(unsigned order)
{return order==3?5:order==4?3:order;}
static unsigned amb_mod_slope(unsigned k,unsigned route,unsigned slope,int fallback)
{
    int order=amb_slope_order(slope?slope:fallback);
    int moved=amb_routed(k,route,order,1,4);
    return moved==order?slope:amb_order_code(moved);
}
static unsigned amb_layer_filter_setting(unsigned k)
{
    unsigned filter=amb_controls.filter[k],shape=amb_controls.fx_shape[k],slope=amb_slope(k,1);
    unsigned bank=amb_frequency_bank(k);
    const amb_layer_t *l=&amb.layer[k];
    const amb_lfo_settings_t *b=&amb_controls.second[k];
    if((l->lfo_depth && (unsigned)(l->lfo_dest-ROUTE_FX_TYPE)<5) ||
       (b->depth && (unsigned)(b->dest-ROUTE_FX_TYPE)<5)){
        unsigned mode=amb_routed(k,ROUTE_FX_TYPE,filter>>4,0,4);
        unsigned index=filter&15;
        int hz=amb_frequency_hz(index,bank);
        int moved=amb_routed(k,ROUTE_FX_FREQ,hz,80,16000);
        if(moved!=hz){unsigned step=clamp((moved+50)/100,1,160)-1;bank=1+step/16;index=step%16;}
        filter=(mode<<4)|index;
        int gain=amb_routed(k,ROUTE_FX_GAIN,(int8_t)shape>>4,-6,6);
        shape=(unsigned)(gain&15)*16+amb_routed(k,ROUTE_FX_RES,shape&15,0,15);
        slope=amb_mod_slope(k,ROUTE_FX_SLOPE,slope,mode==4 || !(shape&15)?1:2);
    }
    unsigned setting=filter>=64?0x70u|(filter&15)|((shape&15)<<8)|(slope<<12):
        filter>=48?filter|(shape<<8):filter|((slope&3)<<6)|((shape&15)<<8)|((slope&4)<<10);
    return setting|(bank<<16);
}
static __attribute__((noinline)) void amb_mod_extra(unsigned k,const amb_layer_t *l)
{
    amb_bell_gain[k]=amb_routed(k,ROUTE_SYN_GAIN,amb_bell_gain[k],-6,6);
    amb_synth_slope[k]=amb_mod_slope(k,ROUTE_SYN_SLOPE,amb_synth_slope[k],l->base[P_FTYPE]==FT_BANDPASS?1:2);
    amb_trem_t *v=&amb_trem_audio[k];
    v->rate=amb_routed(k,ROUTE_TREM_RATE,v->rate,-64,63);
    v->depth=amb_routed(k,ROUTE_TREM_DEPTH,v->depth,0,100);
    v->shape=amb_routed(k,ROUTE_TREM_SHAPE,v->shape,0,3);
    v->phase=amb_routed(k,ROUTE_TREM_PHASE,v->phase,0,128);
}
static void amb_global_offset(unsigned id,int offset)
{
    if(offset)song.g[id]=clamp(amb.global[id]+offset,GP[id].min,GP[id].max);
}
/* Ride the shared fader, including dry sound and sends. Keep the unrouted
 * path in fast RAM small and the saved manual level untouched. */
static __attribute__((noinline)) void amb_volume_lfo(track_t *t,unsigned depth,int value)
{
    int phase=(32767-value)>>1;
    int amount=mulq15(phase,t->lfo_fade)*(int)depth/100;
    int level=t->p[P_LEVEL];
    t->p[P_LEVEL]=level-((level*amount+16384)>>15);
}
static unsigned amb_control_slot=4;
/* Only one control slot updates the master macros. Keep this occasional
 * pass in flash and reserve hot RAM for the per-layer audio path. */
static __attribute__((noinline)) void amb_prepare_master(void)
{
    unsigned i;
    for(i=0;i<G_COUNT;i++)song.g[i]=amb.global[i];
    song.g[G_CLOCK]=midi_clock.mode;
    song.g[G_BPM]=amb_tempo();
    for(i=0;i<4;i++){
        unsigned id=amb_master_macros[i];
        int target=(amb.global[id]-GP[id].min-amb.master_anchor[i])*256;
        int diff=target-ambr.master_offset[i];
        int increment=diff/(amb_control_slot==4?16:4);
        ambr.master_offset[i]+=increment?increment:diff;
    }
    int room=ambr.master_offset[0]/256,echo=ambr.master_offset[1]/256;
    int motion=ambr.master_offset[2]/256,heat=-ambr.master_offset[3]/256;
    amb_global_offset(G_DJF,heat*3/4);
    amb_global_offset(G_CLIP,heat/3);
    amb_global_offset(G_DCOLOR,-heat/2);
    amb_global_offset(G_WIDTH,room/3+motion/2);
    amb_global_offset(G_RMOD,motion/2);
    if(amb.global[G_RTYPE]!=3)amb_global_offset(G_RDAMP,heat/2);
    int delay_type=amb.global[G_DTYPE];
    for(unsigned k=0;k<4;k++)
        if(amb.layer[k].lfo_dest==ROUTE_DELAY_TYPE || amb_controls.second[k].dest==ROUTE_DELAY_TYPE)
            delay_type+=amb_routed(k,ROUTE_DELAY_TYPE,amb.global[G_DTYPE],0,6)-amb.global[G_DTYPE];
    song.g[G_DTYPE]=clamp(delay_type,0,6);
    if(echo)song.g[G_DFDBK]=clamp(amb.global[G_DFDBK]+echo/3,0,86);
}
static __attribute__((noinline)) void amb_apply_param_route(unsigned k,amb_layer_t *l,track_t *t,unsigned route,uint8_t *last)
{
    unsigned id=amb_route_param[route-ROUTE_PARAM];
    const param_desc_t *d=amb_param_desc(l,id);
    int upper=d->max;
    /* Preserve the span of SOURCE sweeps saved before the field bank. */
    if(id==P_E0 && l->engine==ENGI_AMB_SAMPLE && l->base[P_E0]<AMB_FIELD_SOURCE)
        upper=AMB_FIELD_SOURCE-1;
    int base=t->p[id],lower=d->min;
    if(id==P_LRATE && base>=AMB_RANDOM_BARS){
        lower=amb_rate_min(base);upper=amb_rate_max(base);
        base=amb_cycle_rate(base,t->lfo_rnd,k);
    }
    t->p[id]=amb_routed(k,route,base,lower,upper);
    if(id==P_LRATE && amb_bar_rate(l->base[id])){
        unsigned chosen=t->p[id];
        t->p[id]=AMB_RANDOM_BARS|(chosen<<7)|chosen;
    }
    *last=(uint8_t)(id+1);
}
/* Bipolar performance controls keep the patch at centre and reach both ends
 * even when its saved parameter is near an endpoint. */
static int amb_macro_span(int base,int offset,int top)
{
    if(offset>0)return base+((top-base)*(offset+1)>>6);
    return base-(base*(-offset)>>6);
}
#include "amb_journey_fx.h"
/* Engine-specific branches run at control rate. Keep them outside the
 * fast-RAM mixer so rarely used engines do not crowd its working set. */
static __attribute__((noinline)) void amb_engine_macros(const amb_layer_t *l,track_t *t,int tone,int movement,int warm,int bloom,int motion)
{
    if(l->engine==12)t->p[P_E2]=(int16_t)clamp(l->base[P_E2]-warm/2,-64,63);
    if(l->engine==11)t->p[P_E1]=(int16_t)clamp(l->base[P_E1]-warm,0,127);
    if(l->engine==ENGI_SINEFM)t->p[P_E1]=(int16_t)clamp(l->base[P_E1]-warm/2,0,127);
    if(l->engine==ENGI_AMB_A22){
        if(l->base[P_E0]<8){
            t->p[P_E4]=clamp(l->base[P_E4]+tone/2,0,100);       /* warmth */
            t->p[P_E3]=clamp(l->base[P_E3]+movement/2,0,100);   /* tremolo */
        }else{
            t->p[P_E3]=clamp(l->base[P_E3]-tone/2,0,100);       /* cutoff */
            t->p[P_E2]=clamp(l->base[P_E2]+movement/3,0,100);   /* oscillator colour */
        }
    }
    if(l->engine==2)t->p[P_E2]=(int16_t)clamp(l->base[P_E2]-warm,0,127);
    if(l->engine==7)t->p[P_E3]=(int16_t)clamp(l->base[P_E3]-warm/8,-8,8);
    if(l->role==0 || l->role==1)t->p[P_SUS]=(int16_t)amb_macro_span(clamp(l->base[P_SUS],40,127),bloom,127);
    if(l->engine==ENGI_SOFTPULSE && t->p[P_ROOT]!=l->base[P_ROOT])t->p[P_ROOT]=l->base[P_ROOT];
    if(l->engine==ENGI_SOFTPULSE)t->p[P_E2]=clamp(l->base[P_E2]-warm,0,127);
    if(l->role==4) t->p[P_E4]=(int16_t)amb_macro_span(clamp(l->base[P_E4],0,108),bloom,127);
    if(l->role==6) {
        t->p[P_E7]=clamp(l->base[P_E7]-warm/3,0,127);
        t->p[P_ATK]=l->base[P_ATK];
        if(l->base[P_E1]==3){t->p[P_ATK]=0;t->p[P_REL]=45;}
        t->p[P_E2]=(int16_t)clamp(l->base[P_E2]+warm/4,-24,24);
        t->p[P_E6]=(int16_t)clamp(l->base[P_E6]+motion/2,0,100);
        t->p[P_APDEP]=(int16_t)amb_macro_span(clamp(l->base[P_APDEP],0,64),bloom,127);
    }
}
static __attribute__((noinline)) void amb_restore_macro_bases(track_t *t,const amb_layer_t *l)
{
    t->p[P_PAN]=l->base[P_PAN];
    t->p[P_DLY]=l->base[P_DLY];t->p[P_CHOR]=l->base[P_CHOR];
    t->p[P_E1]=l->base[P_E1];t->p[P_E2]=l->base[P_E2];t->p[P_E3]=l->base[P_E3];
    t->p[P_E4]=l->base[P_E4];t->p[P_E6]=l->base[P_E6];t->p[P_APDEP]=l->base[P_APDEP];
}
static __attribute__((noinline)) void amb_prepare(void)
{
    unsigned k,i; int32_t desired;
    if(ambr.loading)return;
    if(ambr.piece_transition && !amb_piece_waiting())ambr.piece_transition=0;
    if(!ambr.piece_transition && (amb_control_slot==4 || !amb_control_slot))amb_prepare_master();
    for(k=0;k<4;k++) {
        amb_layer_t *l=&amb.layer[k]; track_t *t=&trk[k]; int warm,motion,bloom,space;
        if(ambr.overlap[k] && ambr.handoff[k] && ambr.tail_left[k] && amb_move_release(k))amb_apply_patch(k);
        if(ambr.handoff[k]){if(ambr.tail_left[k] || amb_track_active(k) || (ambr.piece_transition && amb_piece_waiting()))continue;amb_apply_patch(k);}
        /* The four performance-control updates are interleaved across audio
         * blocks. Edits and engine changes still reach the very next block. */
        const amb_lfo_settings_t *other=&amb_controls.second[k];
        int stagger=(!other->depth || other->dest<2) && amb_control_slot<4 && l->lfo_dest<2 && ambr.applied_revision[k]==amb_base_revision[k];
        if(stagger && k!=amb_control_slot)continue;
        amb_trem_audio[k]=amb_controls.trem[k];
        amb_bell_gain[k]=amb_controls.bell_gain[k];amb_synth_slope[k]=amb_slope(k,0);
        if((l->lfo_depth && (unsigned)(l->lfo_dest-ROUTE_SYN_GAIN)<=ROUTE_TREM_PHASE-ROUTE_SYN_GAIN) ||
           (other->depth && (unsigned)(other->dest-ROUTE_SYN_GAIN)<=ROUTE_TREM_PHASE-ROUTE_SYN_GAIN)){
            amb_mod_extra(k,l);
        }
        /* These arrays are naturally 16-bit aligned. The freestanding memcpy
         * copies bytes; doing this at control rate doubled the parameter-copy
         * work on pi32v2. Keep the saved/runtime separation with halfword IO. */
        if(amb_last_second[k]){unsigned id=amb_last_second[k]-1;t->p[id]=l->base[id];amb_last_second[k]=0;}
        if(ambr.last_routed_param[k]){
            unsigned last=ambr.last_routed_param[k]-1;
            t->p[last]=l->base[last];
            ambr.last_routed_param[k]=0;
        }
        if(ambr.applied_revision[k]!=amb_base_revision[k]) {
            for(i=0;i<P_COUNT;i++)t->p[i]=l->base[i];
            ambr.applied_revision[k]=amb_base_revision[k];
        }
        amb_restore_macro_bases(t,l);
        /* Most layers have no LFO routed to these control banks. Skip the
         * eight per-knob route lookups, without changing smoothing or rates. */
        int macro_route=(l->lfo_depth && (unsigned)(l->lfo_dest-ROUTE_MACRO)<4) ||
            (other->depth && (unsigned)(other->dest-ROUTE_MACRO)<4);
        for(i=0;i<4;i++) {
            int value=l->macro[i];
            int want=(macro_route?amb_routed(k,ROUTE_MACRO+i,value,0,127):value)*256;
            int diff=want-ambr.macro_smooth[k][i];
            int increment=diff/(stagger?8:32);
            ambr.macro_smooth[k][i]+=increment?increment:diff;
        }
        warm=ambr.macro_smooth[k][0]/256-64; motion=ambr.macro_smooth[k][1]/256-64;
        bloom=ambr.macro_smooth[k][2]/256-64; space=ambr.macro_smooth[k][3]/256-64;
        int heat=-ambr.master_offset[3]/256;
        int tone=(l->role==6?0:warm)+heat/2;
        int room=ambr.master_offset[0]/256, echo=ambr.master_offset[1]/256;
        int movement=motion+ambr.master_offset[2]/512;
        int grain_route=(l->lfo_depth && (unsigned)(l->lfo_dest-ROUTE_GRAIN)<4) ||
            (other->depth && (unsigned)(other->dest-ROUTE_GRAIN)<4);
        for(unsigned j=0;j<4;j++){
            int value=amb.grain[k][j];
            amb_grain_controls[k][j]=grain_route?amb_routed(k,ROUTE_GRAIN+j,value,j==2?-12:0,j==2?12:100):value;
        }
        int dust=l->role==5?bloom:l->role==6?motion:l->role==2?bloom/2:l->role<2?space/3:0;
        if(l->role==5 || l->role==6 || l->role==2){
            int master_motion=ambr.master_offset[2]/256;
            if(master_motion>0)dust+=master_motion/3;
        }
        if(dust>0){
            amb_grain_controls[k][0]=clamp(amb_grain_controls[k][0]+dust/2,0,100);
            amb_grain_controls[k][3]=clamp(amb_grain_controls[k][3]+dust/2,0,100);
        }
        t->eng_req=l->engine;
        t->p[P_LD_FLT]=t->p[P_LD_PIT]=t->p[P_LD_AMP]=0;
        int depth1=amb_expression_depth(k,0,l->lfo_depth);
        int depth2=amb_expression_depth(k,1,other->depth);
        if(l->lfo_dest==0)t->p[P_LD_FLT]=depth1/2;
        else if(l->lfo_dest==1)t->p[P_LD_PIT]=depth1/12;
        /* The channel mixer smooths these offsets. Leave mute, manual
         * playback, modulation, travel and saved levels untouched. */
        t->p[P_LEVEL]=song.playing && l->level && l->generated?clamp(l->level+dialogue_trim[k],1,127):l->level;
        t->p[P_MUTE]=l->base[P_MUTE] || (ambr.solo>=0 && (unsigned)ambr.solo!=k);
        t->p[P_FCUT]=(int16_t)clamp(l->base[P_FCUT]-tone,8,127);
        if(l->engine==0) t->p[P_E4]=(int16_t)clamp(l->base[P_E4]-tone,8,120);
        t->p[P_LD_FLT]=(int16_t)clamp(t->p[P_LD_FLT]+motion/2,-63,63);
        if(l->lfo_dest==2)t->p[P_PAN]=(int16_t)clamp(l->base[P_PAN]+(t->lfo_val*depth1)/65536,-64,63);
        if(other->depth && other->dest==2)t->p[P_PAN]=clamp(t->p[P_PAN]+amb_second[k].val*depth2/65536,-64,63);
        t->p[P_REL]=(int16_t)amb_macro_span(l->base[P_REL],bloom,127);
        t->p[P_REV]=(int16_t)amb_macro_span(clamp(l->base[P_REV],0,120),space,127);
        if(amb_uta(l) || amb_opera(l))t->p[P_E4]=clamp(l->base[P_E4]+warm,0,127);
        else if(l->engine==ENGI_VOICE)t->p[P_E0]=(int16_t)clamp(l->base[P_E0]+warm,0,127);
        if(l->role==5 && !amb_legacy_texture(l))t->p[P_E6]=(int16_t)clamp(l->base[P_E6]+bloom,0,l->engine==ENGI_AMB_SAMPLE?100:127);
        t->p[P_DLY]=(int16_t)amb_macro_span(clamp(l->base[P_DLY],0,104),space,104);
        t->p[P_CHOR]=(int16_t)clamp(l->base[P_CHOR]+motion/2,0,100);
        amb_engine_macros(l,t,tone,movement,warm,bloom,motion);
        t->p[P_VOICE]=(l->generated && l->mode==3 && l->role!=4 && l->role!=5)?V_POLY:l->base[P_VOICE];
        if(l->role==3 || l->role==7) t->p[P_GLIDE]=(int16_t)clamp(l->base[P_GLIDE]+bloom/2,0,127);
        /* At centre these additions are transparent. Increase body by driving
         * into a darker tone, and place distant layers deeper in both returns. */
        t->p[P_DIST]=clamp(l->base[P_DIST]+tone/3+(l->role==4?bloom/3:0),0,127);
        t->p[P_DTONE]=clamp(l->base[P_DTONE]-tone/2,-64,63);
        if(l->base[P_DTYPE]==DT_SOFT_KNEE){
            t->p[P_DIST]=l->base[P_DIST];
            t->p[P_DTONE]=l->base[P_DTONE];
        }
        t->p[P_APDEP]=clamp(t->p[P_APDEP]+movement/(l->role==3?5:3),0,127);
        t->p[P_REV]=clamp(t->p[P_REV]+room/2+(l->role==2?bloom/3:0),0,127);
        t->p[P_DLY]=clamp(t->p[P_DLY]+echo/2+(l->role==2?bloom/4:0),0,127);
        t->p[P_CHOR]=clamp(t->p[P_CHOR]+ambr.master_offset[2]/512+space/4,0,127);
        if(l->role!=6)t->p[P_ATK]=clamp(l->base[P_ATK]+tone/(l->role==3 || l->role==4?6:3),0,127);
        if(l->role<3)t->p[P_DEC]=clamp(l->base[P_DEC]+bloom/2,0,127);
        if(song.playing && l->generated) {
            int off=(int)(amb_hash(amb.policy.seed+ambr.step/64+k*31)%17)-8;
            if(amb_walk_value(0))ambr.evolve_smooth[k]+=(off*65536-ambr.evolve_smooth[k])/(stagger?512:2048);
            off=ambr.evolve_smooth[k]/65536;
            t->p[P_FCUT]=(int16_t)clamp(t->p[P_FCUT]+off*amb.evolve[1]/100,16,127);
            if(l->engine==0)t->p[P_E4]=(int16_t)clamp(t->p[P_E4]+off*amb.evolve[1]/100,0,127);
            t->p[P_REV]=(int16_t)clamp(t->p[P_REV]+off*amb.evolve[3]/100,0,112);
        }
        if(l->role==5 && (l->patch==25 || l->patch==27)){
            int phase=t->lfo_ph>>24;
            int distance=phase<128?phase:255-phase;
            if(l->patch==27){
                int near=clamp(104-distance,0,104);
                t->p[P_LEVEL]=l->level*near*near/10816;
                t->p[P_PAN]=clamp((phase<128?phase:phase-256)+l->base[P_PAN],-64,63);
                t->p[P_E2]=33+near/4+(phase>127?7:0);
            }else{
                t->p[P_LEVEL]=l->level*(18+(phase%64<10?92:phase%64<20?43:0))/110;
                t->p[P_E2]=53+distance/6;
            }
        }
        if(travel.ready && (through_seats[k].depth || through_seats[k].distance_q6))reprise_fader(k,t);
        if(journey_fx.layer[k].active)journey_fx_apply(k,t);
        if(l->lfo_dest==3 && l->lfo_depth)amb_volume_lfo(t,depth1,t->lfo_val);
        if(other->depth && other->dest==3)amb_volume_lfo(t,depth2,amb_second[k].val);
        if(amb_acid(l)){
            int accent=ambr.accent[k];
            t->p[P_E4]=clamp(l->base[P_E4]+warm+accent,0,127);
            t->p[P_E5]=clamp(l->base[P_E5]+motion*2,0,127);
            t->p[P_ED_FLT]=clamp(l->base[P_ED_FLT]+bloom+accent,0,63);
            t->p[P_DEC]=clamp(l->base[P_DEC]+space,1,127);
        }
        if(l->lfo_dest>=ROUTE_PARAM && l->lfo_dest<ROUTE_MACRO)
            amb_apply_param_route(k,l,t,l->lfo_dest,&ambr.last_routed_param[k]);
        if(other->depth && other->dest!=l->lfo_dest && other->dest>=ROUTE_PARAM && other->dest<ROUTE_MACRO)
            amb_apply_param_route(k,l,t,other->dest,&amb_last_second[k]);
        if(journey_fx.layer[k].active)journey_expression_apply(k,t);
#if defined(SYM_HOST) || defined(SYM_DEVICE)
        if(syncAdvance>=0)sym_colour(k,&t->p[P_LEVEL],&t->p[P_FCUT]);
#endif
    }
    desired=ambr.panic?0:amb_master_goal()*256;
    if(ambr.panic || !song.playing)ambr.master_steps=0;
    if(ambr.master_steps)ambr.master_smooth+=(desired-ambr.master_smooth)/ambr.master_steps--;
    else ambr.master_smooth+=(desired-ambr.master_smooth)/32;
    if(desired-ambr.master_smooth<32 && ambr.master_smooth-desired<32) ambr.master_smooth=desired;
    song.master_q12=master_of_pot((uint32_t)(ambr.master_smooth/256));
}
static void amb_control_tick(void)
{
    static unsigned next;
    amb_control_slot=next;next=(next+1)&3;
    if(!ambr.loading && (journey_fx.active || (amb_fx_enabled() && song.playing))){
        unsigned slot=journey_fx.clock++;
        if(!(slot&3))journey_fx_tick((slot>>2)&3);
    }
    amb_prepare();amb_control_slot=4;
}
/* Hold an exact common note. Different pitches use the engine's normal
 * note-on/release path; portamento is never imposed by the generator. */
static int amb_carry_note(unsigned k,unsigned note,unsigned duration)
{
    track_t *t=&trk[k];unsigned i;
    if(ambr.held_n[k]!=1 || ambr.held[k][0]!=note)return 0;
    for(i=0;i<NVOICE;i++)if(t->v[i].active && t->v[i].gate && t->v[i].note==note){ambr.off[k]=duration;return 1;}
    return 0;
}
/* Preserve exact common tones and release changed tones normally. Under a
 * full budget, keep the foundation rather than stealing it for an extra tone. */
static int amb_keep_pad(unsigned k,const uint8_t *notes,unsigned n,unsigned gate)
{
    track_t *t=&trk[k];uint8_t keep[4],present[2]={0,0};unsigned i,j,kept=0;
    for(i=0;i<ambr.held_n[k];i++){
        unsigned old=ambr.held[k][i],live=0,wanted=n;
        for(j=0;j<NVOICE;j++)if(t->v[j].active && t->v[j].gate && t->v[j].note==old){live=1;break;}
        for(j=0;j<n;j++)if(notes[j]==old){wanted=j;break;}
        if(live && wanted<n){keep[kept++]=(uint8_t)old;present[wanted]=1;}
        else trk_note_off(t,old);
    }
    ambr.held_n[k]=(uint8_t)kept;for(i=0;i<kept;i++)ambr.held[k][i]=keep[i];
    for(i=0;i<n;i++)if(!present[i]){
        if(ambr.held_n[k] && voice_budget_used(t)>=voice_cap())continue;
        amb_note(k,notes[i],i?55:65,gate);
    }
    ambr.off[k]=gate;return ambr.held_n[k]!=0;
}
static void amb_source_change(unsigned k,unsigned on)
{
    if(!on)journey.written&=~(1u<<k);
    manual_run[k].left=0;
    memset(&melody_pass[k],0,sizeof melody_pass[k]);
    amb.layer[k].generated=(uint8_t)!!on;
    ambr.grid_cue[k]=(amb_grid_cue_t){0};
    if(ambr.view==1 && ambr.edit_layer==k){ambr.bank=0;ambr.recording=0;}
}
static void amb_set_generated(unsigned k,unsigned on)
{
    if(amb.layer[k].generated==!!on)return;
    ambr.loading=1;
    amb_source_change(k,on);
    ambr.loading=0;
    amb_say(on?"AUTO RESUMED / MANUAL NOTES KEPT":"MANUAL PATTERN");
}
/* Project a free pedal into the selected note pool when FOLLOW is low. */
static unsigned amb_pool_nearest(unsigned note)
{
    unsigned pool=amb_pool();
    unsigned pc=(note+12-amb.key)%12;
    for(unsigned distance=0;distance<=6;distance++){
        if(pool&(1u<<((pc+distance)%12)))return note+distance;
        if(pool&(1u<<((pc+12-distance)%12)))return note-distance;
    }
    return note; /* the tonic is always enabled */
}
/* A two-bar contour at eighth-note speed. A phrase picks its reciting
 * degree, approach, neighbours and cadence from the piece seed. Using
 * absolute musical time keeps silent capture and playback in agreement. */
static unsigned amb_chant_note(unsigned layer,unsigned step)
{
    const amb_piece_t *score=amb_layer_score(layer);
    unsigned slot=step>>amb_routed(layer,ROUTE_SPEED,amb.layer[layer].speed,0,3),pos=slot%16;
    uint32_t shape=amb_hash(score->policy.seed+layer*97u+(slot/16)*0x9e3779b9u+
                            score->policy.active[1]*313u);
    unsigned recite=2+shape%3,opening=(shape>>8)%3,landing=(shape>>12)%2;
    unsigned degree=opening+pos;
    if(degree>recite)degree=recite;
    if(pos>=3 && pos<12 && ((shape>>(pos+4))&3u)==0)
        degree=(shape&(1u<<pos))?degree+1:degree-1;
    if(degree>landing+15-pos)degree=landing+15-pos;
    int scale[12];unsigned count=amb_scale(amb_pool(),scale),root=amb.chord%count;
    unsigned target=root+degree;
    int tonic=nearest(62,(amb.key+scale[root])%12,56,67);
    return (unsigned)(tonic+12*(int)(target/count)+scale[target%count]-scale[root]);
}
/* If rhythm and layer divisions run out of phase, a part can miss every
 * offered note. Keep on-grid hits literal. After a bar without a hit, one
 * off-grid cue may move to the next slot. Never fill a conductor rest
 * from a cue older than one local interval. */
static unsigned amb_align_cue(const amb_layer_t *l,unsigned k,unsigned step,unsigned mask,amb_grid_cue_t *cue)
{
    unsigned mode=amb_play_mode(k);
    unsigned speed=amb_routed(k,ROUTE_SPEED,l->speed,0,3);
    unsigned bit=1u<<k,stride=1u<<speed;
    if(l->role==5 || mode==4){*cue=(amb_grid_cue_t){0};return mask;}
    if(l->role==1 && mode!=3)stride*=8;
    if(l->role==0 && mode!=AMB_CHANT)stride*=2;
    if(step&(stride-1u)){
        if(mask&bit)cue->pending=1;
        return mask;
    }
    unsigned elapsed=cue->quiet_steps+stride;
    if(cue->pending && elapsed>=16)mask|=bit;
    cue->quiet_steps=(mask&bit)?0:(uint8_t)(elapsed>16?16:elapsed);
    cue->pending=0;
    return mask;
}
static unsigned amb_generated_notes(unsigned k,unsigned step,unsigned mask,uint8_t *notes,unsigned *gate)
{
    const amb_piece_t *score=amb_layer_score(k);
    amb_layer_t *l=&amb.layer[k];unsigned i,bar=step/16;int note=ambr.voicing[k];
    unsigned mode=amb_play_mode(k);
    unsigned speed=amb_routed(k,ROUTE_SPEED,l->speed,0,3);
    unsigned mutation=amb_routed(k,ROUTE_MUTATE,l->mutation,0,100);
    if(l->role==5 && !amb_legacy_texture(l)){
        if(step%(1u<<speed))return 0;
        if(mode!=0){
            if(!((mask>>k)&1))return 0;
            if(mode==1 && step%8)return 0;
            if(mode==3 && step%16>3)return 0;
            if(mode==4 && step%32)return 0;
        }
        notes[0]=60;*gate=mode==0?FS*60u:mode==2?FS*6u:FS;return 1;
    }
    if(!((mask>>k)&1) || step%(1u<<speed))return 0;
    if(mode==4 && (step%16 || bar%4==3))return 0;
    if(l->role==0 && mode==AMB_CHANT){
        notes[0]=(uint8_t)amb_chant_note(k,step);
        *gate=(FS*60u/amb_tempo())*(1u+l->macro[2]/32u);
        return 1;
    }
    if(l->role==0){
        static const uint8_t pair[6][2]={{0,2},{1,3},{0,3},{0,1},{2,3},{1,2}};
        unsigned turn=step/8,phrase=score->policy.active[1],sel;
        if(step%(2u<<speed))return 0;
        sel=amb_pad_pair(score->policy.seed+k*97u,phrase,turn);
        i=mode==0?turn%4:mode==1?3-turn%4:mode==3?pair[sel][0]:amb_hash(score->policy.seed+turn+phrase*31u)%4;
        notes[0]=(uint8_t)ambr.voicing[i];*gate=FS*(8u+l->macro[2]/4u);
        if(mode==3){
            int shift=((turn/24+phrase)%3==1 && phrase!=7)?12:0;
            notes[0]=(uint8_t)clamp((int)notes[0]+shift,42,89);
            notes[1]=(uint8_t)clamp(ambr.voicing[pair[sel][1]]+shift,42,89);return 2;
        }return 1;
    }
    if(mode==3){notes[0]=(uint8_t)ambr.voicing[k%4];notes[1]=(uint8_t)ambr.voicing[(k+2)%4];*gate=FS*6;return 2;}
    if(l->role==1){if(step%(8u<<speed))return 0;note=ambr.voicing[0];*gate=FS*(12u+l->macro[2]/3u);}
    else if(l->role==3){note=36+(ambr.voicing[0]%12);*gate=FS;}
    else if(l->role==2 || l->role==7){
        unsigned motif=score->policy.active[1]==6?step%128:step;
        if(mutation && amb_hash(score->policy.seed+step)%100<mutation)motif+=bar*13;
        i=mode==0?(step>>speed)%4:mode==1?3-(step>>speed)%4:amb_hash(score->policy.seed+motif/3+k)%4;
        note=ambr.voicing[i]+(l->role==7?5:12);if(l->role==7)note=amb_pool_nearest(note);*gate=l->role==7?FS/2:FS*2;
    }else *gate=FS*5;
    if((l->role==1 || l->role==3 || l->role==6) && mode<2){
        unsigned ix=(step/(l->role==1?(8u<<speed):(1u<<speed)))%4;
        if(mode==1)ix=3-ix;
        note=l->role==3?36+ambr.voicing[ix]%12:ambr.voicing[ix];
    }
    if(score->layer[2].reserved==AMB_PIANO_PHRASING && l->role==2){
        // The piano's upper voice makes a different small arc each phrase.
        unsigned phrase=(bar+2u*k)/4u,phase=(step/8u)%8u;
        uint32_t gesture=amb_hash(score->policy.seed+phrase*173u+k*29u);
        if(k==0 || k==3){
            if(phase==1 || phase==2)note+=((gesture>>4)&1u)?12:0;
            if(phase==6 && (gesture&3u)==1u)note-=12;
        }
    }
    if(amb_hash(score->policy.seed+k*37+step/64)%100>=amb_routed(k,ROUTE_FOLLOW,l->follow,0,100))note=(int)amb_pool_nearest(48+k*5);
    notes[0]=(uint8_t)clamp(note,24,96);return 1;
}
static void amb_participation(amb_participation_t *part,unsigned step)
{
    unsigned k;for(k=0;k<4;k++)part[k]=(amb_participation_t){amb.layer[k].generated && !amb.layer[k].base[P_MUTE] && (ambr.solo<0 || (unsigned)ambr.solo==k),(uint8_t)clamp(amb_routed(k,ROUTE_DENSITY,amb.layer[k].density,0,100)+
        ((travel.guarded_layers&(1u<<k))?0:travel.aim.density)+
        ((amb.layer[k].role==4)?(ambr.macro_smooth[k][1]/256-64)/2:
         (amb.layer[k].role==0 || amb.layer[k].role==1)?(ambr.macro_smooth[k][2]/256-64)/2:0)+
        ((int)amb_triangle(amb_walk_value(0)?step/16:amb_paused_rhythm_bar,32)-50)*amb.evolve[2]/500,0,100)};
}
#include "amb_arp.h"
static void amb_capture_generated(unsigned k)
{
    const amb_piece_t *score=amb_layer_score(k);
    amb_layer_t *l=&amb.layer[k];unsigned i,n=0;
    if(l->generated && amb_play_mode(k)==AMB_ARP){
        if(amb_mono_role(l))l->drums[3]=0; /* Each captured onset was retriggered. */
        /* Keep rests, including an empty Held or Latch source. */
        if(ambr.recent_valid[k])memcpy(l->notes,ambr.recent[k],16);
        else memset(l->notes,0,16);
        memcpy(l->velocity,ambr.recent_vel[k],16);
        return;
    }
    for(i=0;i<16;i++)n+=ambr.recent[k][i]!=0;
    if(amb_mono_role(l) && ambr.recent_valid[k])l->drums[3]=amb_acid_phrase(score,l)?ambr.recent_slide[k]:0;
    if(ambr.recent_valid[k] && (n || score->policy.active[0]==8)){memcpy(l->notes,ambr.recent[k],16);memcpy(l->velocity,ambr.recent_vel[k],16);}
    else if(score->policy.active[0]==8 && l->role!=5){
        memset(l->notes,0,sizeof l->notes);
    }else {
        amb_participation_t parts[4];amb_grid_cue_t cue={0};
        unsigned stride=1u<<amb_routed(k,ROUTE_SPEED,l->speed,0,3),period=16*stride,base=ambr.step-ambr.step%period;
        for(unsigned offset=0;offset<period;offset++){
            unsigned step=base+offset,gate=FS;
            uint8_t notes[2];amb_participation(parts,step);
            unsigned mask=amb_align_cue(l,k,step,amb_policy_events(&score->policy,step,parts),&cue);
            if(offset%stride)continue;
            unsigned slot=offset/stride;
            l->notes[slot]=amb_generated_notes(k,step,mask,notes,&gate)?notes[0]:0;
            l->velocity[slot]=65;
        }
    }
    /* A very sparse phrase can contain no event in this window. Seed its
     * current actual voicing rather than opening an empty recording. */
    for(i=n=0;i<16;i++)n+=l->notes[i]!=0;
    if(!n && (score->policy.active[0]!=8 || !ambr.recent_valid[k])){l->notes[0]=(uint8_t)(ambr.voicing[k]+(l->role==2?12:0));l->velocity[0]=70;}
}
/* Score each opportunity without advancing any generator or audio RNG.
 * A lower setting keeps a subset of the same attacks. */
static int amb_keep_onset(unsigned layer,uint32_t position)
{
    unsigned thinning=amb_controls.thinning;
    /* Thin the backing pulse before the next build. Share the attack
     * filter with both score views. Keep sustained foundations intact. */
    if(travel.ready && !travel.paused && !recall_bar && journey.energy<=-2 &&
       amb_change()==3 && amb_walk_value(0) && amb.layer[layer].generated &&
       through_seats[layer].depth>=40 && ambr.solo<0){
        unsigned role=amb.layer[layer].role;
        unsigned grid=journey.energy==-2?1u:3u;
        if((role==2 || role==3 || role==4 || role==7) && (position&grid))return 0;
    }
    unsigned keep=amb_routed(layer,ROUTE_HOME_DENSITY,100-amb_controls.layer_thinning[layer],0,100);
    if(keep<100)thinning=100-(100-thinning)*keep/100;
    return !thinning || (thinning<100 && amb_hash(amb_layer_score(layer)->policy.seed+position+layer*0x9e3779b9u)%100u>=thinning);
}
#include "amb_phrase_memory.h"
#include "amb_dialogue.h"
#include "amb_garden.h"
static void amb_acid_step(unsigned k,unsigned note,unsigned velocity,unsigned speed,int slide)
{
    unsigned gate=FS*60u*(1u<<speed)/(4u*amb_tempo())+CTL;
    track_t *t=&trk[k];
    ambr.accent[k]=velocity>=96?18:0;
    if(slide && ambr.held_n[k] && ambr.held[k][0]!=note){
        unsigned old=ambr.held[k][0];
        t->p[P_VOICE]=V_LEGATO;amb_strike(k,note,velocity);trk_note_off(t,old);
        ambr.held[k][0]=note;ambr.off[k]=gate;
    }else{amb_release(k);amb_note(k,note,velocity,gate);}
}
static int amb_melody_editor(void)
{
    return ambr.view==1 && ambr.page==4 && ambr.bank && amb_melody_layer(&amb.layer[ambr.edit_layer]);
}
static const char *const melody_modes[]={"Off","New ending","Answer","Drift","Arp"};
static unsigned amb_melody_mode(unsigned k)
{return amb_controls.manual_arp[k].enabled?4:(amb_controls.melody[k]&3);}
static int amb_manual_arp_page(void)
{return ambr.bank==1 && amb_controls.manual_arp[ambr.edit_layer].enabled;}
static unsigned amb_source_mode(unsigned k)
{return amb_controls.manual_arp[k].enabled==1?0:(amb_controls.melody[k]&3);}
/* Sample only at sung line boundaries. The saved line and the pending
 * lyric editor state remain independent of the live modulation. */
static int amb_line_hold(unsigned k)
{
    return k<4?amb_routed(k,ROUTE_HOLD,uta_hold[k],0,1):uta_hold[k];
}
static int amb_slide(unsigned k,unsigned slot)
{
    const amb_layer_t *l=&amb.layer[k];
    return amb_mono_role(l) && amb_routed(k,ROUTE_SLIDE,(l->drums[3]>>slot)&1,0,1);
}
static unsigned amb_melody_note(unsigned k,unsigned slot)
{
    unsigned note=amb.layer[k].notes[slot];
    return note?clamp((int)note+melody_pass[k].offset[slot],1,127):0;
}
#include "amb_manual_arp.h"
/* Work only on a loop boundary. Offsets never overwrite the step editor. */
static void amb_melody_advance(unsigned k)
{
    struct amb_melody_pass *pass=&melody_pass[k];
    unsigned setting=amb_controls.melody[k],mode=amb_routed(k,ROUTE_MELODY_MODE,amb_melody_mode(k),0,4);
    unsigned interval=2u<<((setting>>2)&3),loop=++pass->loop;
    if(mode==4)mode=setting&3;
    if(mode!=AMB_MELODY_DRIFT)memset(pass->offset,0,sizeof pass->offset);
    if(loop%interval)return;
    uint8_t used[16];unsigned count=0;
    for(unsigned i=0;i<16;i++)if(amb.layer[k].notes[i])used[count++]=i;
    if(!count)return;
    unsigned event=loop/interval;
    unsigned amount=clamp(1+(setting>>4),1,count);
    unsigned first=count-amount;
    if(mode==2){first=count>1;amount=count-first;}
    if(mode==AMB_MELODY_DRIFT)first=amb_hash(amb.policy.seed+event+53*k)%count;
    for(unsigned n=0;n<amount;n++){
        unsigned j=(first+n)%count,slot=used[j],base=amb.layer[k].notes[slot];
        int note=amb_melody_note(k,slot),dir=(event+j)%2?1:-1;
        if(note>=(int)base+5)dir=-1;
        if(note<=(int)base-5)dir=1;
        if(note<13)dir=1;
        if(note>115)dir=-1;
        do {note+=dir;} while(note>1 && note<127 && !(amb_pool()&(1u<<((note+120-amb.key)%12))));
        pass->offset[slot]=(int8_t)(clamp(note,1,127)-(int)base);
    }
}
#include "amb_counterpoint.h"
#ifdef SYM_DEVICE
#include "sym_phrase.h"
#endif
#include "amb_coherence_play.h"
static void amb_layer_step(unsigned k,unsigned step,unsigned mask)
{
#ifdef SYM_DEVICE
    if(duet.seat==k+1 && duet_voice(k,step))return;
#endif
    const amb_piece_t *score=amb_layer_score(k);
    amb_layer_t *l=&amb.layer[k];unsigned i,tick=step%16,bar=step/16,gate=FS/2,n;uint8_t notes[2];
    unsigned speed=amb_routed(k,ROUTE_SPEED,l->speed,0,3);
    unsigned fill=amb_routed(k,ROUTE_FILL,l->fill,0,100);
    unsigned mutation=amb_routed(k,ROUTE_MUTATE,l->mutation,0,100);
    if((ensemble_stop_mask & (1u<<k)) || ambr.handoff[k] || trk[k].engine!=l->engine || l->base[P_MUTE] || (ambr.solo>=0 && (unsigned)ambr.solo!=k)){
        ambr.grid_cue[k]=(amb_grid_cue_t){0};return;
    }
    if(!amb_recall_allows(k,step)){
        manual_run[k].left=0;
        if(!l->generated && (l->role==5 || amb_mono_role(l)))amb_release(k);
        return;
    }
    if(amb_reply_step(k,step) || amb_orchestra_step(k,step))return;
    if(reprise_answer(k,step) || coh_step(k,step))return;
    if(cp.length && l->generated && (score->policy.active[1]==AMB_COUNTERPOINT ||
       (journey.depart && travel.ready && !recall_bar && step-journey.depart<(3u-cp.seat[k])*16u)) &&
       amb_play_mode(k)!=AMB_ARP && cp_line(k)){
        cp_emit(k,step,speed,mask);return;
    }
    if(l->generated && amb_play_mode(k)==AMB_ARP){
        const amb_arp_t *a=&amb_controls.arp[k];
        unsigned timing=amb_arp_switch(k,ROUTE_ARP_TIMING,a->layer_time);
        unsigned stride=timing?1:1u<<speed;
        if(step%stride)return;
        unsigned slot=(step/stride)&15;
        ambr.playhead_valid[k]=ambr.recent_valid[k]=1;ambr.playhead[k]=slot;
        unsigned note=0;
        if((!timing || (mask&(1u<<k))) && amb_keep_onset(k,step)){
            uint8_t pitches[24];unsigned count=amb_arp_pitches(k,pitches,1);
            if(count){
                unsigned order=amb_routed(k,ROUTE_ARP_ORDER,a->order,0,ARP_ORDERS-1);
                unsigned pos=melody_pass[k].arp.position;
                unsigned period=amb_arp_period(order,count);
                note=pitches[amb_arp_index(order,pos,count,score->policy.seed+step*13u+k)];
                melody_pass[k].arp.position=(uint8_t)((pos+1)%period);
                unsigned interval=amb_unit()*stride;
                unsigned percent=amb_routed(k,ROUTE_ARP_GATE,amb_arp_gate(a),10,100);
                amb_release(k);amb_note(k,note,76,interval*percent/100);
            }
        }
        ambr.recent[k][slot]=note;ambr.recent_vel[k][slot]=76;
        return;
    }
    if(!(step%(1u<<speed))){ambr.playhead[k]=(uint8_t)((step>>speed)%16);ambr.playhead_valid[k]=1;}
    /* Night Wire leaves the tape and bell tails exposed, then brings the
     * pulse back. Each 32-bar pass draws a different length for the break. */
    if(l->generated && score->layer[2].reserved==AMB_BERLIN_PHRASING && score->policy.active[1]==AMB_LOCKED){
        unsigned bar_in_pass=bar%32;
        unsigned return_bar=20+amb_hash(score->policy.seed+bar/32)%4;
        if(k==0 && l->role==3 && bar_in_pass>=16 && bar_in_pass<return_bar)return;
        if(k==1 && l->role==0 && bar_in_pass>=14 && bar_in_pass<18)return;
    }
    if(l->generated && score->policy.active[0]==8 && l->role!=5 && !amb_acid_phrase(score,l)){garden_step(k,step);return;}
    if(l->role==4){
        ambr.playhead[k]=(uint8_t)(step%16);ambr.playhead_valid[k]=1;
        static const uint8_t drum[4]={36,38,42,50};
        if(!amb_keep_onset(k,step))return;
        if(!l->generated){for(i=0;i<4;i++)if(amb_routed(k,ROUTE_HIT+i,(l->drums[i]>>tick)&1u,0,1))amb_strike(k,drum[i],64+i*4);}
        else if((mask>>k)&1){unsigned lane=amb_hash(score->policy.seed+step+k*53+bar*mutation)%4;amb_strike(k,amb_remember(k,drum[lane],1),score->policy.active[1]>=AMB_LOCKED?37+amb_hash(score->policy.seed+step+k)%47:52+amb_hash(step)%24);
            if(fill && tick==15 && bar%4==3)amb_strike(k,42,45+fill/4);}
        return;
    }
    if(!l->generated){
        if(step%(1u<<speed))return;
        unsigned slot=(step>>speed)%16;
        unsigned note=l->notes[slot];
        unsigned mode=amb_melody_layer(l)?amb_routed(k,ROUTE_MELODY_MODE,amb_melody_mode(k),0,4):0;
        manual_run[k].left=0;
        /* Process the source even if the downbeat is a rest. */
        if(!slot && mode && (mode!=4 || amb_controls.manual_arp[k].enabled==2))amb_melody_advance(k);
        if(mode==4 && note){
            if(!amb_keep_onset(k,step))return;
            amb_manual_arp_onset(k,step>>speed,speed);
            return;
        }
        if(mode && mode<4)note=amb_melody_note(k,slot);
        if(note)note=amb_routed(k,ROUTE_NOTE,note,1,127);
        int slide=amb_slide(k,slot),articulated=slide || amb_acid(l) || (amb_mono_role(l) && l->drums[3]);
        if(!note || !amb_keep_onset(k,step)){if(l->role==5 || articulated)amb_release(k);return;}
        if(l->role<2 || l->role==5){
            gate=FS*(l->role==0?8u+l->macro[2]/4u:12u+l->macro[2]/3u);
            if(amb_carry_note(k,note,gate))return;
        }
        unsigned velocity=amb_routed(k,ROUTE_VEL,l->velocity[slot],1,127);
        if(articulated)amb_acid_step(k,note,velocity,speed,slide);
        else{amb_release(k);amb_note(k,note,velocity,gate);}return;
    }
    mask=amb_align_cue(l,k,step,mask,&ambr.grid_cue[k]);
    if(amb_acid_phrase(score,l)){
        if(step% (1u<<speed))return;
        unsigned pulse=step>>speed,slot=pulse%16,bit=1u<<slot;
        /* A conductor cue starts a short answer. Revisit the same cell for
         * four cycles, with a fresh turn at the end of each cycle. */
        unsigned seed=score->policy.seed+k*97u+159u+pulse/64u;
        unsigned shape=amb_hash(seed+slot+(slot>=12?pulse/16u:0));
        unsigned mode=amb_play_mode(k);
        if(!ambr.recent_valid[k]){ambr.acid_window[k]=0;ambr.recent_slide[k]=0;}
        if(!slot)ambr.acid_window[k]=0;
        if(mask&(1u<<k))ambr.acid_window[k]=mode==4?!(step%16 || bar%4==3):4;
        unsigned note=0,velocity=0,slide=0;
        if(ambr.acid_window[k]){
            ambr.acid_window[k]--;
            unsigned density=amb_routed(k,ROUTE_DENSITY,l->density,0,100);
            if(density && (!(slot%4) || shape%100<35+density/2)){
                static const uint8_t degrees[]={0,3,5,7,7,10,12,0};
                unsigned root=(l->role==3?48:60)+ambr.voicing[0]%12;
                note=amb_pool_nearest(root+(slot%4?degrees[(shape>>8)&7]:0));
                velocity=(!(slot%4) || (shape&15)==3)?107:72;
                slide=(slot%4 && (shape>>12)%3==0 && ambr.held_n[k] && ambr.held[k][0]!=note);
            }
        }
        int play=note && amb_keep_onset(k,step);
        if(play && score->policy.active[1]>=AMB_LOCKED){
            note=amb_remember(k,note,0);
            velocity=velocity-14+amb_hash(score->policy.seed+step*13+k)%25;
        }
        ambr.recent_slide[k]=(ambr.recent_slide[k]&~bit)|(slide?bit:0);
        ambr.recent[k][slot]=note;ambr.recent_vel[k][slot]=velocity;ambr.recent_valid[k]=1;
        if(play)amb_acid_step(k,note,velocity,speed,slide);
        else amb_release(k);
        return;
    }
    n=amb_generated_notes(k,step,mask,notes,&gate);
    if(score->policy.active[1]>=AMB_LOCKED && n==1 && l->role==2 && amb_keep_onset(k,step))notes[0]=amb_remember(k,notes[0],0);
    if(!(step% (1u<<speed))){i=(step>>speed)%16;ambr.recent[k][i]=n?notes[0]:0;ambr.recent_vel[k][i]=65;ambr.recent_valid[k]=1;}
    if(!n || !amb_keep_onset(k,step))return;
    if(n==1 && (l->role==0 || l->role==1 || l->role==5) && amb_carry_note(k,notes[0],gate))return;
    /* A polyphonic AMBO drone can play dyads too. Keep a common tone
     * sounding when only its partner changes. */
    if((l->role==0 || (l->role==1 && trk[k].engine==ENGI_AMBO && n==2 && trk_vmode(&trk[k])==V_POLY))
        && amb_keep_pad(k,notes,n,gate))return;
    unsigned velocity=score->policy.active[1]>=AMB_LOCKED?53+amb_hash(score->policy.seed+step*13+k)%27:65;
    if(score->layer[2].reserved==AMB_PIANO_PHRASING && l->role==2){
        unsigned touch=amb_hash(score->policy.seed+step*59u+k*71u);
        velocity=54u+touch%20u+(step%16u==0?8u:0u);
    }
    amb_release(k);for(i=0;i<n;i++)amb_note(k,notes[i],i?55:velocity,gate);
}
static int amb_octave_delta(unsigned target)
{
    return (int8_t)(ambr.octave_taps[target]-ambr.octave_seen[target]);
}
static void amb_octave_boundary(void)
{
    int change[5];
    for(unsigned i=0;i<5;i++){
        uint8_t taps=ambr.octave_taps[i];
        change[i]=(int8_t)(taps-ambr.octave_seen[i]);
        ambr.octave_seen[i]=taps;
    }
    for(unsigned k=0;k<4;k++)amb_bar_octave[k]=clamp(amb_bar_octave[k]+change[0]+change[k+1],-3,3);
}
static void amb_queue_octave(int direction)
{
    unsigned target=ambr.view==1?ambr.edit_layer+1:ambr.target;
    if(amb_octave_delta(target)*direction<3)ambr.octave_taps[target]+=direction;
    ambr.dirty=1;
}
static void amb_copy_layer_controls(unsigned k,const amb_song_controls_t *c)
{
    unsigned bit=1u<<k;
    amb_controls.arp[k]=c->arp[k];
    amb_controls.reply[k]=c->reply[k];
    amb_controls.manual_arp[k]=c->manual_arp[k];manual_run[k].left=0;
    amb_controls.melody[k]=c->melody[k];
    memset(&melody_pass[k],0,sizeof melody_pass[k]);
    memset(&expression[k],0,sizeof expression[k]);
    amb_controls.trem[k]=c->trem[k];amb_controls.second[k]=c->second[k];
    amb_controls.sound_preset[k]=c->sound_preset[k];
    amb_controls.fx_shape[k]=c->fx_shape[k];amb_controls.filter[k]=c->filter[k];
    amb_controls.bell_gain[k]=c->bell_gain[k];
    amb_set_frequency_bank(k,(c->freq_bank[k>>1]>>((k&1)*4))&15);
    for(unsigned fx=0;fx<2;fx++){
        unsigned slope=c->slope18&(bit<<(fx*4))?5:(c->slope[fx]>>(2*k))&3;
        amb_set_slope(k,fx,slope);
    }
    amb_controls.eq_isolator=(amb_controls.eq_isolator&~bit)|(c->eq_isolator&bit);
}

/* Shared scale, phrasing, locks and solo are encoded inside the layer records. */
static void amb_copy_layer(unsigned k,const amb_layer_t *layer,const int8_t *eq,const int8_t *grain)
{
    unsigned reserved=amb.layer[k].reserved,solo=amb.layer[k].solo_plus1;
    amb.layer[k]=*layer;
    memcpy(amb.grain[k],grain,4);
    memcpy(amb.layer_eq[k],eq,4);
    amb.layer[k].reserved=reserved;
    amb.layer[k].solo_plus1=solo;
}

/* Change one seat, including its saved inserts. The shared mix moves separately on the transport. */
static void amb_recall_layer(void)
{
    const amb_song_controls_t *c=amb_recall_controls();
    unsigned best=4;
    for(unsigned k=0;k<4;k++){
        if(recall_mask&(1u<<k))continue;
        if(best==4)best=k;
        unsigned role=amb.layer[k].role;
        if(role!=0 && role!=1 && role!=3){best=k;break;}
    }
    if(recall_layers==RECALL_THIN_BUILD){
        static const uint8_t order[]={3,1,0,2};
        best=order[recall_bar/(recall_bars/4u)];
    }
    unsigned k=best,bit=1u<<k;
    amb_sound_change(k);
    if(uta_edit==k+1)uta_edit=0;
    memcpy(uta_live[k],uta_pending[k],UTA_CAP);
    amb_copy_layer(k,&amb_pending.layer[k],amb_pending.layer_eq[k],amb_pending.grain[k]);
    amb_copy_layer_controls(k,c);
    memset(&amb_second[k],0,sizeof amb_second[k]);
    amb_controls.layer_thinning[k]=c->layer_thinning[k];
    amb_controls.octave[k]=amb_bar_octave[k]=c->octave[k];
    if(amb_load_take)take_incoming_layers|=bit;
    ambr.recent_valid[k]=ambr.playhead_valid[k]=0;
    if(!ambr.handoff[k])amb_apply_patch(k);
    recall_mask|=bit;
}

/* Snapshot only the continuous controls. Discrete FX and harmony change
 * near the middle, while the last bar already plays the destination mix. */
static int amb_recall_blend(int from,int to,unsigned step,unsigned length)
{
    return from+((to-from)*(int)step)/(int)length;
}
static void amb_recall_mix(unsigned step)
{
    unsigned length=(recall_bars-1u)*16u;
    if(step>length)return;
    if(!step){
        if(ambr.master_steps){
            amb.master=ambr.master_smooth/256;
            ambr.master_steps=0;
        }
        recall_mix.master=amb.master;
        memcpy(recall_mix.anchor,amb.master_anchor,4);
        memcpy(recall_mix.eq,amb.eq,4);
        for(unsigned i=0;i<NELEM(recall_mix_ids);i++)recall_mix.global[i]=amb.global[recall_mix_ids[i]];
    }
    if(step==length/2){
        memcpy(amb.global,amb_pending.global,sizeof amb.global);
        amb.key=amb_pending.key;amb.scale=amb_pending.scale;amb.chord=amb_pending.chord;
        for(unsigned i=0;i<4;i++)amb.layer[i].reserved=amb_pending.layer[i].reserved;
        amb_revoice();
        ambr.solo=(int8_t)amb_pending.layer[0].solo_plus1-1;
    }
    for(unsigned i=0;i<NELEM(recall_mix_ids);i++){
        unsigned id=recall_mix_ids[i];
        amb.global[id]=amb_recall_blend(recall_mix.global[i],amb_pending.global[id],step,length);
    }
    amb.master=amb_recall_blend(recall_mix.master,amb_pending.master,step,length);
    for(unsigned i=0;i<4;i++){
        amb.master_anchor[i]=amb_recall_blend(recall_mix.anchor[i],amb_pending.master_anchor[i],step,length);
        amb.eq[i]=amb_recall_blend(recall_mix.eq[i],amb_pending.eq[i],step,length);
    }
}

static void amb_recall_downbeat(void)
{
    if(!recall_bars || recall_bar==recall_bars){
        amb_install(&amb_pending);amb_pending_ready=0;
        amb_say("PRESET RECALLED ON BAR");return;
    }
    if(!recall_bar){
        if(amb_load_take)amb_stage_take();
    }
    if(!(recall_bar%(recall_bars/4)))amb_recall_layer();
    unsigned old_score=recall_score_mask;
    recall_score_mask=recall_layers==RECALL_BY_LAYER?recall_mask:
        (recall_bar>=recall_bars/2u?15u:0u);
    for(unsigned k=0;k<4;k++)if((old_score^recall_score_mask)&(1u<<k)){
        garden_cancel(k);
        amb_memory[k].style=ambr.recent_valid[k]=0;
        ambr.grid_cue[k]=(amb_grid_cue_t){0};
    }
    recall_bar++;
}

static void amb_step(void)
{
    amb_participation_t part[4]; uint8_t mask; unsigned k,bar=ambr.step/16;
    /* Finish the old phrase before moving the arrangement. Do this before
     * the old Travel clock gets a chance to swap an instrument. */
    if(!(ambr.step%64) && !amb_pending_ready && !recall_bar && ambr.generate_queued==AMB_CP_TAKE)
        amb_commit_generate();
    int exploring=travel.aim.left && !amb_pending_ready && !recall_bar;
    if(exploring)explore_step(0);
    else if(!travel.aim.exact && travel.aim.density)
        travel.aim.density+=clamp(-travel.aim.density,-2,2);
    if(!amb_pending_ready && travel.ready && !travel.paused && !travel.jump)amb_landscape_colour(0);
    if(ambr.step%16==0) {
        amb_octave_boundary();
        if(amb_pending_ready)amb_recall_downbeat();
        else if(ambr.chord_q!=255) { amb.chord=ambr.chord_q;ambr.chord_q=255;amb_revoice(); }
        else if((!travel.ready || travel.paused || !amb_landscape_bar()) && !exploring && amb_walk_value(0) && amb.policy.active[0]!=8 && bar && AMB_AUTO[amb.auto_index] && bar%AMB_AUTO[amb.auto_index]==0 && amb_hash(amb.policy.seed+bar)%100u<amb.evolve[0]) {
            int scale[12];unsigned count=(unsigned)amb_scale(amb_pool(),scale);
            amb.chord=(uint8_t)amb_walk_next(&ambr.harmony_walk,amb.policy.seed,amb.chord,count);amb_revoice();
        }
    }
    if(recall_bar)amb_recall_mix((recall_bar-1u)*16u+(ambr.step&15u));
    if(!recall_bar && !(ambr.step%16u)){amb_ensemble_downbeat();amb_commit_evolution();}
    if(!recall_bar && !(ambr.step%64u) && ambr.generate_queued!=AMB_CP_TAKE)amb_commit_generate();
    /* A generator change schedules future notes on the same instruments.
     * Keep sounding voices, gates and effect tails on their normal clocks. */
    amb_policy_boundary(&amb.policy,ambr.step);
    cp_tick(ambr.step);
    amb_played[ambr.step%192]=0;
    memset((void *)movement_hits[ambr.step&31],0,sizeof movement_hits[0]);
    amb_dialogue_flush(ambr.step);
    if(!(ambr.step&7u) && !recall_bar && travel.ready)reprise_mix();
    amb_orchestra_seats(ambr.step);
    if(amb.policy.active[0]==8){if(amb_walk_value(0) && !recall_bar)garden_harmony(ambr.step); }
    else garden_drift.limit=0;
#ifdef SYM_DEVICE
    if(!(ambr.step&15))duet_bar();
#endif
    if(!(ambr.step&15))coh_bar(ambr.step>>4);
    amb_participation(part,ambr.step);
    mask=amb_policy_events(&amb.policy,ambr.step,part);
    if(recall_score_mask){
        unsigned incoming=amb_policy_events(&amb_pending.policy,ambr.step,part);
        mask=(mask&~recall_score_mask)|(incoming&recall_score_mask);
    }
    for(k=0;k<4;k++) {
        unsigned delay=(ambr.step&1u)?amb_grid()*amb_routed(k,ROUTE_SWING,amb.layer[k].swing,0,100)/200u:0;
        const amb_piece_t *score=amb_layer_score(k);
        if(amb.layer[k].generated && amb_play_mode(k)!=AMB_ARP && ((score->layer[2].reserved==AMB_PIANO_PHRASING && amb.layer[k].role==2) || score->policy.active[1]==AMB_MARKOV)){
            unsigned touch=amb_hash(score->policy.seed+ambr.step*151u+k*983u);
            unsigned late=(FS/1000u)*(3u+touch%22u);
            delay+=midi_clock.mode?late*MC_STEP/amb_unit():late;
        }
        if(delay) {ambr.due[k]=delay;ambr.due_step[k]=ambr.step;ambr.due_mask[k]=mask;}
        else amb_layer_step(k,ambr.step,mask);
    }
    for(k=0;k<4;k++)if(ambr.held_n[k])amb_played[ambr.step%192]|=16u<<k;
    ambr.step++;ambr.dirty=1;
}
static __attribute__((noinline)) void amb_clock(uint32_t n)
{
    unsigned k;
    if(ambr.loading)return;
    for(k=0;k<NTRK;k++)if(ambr.tail_left[k]){
        unsigned elapsed,p,q;
        ambr.tail_left[k]=ambr.tail_left[k]>n?ambr.tail_left[k]-n:0;
        if(!ambr.tail_total[k]){ambr.tail_gain[k]=0;continue;}
        elapsed=ambr.tail_total[k]-ambr.tail_left[k];
        /* Every nonzero tail length is rounded to CTL; cancel that factor
         * before dividing. Even 65535 ms fits the reduced numerator. */
        p=(elapsed<<(15-CTL_LOG2))/(ambr.tail_total[k]>>CTL_LOG2);q=(p*p)>>15;
        q=(q*(98304u-2u*p))>>15;ambr.tail_gain[k]=(int32_t)(32768u-q);
    }
    for(k=4;k<NTRK;k++)if(ambr.handoff[k] && !ambr.tail_left[k] && !amb_track_active(k)){
        ambr.handoff[k]=0;
        for(unsigned j=0;j<4;j++)if(ambr.fade_slot[j]==k)ambr.fade_slot[j]=0;
    }
    for(k=0;k<4;k++) if(ambr.off[k]) {
        if(ambr.off[k]<=n) amb_release(k); else ambr.off[k]-=n;
    }
    if(midi_clock.halt){
        for(k=0;k<4;k++){
            garden_cancel(k);amb_release(k);
            ambr.due[k]=manual_run[k].left=ambr.foundation_pending[k]=0;
        }
        midi_clock.halt=0;ambr.last_play=0;
    }
    for(k=0;k<4;k++)garden_advance(k,n);
    if(!song.playing) {
        /* Stop can share a USB packet with a downbeat. If it prevented
         * an attack, Continue must give that beat its next pulse. */
        if(midi_clock.restart)midi_clock.started=0;
        else if(midi_clock.boundaries){
            midi_clock.tick=5;midi_clock.fraction=MC_STEP-1;
        }
        midi_clock.boundaries=midi_clock.restart=0;
        if(recall_bar){amb_install(&amb_pending);amb_pending_ready=0;}
        amb_commit_generate();
        for(k=0;k<4;k++){ambr.due[k]=0;manual_run[k].left=0;}
        if(ambr.last_play){for(k=0;k<4;k++)amb_release(k);}
        ambr.last_play=0;return;
    }
    if(midi_clock.mode){
        ambr.last_play=ambr.step && !midi_clock.restart;
        midi_clock.restart=0;
    }
    if(!ambr.last_play){
        memset(amb_memory,0,sizeof amb_memory);
        for(k=0;k<4;k++){
            manual_run[k].left=0;
            if(amb_arp_active(&amb.layer[k]))melody_pass[k].arp.position=0;
            else memset(&melody_pass[k],0,sizeof melody_pass[k]);
        }
        amb_dialogue_clear();ambr.phase=ambr.step=0;ambr.last_play=1;memset(ambr.grid_cue,0,sizeof ambr.grid_cue);
        for(k=0;k<4;k++)ambr.foundation_pending[k]=(uint8_t)((amb.layer[k].role<2 || amb.layer[k].role==5) && amb.layer[k].generated);
        amb_step();
    }
    for(k=0;k<4;k++)if(ambr.foundation_pending[k] && !ambr.handoff[k] && trk[k].engine==amb.layer[k].engine){
        ambr.foundation_pending[k]=0;
        if((amb_layer_score(k)->policy.active[0]!=8 || amb.layer[k].role==5) && amb.layer[k].generated && amb_play_mode(k)!=AMB_ARP && !ambr.held_n[k])amb_layer_step(k,ambr.step-(ambr.step%((amb.layer[k].role==1?8u:2u)<<amb.layer[k].speed)),1u<<k);
    }
    if(midi_clock.mode)n=midi_clock.delta;
    for(k=0;k<4;k++)if(manual_run[k].left)amb_manual_arp_tick(k,n);
    for(k=0;k<4;k++)if(ambr.due[k]) {
        if(ambr.due[k]<=n) {ambr.due[k]=0;amb_layer_step(k,ambr.due_step[k],ambr.due_mask[k]);}
        else ambr.due[k]-=n;
    }
    if(midi_clock.mode){
        ambr.phase=amb_gate_frames(midi_clock.fraction);
        while(midi_clock.boundaries){midi_clock.boundaries--;amb_step();}
        /* Twelve bars cover the straight and triplet modulation cycles.
         * Reconstruct from pulse position so rounded frames never add up. */
        ms_clock=((ambr.step-1)%192u)*beat_samples()/4u+ambr.phase;
        return;
    }
#if defined(SYM_HOST) || defined(SYM_DEVICE)
    if(syncAdvance>=0){
#ifdef SYM_DEVICE
        sy_accum+=syncAdvance;
        unsigned boundary=sy_accum>=FS*15u;
        if(boundary)sy_accum-=FS*15u;
        ambr.phase=sy_accum/(unsigned)amb.global[G_BPM];
        if(boundary)amb_step();
#else
        ambr.phase+=syncAdvance;
        if(ambr.phase>=FS*15u){ambr.phase-=FS*15u;amb_step();}
#endif
        return;
    }
#endif
    ambr.phase+=n;
    while(ambr.phase>=amb_unit()) {
        ambr.phase-=amb_unit();amb_step();
    }
}
static unsigned amb_level_feedback(void)
{
    return ambr.level_feedback_active && ambr.target && ambr.target==ambr.level_feedback_target &&
        (uint32_t)(fm1_ms-ambr.level_feedback_ms)<1200u?ambr.target:0;
}
/* Button inputs use matrix ids. Encoders follow in panel order. */
enum { AMB_MASTER_CONTROL=NB+NE };
static __attribute__((noinline)) void amb_control_activity(uint32_t mask)
{
    if(!mask)return;
    uint32_t until=fm1_ms+250u;
    if(ambr.control_until==until)mask|=ambr.control_activity;
    ambr.dirty|=ambr.control_activity!=mask;
    ambr.control_activity=mask;
    ambr.control_until=until;
}
/* The release tail can still be playing at the previous song's level. */
static unsigned amb_live_master(void)
{
    if(ambr.master_steps)return ambr.master_smooth/256;
    return amb_master_goal();
}
static void amb_master(int32_t raw,int boot)
{
    /* Allow 1.6% at either stop for pots that never read exactly 0 or 1023.
     * Keep the rest of the travel linear and ignore chatter inside each end. */
    enum { TRIM=16, TRAVEL=1023-2*TRIM };
    unsigned target=ambr.view==1?ambr.edit_layer+1:ambr.target;
    int valid=raw>=0 && raw<=1023;
    if(!valid && !boot)return;
    raw=valid?clamp(raw-TRIM,0,TRAVEL):0;
    if(boot || ambr.master_raw>1023){
        ambr.master_raw=valid?(uint16_t)raw:1024;ambr.gain_target=255;
        if(boot){
            /* Respect a low pot, cap a high one at 15%. If the ADC failed,
             * the first valid sample only anchors the knob at silence. */
            ambr.master_limit=clamp((raw*1023+TRAVEL/2)/TRAVEL,0,154);
            ambr.master_steps=0;
            unsigned gain=amb_master_goal();
            ambr.master_smooth=gain*256;
            song.master_q12=master_of_pot(gain);
        }
        return;
    }
    // Only act on physical motion. Changing target or loading a song is silent.
    int delta=raw-ambr.master_raw;
    if(!delta || (delta>-4 && delta<4 && raw && raw!=TRAVEL))return;
    amb_control_activity(1u<<AMB_MASTER_CONTROL);
    if(fm1_in.buttons&(1u<<panel.btn[B_HOME])){
        ambr.master_raw=(uint16_t)raw;ambr.gain_target=255;
        ambr.master_clutch=ambr.home_used=1;
        return;
    }
    int limit=target?127:1023;
    int gain=target?amb.layer[target-1].level:amb_live_master();
    if(ambr.gain_target!=target || ambr.last_gain!=gain){
        ambr.gain_target=(uint8_t)target;
        ambr.gain_origin=(uint16_t)gain;
        ambr.pot_origin=ambr.master_raw;
    }
    /* Aim for the physical rail, but never squeeze a large saved gain
     * difference into a few ADC counts at the end of the pot. */
    int origin=ambr.pot_origin,from=ambr.gain_origin;
    int down=raw<origin;
    int distance=down?origin-raw:raw-origin;
    int span=down?origin:TRAVEL-origin;
    int room=down?from:limit-from;
    int change=distance?(distance*room+span/2)/span:0;
    int cap=(distance*2*limit+TRAVEL/2)/TRAVEL;
    if(change>cap)change=cap;
    int level=down?from-change:from+change;
    /* Even with just a few counts left after editing a layer, the mix
     * must reach silence. Keep the slew cap for every upward movement. */
    if(!target && !raw)level=0;
    /* Always start a new sweep at a stop. Keeping the old reference
     * after reaching silence made a high starting position a ceiling. */
    if(!raw || raw==TRAVEL || !room){
        ambr.pot_origin=(uint16_t)raw;ambr.gain_origin=(uint16_t)level;
    }
    ambr.last_gain=(uint16_t)level;ambr.master_raw=(uint16_t)raw;
    if(!target){
        /* A live turn owns the level through the rest of this recall.
         * The blend scratch overlaps take data until the first bar. */
#if FELUCCA_FLASH
        uint32_t flags=irq_save();
#endif
        ambr.master_steps=0;
        ambr.master_limit=amb.master=(uint16_t)level;
        if(ambr.piece_transition)ambr.piece_master=(uint16_t)level;
        if(amb_pending_ready){
            amb_pending.master=(uint16_t)level;
            if(recall_bar)recall_mix.master=(int16_t)level;
        }
#if FELUCCA_FLASH
        irq_restore(flags);
#endif
    }else {
        if(level!=amb.layer[target-1].level){ambr.last_edit_route[target-1]=3+1; /* VOLUME */
            ambr.level_feedback_active=1;ambr.level_feedback_target=(uint8_t)target;ambr.level_feedback_ms=fm1_ms;}
        amb.layer[target-1].level=(uint8_t)level;
    }
    ambr.dirty=1;
}
/* Bounded three-band output EQ. One-pole splits at ~180 Hz / ~3 kHz;
 * smoothed gains, headroom and a final soft knee, both stereo channels. */
/* pi32v2 emits a hardware divide even for signed power-of-two constants.
 * Add the discarded mask only for negatives to preserve C truncation. */
static inline int32_t amb_eq_shift(int32_t sample,unsigned shift)
{return (sample+((sample>>31)&((1<<shift)-1)))>>shift;}
/* Old songs store integer dB in -12..12. Other codes store half-dB
 * ticks, offset to keep every existing band and trim byte meaningful. */
static int amb_eq_ticks(int code)
{return code>=-12 && code<=12?2*code:code>12?code-13:code+13;}
static int amb_eq_code(int ticks)
{return !(ticks&1) && ticks>=-24 && ticks<=24?ticks/2:ticks>=0?ticks+13:ticks-13;}
static __attribute__((noinline)) unsigned amb_eq_gain(int ticks,int isolate)
{
    static const uint16_t gain[]={258,274,290,307,325,345,365,387,410,434,460,487,516,546,579,613,649,688,728,772,817,866,917,971,1029,1090,1154,1223,1295,1372,1453,1539,1631,1727,1830,1938,2053,2175,2303,2440,2584,2738,2900,3072,3254,3446,3651,3867,4096,4339,4596,4868,5157,5462,5786,6129,6492,6876,7284,7715,8173,8657,9170,9713,10289,10898,11544,12228,12953,13720,14533,15394,16306,17273,18296,19380,20529,21745,23034,24398,25844,27375,28997,30716,32536};
    return isolate && ticks==-48?0:gain[clamp(ticks,-48,36)+48];
}
static __attribute__((noinline)) void amb_master_eq_output(int32_t *out,uint32_t n)
{
    static int32_t low[2],high[2],g[4]={4096,4096,4096,4096};
    const int8_t *eq=ambr.piece_transition?ambr.piece_eq:amb.eq;
    unsigned i,c,k;
    /* Exact flat EQ needs no crossover filters. The upstream master already
     * protects the output; retain AMB+'s additional knee for larger peaks.
     * Crossover state starts settling while smoothed gains move from unity
     * when an EQ band is deliberately changed. */
    if(!eq[0] && !eq[1] && !eq[2] && !eq[3] &&
       g[0]==4096 && g[1]==4096 && g[2]==4096 && g[3]==4096) {
        for(i=0;i<n*2u;i++)if(out[i]>12000 || out[i]<-12000)out[i]=soft_knee(out[i],12000);
        return;
    }
    for(k=0;k<4;k++){int target=amb_eq_gain(amb_eq_ticks(eq[k]),k<3 && (ambr.piece_transition?amb_piece_isolator:(amb_controls.eq_isolator&16)));int d=target-g[k];g[k]+=d/16;if(d>-16 && d<16)g[k]=target;}
    for(c=0;c<2;c++){
        int32_t lo=low[c],hi=high[c];
        for(i=c;i<n*2;i+=2){
            int32_t x=out[i];
            lo+=amb_eq_shift((x-lo)*26,10);
            hi+=amb_eq_shift((x-hi)*307,10);
            int32_t y=(int32_t)(((int64_t)lo*g[0]+(int64_t)(hi-lo)*g[1]+(int64_t)(x-hi)*g[2])/4096);
            y=amb_eq_shift(clamp(y,-65535,65535)*g[3],12);
            out[i]=soft_knee(y,12000);
        }
        low[c]=lo;high[c]=hi;
    }
}
static __attribute__((noinline)) void amb_output(int32_t *out,uint32_t n)
{
    amb_master_eq_output(out,n);
    /* Trim the signature after its shared effects, including the tail until the
     * first performance note or transport start. Monitor input retains its gain. */
    if(acid_bloom_state){
        if(song.playing)acid_bloom_state=CUE_OFF;
#if FELUCCA_UAC && defined(UAC_UIN)
        else if(uin_on)acid_bloom_state=CUE_OFF;
#endif
        else for(unsigned i=0;i<2*n;i++)out[i]=out[i]*7/10;
    }
    if(amb_monitor_active)amb_monitor_output(out,n);
    /* The DC blocker and EQ can still ring after the gain reaches zero.
     * USB FIXED has its own DAC mute after the independent recording tap. */
    if(!song.master_q12 && !fx_usb_fixed)memset(out,0,2*n*sizeof *out);
    if(amb_scope_target==AMB_SCOPE_MASTER && amb_scope_fill<AMB_SCOPE_N)amb_scope_sound(out,n*2);
}
/* Three broad bands per layer before dry mix and shared sends. Flat EQ is
 * bit-exact bypass. Independent state per physical track, safe on two cores. */
#include "amb_layer_filter.h"
static __attribute__((noinline)) void amb_eq_channel(int32_t *buf,unsigned n,int32_t *low,int32_t *high,const int32_t gain[4])
{
    int32_t lo=*low,hi=*high;
    /* A mono voice can supply an entirely silent side channel. Once both
     * poles are at rest, silence maps to silence at every gain and trim. */
    if (!lo && !hi) {
        unsigned i = 0;
        while (i < n && !buf[i]) i++;
        if (i == n) return;
    }
    /* Rearrange the linear band sum as low*A + high*B + input*C.
     * Each pole stays within the initial/input bounds. For 16-bit values
     * and sum of absolute gains <= 12000, the output cannot exceed the
     * 96000 knee and every intermediate fits in int32. */
    int low_weight=gain[0]-gain[1], high_weight=gain[1]-gain[2];
    if(gain[3]==4096 && __builtin_abs(low_weight)+__builtin_abs(high_weight)+gain[2]<=12000){
        unsigned range=((unsigned)lo+32768u)|((unsigned)hi+32768u);
        for(unsigned i=0;i<n;i++) range|=(unsigned)buf[i]+32768u;
        if(range<65536u){
            for(unsigned i=0;i<n;i++){
                int32_t x=buf[i];
                lo+=amb_eq_shift((x-lo)*26,10);
                hi+=amb_eq_shift((x-hi)*307,10);
                int32_t bands=lo*low_weight+hi*high_weight+x*gain[2];
                buf[i]=amb_eq_shift(bands,12);
            }
            *low=lo;*high=hi;
            return;
        }
    }
    for(unsigned i=0;i<n;i++){
        int32_t x=buf[i];int64_t y;
        lo+=(int32_t)((((int64_t)x-lo)*26)/1024);
        hi+=(int32_t)((((int64_t)x-hi)*307)/1024);
        y=((int64_t)lo*gain[0]+(int64_t)(hi-lo)*gain[1]+(int64_t)(x-hi)*gain[2])/4096;
        y=(y*gain[3])/4096;
        /* Leave the mixer's fixed-point multiply ample headroom even at
         * +12 dB on all bands plus trim; flat EQ bypass stays bit-exact. */
        buf[i]=soft_knee((int32_t)(y>268435456?268435456:y<-268435456?-268435456:y),96000);
    }
    *low=lo;*high=hi;
}
static __attribute__((noinline)) void amb_layer_process(unsigned k,int32_t *b,uint32_t n)
{
    static int32_t low[NTRK][6],high[NTRK][6],g[NTRK][4];static uint8_t primed[NTRK];
    unsigned j,c,flat=1;if(k>=4 && !ambr.handoff[k])return;
    if(amb_grain_controls[k][0] || amb_grain[k].mix || amb_grain[k].valid)
        amb_grain_process(k,b,n);
    /* A disabled insert has no filter setting to rebuild. A routed mode
     * switch, the scope and a running fade still take the full path. */
    unsigned setting=ambr.handoff[k]?amb_tail_filter[k]:0;
    if(!ambr.handoff[k] && (amb_controls.filter[k]>=16 ||
        (amb.layer[k].lfo_depth && amb.layer[k].lfo_dest==ROUTE_FX_TYPE) ||
        (amb_controls.second[k].depth && amb_controls.second[k].dest==ROUTE_FX_TYPE)))
        setting=amb_layer_filter_setting(k);
    if((setting&48) || amb_filter_previous[k] || (amb_scope_target==k+1 && amb_scope_page==5 && amb_scope_fill<AMB_SCOPE_N))
        amb_filter_process(k,b,n,setting);
    const int8_t *eq=ambr.handoff[k]?ambr.tail_eq[k]:amb.layer_eq[k];
    int moving_eq=k<4 && amb.layer[k].lfo_dest>=ROUTE_EQ && amb.layer[k].lfo_dest<ROUTE_MODE;
    if(k<4 && amb_controls.second[k].depth && amb_controls.second[k].dest>=ROUTE_EQ && amb_controls.second[k].dest<ROUTE_MODE)moving_eq=1;
    int live=k<4 && !ambr.handoff[k];
    int tilt=live?journey_fx.layer[k].tilt:0;
    if(!primed[k] && !(eq[0] || eq[1] || eq[2] || eq[3] || moving_eq || tilt))return;
    if(!primed[k]){for(j=0;j<4;j++)g[k][j]=4096;primed[k]=1;}
    int isolator=ambr.handoff[k]?amb_tail_isolator[k]:amb_routed(k,ROUTE_EQ_TYPE,(amb_controls.eq_isolator>>k)&1,0,1);
    for(j=0;j<4;j++){
        int ticks=amb_eq_ticks(eq[j]);
        if(moving_eq && !ambr.handoff[k])ticks=j==3?2*amb_routed(k,ROUTE_EQ+j,eq[j],-12,12):amb_routed(k,ROUTE_EQ+j,ticks,-48,36);
        /* Leave cuts, isolator kills and output trim intact. */
        if(live && j<3 && ticks>0)ticks=amb_expression_depth(k,EX_EQ,ticks);
        if(j==2 && tilt && !(isolator && ticks==-48))ticks=clamp(ticks+tilt,-48,36);
        int target=amb_eq_gain(ticks,j<3 && isolator),d=target-g[k][j];
        if(target!=4096 || g[k][j]!=4096)flat=0;
        g[k][j]+=d/16;if(d>-16 && d<16)g[k][j]=target;
    }
    if(flat){primed[k]=0;return;}
    /* Drum IMAGE and per-lane sends are corrected after the mono mix. Shape
     * those private side buses too, with independent histories and one gain
     * update, so their correction cannot bypass a layer's EQ. */
    unsigned a22=amb_stereo_engine(trk[k].engine);
    for(c=0;c<(a22?2u:trk[k].engine==ENGI_DRUM && dx_xon?6u:1u);c++){
        int32_t *buf=c==0?b:a22?voice_bank[k].a22.side:c==1?dx_sl:c==2?dx_sr:dx_sb[c-3];
        amb_eq_channel(buf,n,&low[k][c],&high[k][c],g[k]);
    }
}
/* Uses existing project A/B pairs: 0x97000..0x9efff, 0xa0000..0xd7fff.
 * No new sector, bootloader or reserved/save-bound change. Legacy payloads
 * are occupied and guarded, never silently migrated or erased. */
_Static_assert(AMB_SLOTS==4+OBJ_COUNT-OBJ_SONG1,"use only existing project and song pairs");
static uint32_t amb_object(unsigned slot)
{
    if(slot>=AMB_SLOTS)return OBJ_COUNT;
    return slot<4?OBJ_PROJECT0+slot:OBJ_SONG1+slot-4;
}
static int amb_occupied(unsigned slot)
{
    st_hdr_t h;
    return st_head(amb_object(slot),0,&h)==0 || st_head(amb_object(slot),1,&h)==0;
}
static int amb_valid(const amb_piece_t *p)
{
    unsigned k,i;
    if(p->magic!=AMB_MAGIC || (p->version<1 || p->version>AMB_VERSION) ||
       p->master>1023 || p->key>11 || p->scale>3 || p->chord>11 || p->auto_index>7) return 0;
    if(p->version>=3 && (((unsigned)p->layer[1].reserved>15u) ||
       ((p->layer[0].reserved || p->layer[1].reserved) && !(p->layer[0].reserved&1u))))return 0;
    if(p->version>=3){unsigned m=p->layer[0].reserved|((unsigned)p->layer[1].reserved<<8),n=0;
        for(i=0;i<12;i++)n+=(m>>i)&1u;if(m && n<3)return 0;}
    if(p->version>=4){
        if(p->release_ms<250 || p->release_ms>AMB_MAX_TAIL_MS || p->release_ms%250)return 0;
        for(k=0;k<4;k++)for(i=0;i<4;i++)if(amb_eq_ticks(p->layer_eq[k][i]) < (i==3?-24:-48) || amb_eq_ticks(p->layer_eq[k][i]) > (i==3?24:36))return 0;
    }
    if(p->version>=5)for(i=0;i<4;i++){
        unsigned id=amb_master_macros[i];
        for(unsigned j=0;j<4;j++)if(p->grain[i][j]<(j==2?-12:0) || p->grain[i][j]>(j==2?12:100))return 0;
        if(p->master_anchor[i]>GP[id].max-GP[id].min)return 0;
    }
    if(p->policy.variation>100) return 0;
    for(i=0;i<3;i++) if(p->policy.active[i]>=amb_style_count(i) ||
        (p->policy.pending[i]!=255 && p->policy.pending[i]>=amb_style_count(i))) return 0;
    for(i=0;i<4;i++) if(amb_eq_ticks(p->eq[i]) < (i==3?-24:-48) || amb_eq_ticks(p->eq[i]) > (i==3?24:36) || p->evolve[i]>100) return 0;
    for(i=0;i<G_COUNT;i++) if(p->global[i]<GP[i].min || p->global[i]>GP[i].max) return 0;
    for(k=0;k<4;k++) {
        const amb_layer_t *l=&p->layer[k];
        if(l->role>=NELEM(AMB_ROLE) || l->patch>=amb_patch_count(l->role) || !eng_ok(l->engine) || l->level>127 || l->generated>1 ||
           l->solo_plus1>4 || l->lfo_dest>=(p->version<5?4:ROUTE_COUNT) || l->lfo_depth>100 || l->speed>3 || (l->mode>(l->role==0?AMB_CHANT:4u) && !(l->mode==AMB_ARP && amb_pitched(l))) || l->density>100 || l->swing>100 || l->fill>100 || l->mutation>100 || l->follow>100) return 0;
        if(!amb_legacy_texture(l) && !amb_legacy_glass(l) && l->engine!=(l->role==6?ENGI_AMB_SAMPLE:amb_recipe(l->role,l->patch)->engine))return 0;
        for(i=0;i<4;i++) if(l->macro[i]>127) return 0;
        for(i=0;i<16;i++) if(l->notes[i]>127 || l->velocity[i]>127) return 0;
        for(i=0;i<P_COUNT;i++) {
            const param_desc_t *d=param_desc_of(l->engine,i);
            if(i==P_LRATE && l->base[i]>=AMB_RANDOM_BARS){
                int rate=l->base[i];
                if(amb_bar_rate(rate) && (rate!=(int)(AMB_RANDOM_BARS|(amb_rate_min(rate)<<7)|amb_rate_max(rate)) || amb_rate_max(rate)>=AMB_MAX_BARS))return 0;
                if(amb_rate_min(rate)>amb_rate_max(rate))return 0;
                continue;
            }
            if(l->base[i]<d->min || l->base[i]>d->max) return 0;
        }
    }
    return 1;
}
enum { AMB_EMPTY, AMB_SAVED, AMB_UNREADABLE };
#include "amb_slot_marks.h"
static uint8_t amb_slot_state[AMB_SLOTS],amb_save_slot;
/* A label identifies a save destination, never a layer or a factory song.
 * Keep the on-panel draft independent of a snapshot waiting for STOP. */
typedef struct { uint8_t ch[7],icon; } amb_tag_t;
_Static_assert(sizeof(amb_tag_t)==sizeof(((st_hdr_t*)0)->rsv),"label fits commit header");
static const char amb_letters[]=" ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-";
static amb_tag_t amb_tags[AMB_SLOTS] __attribute__((section(".pool")));
static amb_tag_t amb_draft,amb_capture_tag;
static uint8_t amb_letter,amb_name_only;
static void amb_slot_edit(unsigned slot)
{
    ambr.slot=slot;ambr.overwrite=0;amb_letter=amb_name_only=0;
    amb_draft=amb_save_slot==slot+1?amb_capture_tag:amb_tags[slot];
}
static amb_song_record_t amb_saved_song __attribute__((section(".lowbuf")));
#define amb_snapshot amb_saved_song.piece
static unsigned amb_save_bytes;
static int amb_loadable(const amb_piece_t *p,int n)
{
    return ((n==1400 && p->version<=3) || (n==1420 && p->version==4) ||
        (n==(int)sizeof *p && p->version==AMB_VERSION)) && amb_valid(p);
}
/* Song controls are append-only. A record may use the earliest revision
 * which can represent its settings. Missing controls start at zero. */
static const uint8_t amb_trailer_bytes[]={20,24,32,56,64,80,84,88,92,96,148,164,sizeof(amb_song_controls_t)};
static unsigned amb_trailer_index(unsigned used)
{
    unsigned index=0;
    while(index+1<NELEM(amb_trailer_bytes) && amb_trailer_bytes[index]<used)index++;
    return index;
}
static int amb_read_slot(unsigned slot)
{
    if(slot>=AMB_SLOTS)return -1;
    amb_tag_t *tag=&amb_tags[slot];
    int n=st_load_tag(amb_object(slot),&amb_pending_song,sizeof amb_pending_song,tag);
    if(n<0)memset(tag,0,sizeof *tag);
    if(tag->icon>AMB_SLOT_ICONS)tag->icon=0;
    for(unsigned i=0;i<7;i++)if(tag->ch[i]>=sizeof amb_letters-1)tag->ch[i]=0;
    memset(uta_pending,0,sizeof uta_pending);
    if(n>=(int)sizeof amb_pending && amb_pending.magic==AMB_MAGIC && amb_pending.version==AMB_VERSION)
        for(unsigned k=0;k<4;k++)
            if(amb_uta(&amb_pending.layer[k]) && !uta_wire(&amb_pending.layer[k],uta_pending[k],0))return -1;
    /* Migrate the old trial bank only in the loaded copy. PRIS retains its
     * saved patch ID and the other experimental timbres fall back to PRIS. */
    if(n>=1400 && amb_pending.magic==AMB_MAGIC)for(unsigned k=0;k<4;k++){
        amb_layer_t *l=&amb_pending.layer[k];
        if(l->engine==ENGI_AMB_SAMPLE && l->base[P_E0]>=0 && l->base[P_E0]<(int)NELEM(N_AS_SOURCE)){
            l->base[P_E0]=amb_sample_source(l->base[P_E0]);
            if(l->role==5)l->patch=amb_texture_current(l->patch);
        }
        if(l->role<2 && l->engine==ENGI_AMBO){
            unsigned first=amb_bank[l->role].count;
            if(l->patch>=first && l->patch<first+AMBO_OLD_SLOTS)
                l->patch=(uint8_t)(first+AMBO_PRIS_SLOT);
        }
    }
    int with_take=n>=(int)sizeof(amb_take_song_t);
    int bytes=n-(int)(with_take?sizeof(amb_take_song_t):sizeof(amb_piece_t));
    amb_load_controls=0;amb_load_take=0;
    if(bytes<0)return n; /* Legacy piece-only records. */
    unsigned index=amb_trailer_index((unsigned)bytes);
    if(bytes && bytes!=amb_trailer_bytes[index])return -1;
    if(with_take && !amb_take_valid(&amb_pending_song.legacy.take))return -1;
    amb_load_take=with_take;
    if(bytes){
        amb_song_controls_t *c=with_take?&amb_pending_song.extended:&amb_pending_song.compact;
        if(c->schema!=index+1)return -1;
        memset((uint8_t*)c+bytes,0,sizeof *c-bytes);
        for(unsigned k=0;k<4;k++){
            const amb_trem_t *trem=&c->trem[k];
            const amb_arp_t *a=&c->arp[k];
            if(a->source>2 || a->order>=ARP_ORDERS || a->spread>2 || a->layer_time>1 || a->gate>10)return -1;
            for(unsigned i=0;i<sizeof a->latched;i++)if(a->latched[i]>127)return -1;
            if(c->manual_arp[k].enabled>2 || (c->manual_arp[k].enabled==2 && !(c->melody[k]&3)) ||
               c->manual_arp[k].style>1 ||
               c->manual_arp[k].order>=ARP_ORDERS || c->manual_arp[k].amount>2)return -1;
            unsigned route=c->reply[k],caller=route&7;
            if(route>=32 || caller>4 || caller==k+1)return -1;
            if(c->melody[k]>127)return -1;
            if(trem->rate < -64 || trem->rate>63 || trem->depth>100 || trem->shape>3 || trem->phase>128)return -1;
            const amb_lfo_settings_t *v=&c->second[k];int r=v->rate;
            if(v->dest>=ROUTE_COUNT || v->depth>100 || v->wave>4 || r < -12 ||
               (r>127 && (r<AMB_RANDOM_BARS || amb_rate_min(r)>amb_rate_max(r) ||
                (amb_bar_rate(r) && (amb_rate_max(r)>=AMB_MAX_BARS || r!=(AMB_RANDOM_BARS|(amb_rate_min(r)<<7)|amb_rate_max(r)))))))return -1;
        }
        if(c->ceiling < -4 || c->ceiling > 2 || c->release < -2 || c->release > 1)return -1;
        if(c->eq_isolator>31 || c->breaks[0]>3)return -1;
        for(unsigned i=1;i<4;i++)if(c->breaks[i]>128)return -1;
        if((c->breaks[1]?c->breaks[1]:4)>(c->breaks[2]?c->breaks[2]:8))return -1;
        for(unsigned k=0;k<4;k++)if(((c->freq_bank[k>>1]>>((k&1)*4))&15)>10 || c->filter[k]>=80 || c->bell_gain[k]<-6 || c->bell_gain[k]>6 || ((c->fx_shape[k]>>4)>6 && (c->fx_shape[k]>>4)<10))return -1;
        for(unsigned i=0;i<4;i++)if(c->layer_thinning[i]>100)return -1;
        if(c->tag!='T' || c->thinning>100 || (c->flags&~2u)>ZEN_COMPASS ||
           c->walk[0]>7 || c->walk[1]>((c->walk[0]<=1)?218:120) || c->walk[2]>((c->walk[0]<=1)?218:120) || c->walk[3]>80 ||
           c->walk[4]>3 || c->walk[5]>31)return -1;
        for(unsigned i=0;i<4;i++)if(c->octave[i]<-3 || c->octave[i]>3)return -1;
        for(unsigned i=0;i<6;i++)if(c->lanes[i]>(i%3?120:6))return -1;
        amb_load_controls=1;
    }
    return amb_load_take || amb_load_controls?(int)sizeof amb_pending:n;
}
static void amb_scan_slots(void)
{
    /* Boot scan uses the recall buffer before either transport or input is active. */
    for(unsigned i=0;i<AMB_SLOTS;i++){
        int n=amb_read_slot(i);
        amb_slot_state[i]=amb_loadable(&amb_pending,n)?AMB_SAVED:
            amb_occupied(i)?AMB_UNREADABLE:AMB_EMPTY;
    }
}
#include "amb_picker_groups.h"
static unsigned amb_turn_piece(unsigned scene,int clicks,int groups)
{
    if(!clicks)return scene;
    unsigned pos=scene<AMB_SCENE_COUNT?amb_picker_lookup(pg_songs,scene,1,0):
        AMB_PICKER_SONGS+scene-AMB_SCENE_COUNT;
    if(groups){
        unsigned saved=0;
        while(saved<AMB_SLOTS && amb_slot_state[saved]!=AMB_SAVED)saved++;
        pos=amb_group_jump(pg_songs,pos,clicks,saved<AMB_SLOTS);
        if(pos==AMB_PICKER_SONGS)return AMB_SCENE_COUNT+saved;
        return amb_picker_lookup(pg_songs,pos,0,0);
    }
    int dir=clicks<0?-1:1;
    while(clicks){
        do {
            pos=amb_wrap((int)pos+dir,AMB_PICKER_SONGS+AMB_SLOTS);
        } while(pos>=AMB_PICKER_SONGS && amb_slot_state[pos-AMB_PICKER_SONGS]!=AMB_SAVED);
        clicks-=dir;
    }
    return pos<AMB_PICKER_SONGS?amb_picker_lookup(pg_songs,pos,0,0):AMB_SCENE_COUNT+pos-AMB_PICKER_SONGS;
}
static unsigned amb_next_piece(unsigned scene,int clicks)
{
    return amb_turn_piece(scene,clicks,0);
}
static void amb_commit_snapshot(void)
{
    unsigned slot=amb_save_slot-1;
    /* Zero length requests a metadata edit. Read only when stopped and
     * copy the entire verified payload, including any old schema or take. */
    int n=amb_save_bytes?(int)amb_save_bytes:st_load(amb_object(slot),&amb_saved_song,sizeof amb_saved_song);
    if(n<=0 || st_save_tag(amb_object(slot),&amb_saved_song,(unsigned)n,-1,&amb_capture_tag)){
        amb_say("SAVE FAILED - OLD COPY KEPT");
        if(ambr.view==3 && ambr.slot==slot)amb_draft=amb_tags[slot];
    }else{
        amb_tags[slot]=amb_capture_tag;amb_slot_state[slot]=AMB_SAVED;
        amb_say(amb_save_bytes?"SONG SAVED":"LABEL SAVED");
    }
    amb_save_slot=0;
}
static void amb_queue_save(void)
{
    amb_capture_tag=amb_draft;ambr.overwrite=0;amb_save_slot=ambr.slot+1;
    if(song.playing)amb_say("CAPTURED - WRITES ON STOP");
    else amb_commit_snapshot();
}
static void amb_save(void)
{
    if(amb_pending_ready && amb_load_take){amb_say("WAIT FOR SONG TRANSITION");return;}
#if FELUCCA_FLASH
    if(!flash_ok){amb_say("UNSUPPORTED FLASH - SAVE REFUSED");return;}
#endif
    if(amb_save_slot){amb_say("SAVE QUEUED UNTIL STOP");return;}
    if(amb_name_only && amb_slot_state[ambr.slot]==AMB_SAVED){
        amb_save_bytes=0;amb_queue_save();return;
    }
    for(unsigned k=0;k<4;k++)if(amb.layer[k].engine==ENGI_AMB_SAMPLE && amb.layer[k].base[P_E0]==AMB_MIC_SOURCE && !amb_current_take()->length){
        amb_say("NO RECORDING TO SAVE");return;
    }
    if(amb_occupied(ambr.slot) && !ambr.overwrite){ambr.overwrite=1;amb_say("SLOT OCCUPIED");return;}
#if FELUCCA_FLASH
    uint32_t flags=irq_save();
#endif
    uta_line_t lines[4];
    memcpy(lines,uta_live,sizeof lines);
    amb_snapshot=amb;
    amb_song_controls_t *saved_controls=&amb_saved_song.compact;
    amb_save_bytes=sizeof amb_snapshot+sizeof *saved_controls;
    for(unsigned k=0;k<4;k++)if(amb.layer[k].engine==ENGI_AMB_SAMPLE && amb.layer[k].base[P_E0]==AMB_MIC_SOURCE && amb_current_take()->length){
        amb_saved_song.legacy.take=*amb_current_take();saved_controls=&amb_saved_song.extended;
        amb_save_bytes=sizeof amb_saved_song;break;
    }
    *saved_controls=amb_controls;
    unsigned used=sizeof *saved_controls;
    const uint8_t *wire=(const uint8_t*)saved_controls;
    while(used>amb_trailer_bytes[0] && !wire[used-1])used--;
    unsigned index=amb_trailer_index(used);
    saved_controls->schema=(uint8_t)(index+1);
    amb_save_bytes-=sizeof *saved_controls-amb_trailer_bytes[index];
    saved_controls->flags=(uint8_t)(ambr.zen_scene|(amb_monitor_requested?2u:0u));
    for(unsigned k=0;k<4;k++)saved_controls->octave[k]=(int8_t)amb_bar_octave[k];
#if FELUCCA_FLASH
    irq_restore(flags);
#endif
    if(!amb_valid(&amb_snapshot)){amb_say("INVALID STATE - SAVE REFUSED");return;}
    for(unsigned k=0;k<4;k++)
        if(amb_uta(&amb_snapshot.layer[k]) && !uta_wire(&amb_snapshot.layer[k],lines[k],1)){
            amb_say("LYRIC SAVE FAILED");return;
        }
    amb_queue_save();
}
static int amb_stage_slot(unsigned slot)
{
    amb_pending_ready=0;
    memset(&amb_pending,0,sizeof amb_pending);
    int n=amb_read_slot(slot);
    if(!amb_loadable(&amb_pending,n)){amb_say("SLOT UNAVAILABLE");return 0;}
    if(amb_pending.version==1)amb_policy_init(&amb_pending.policy,0x414d4200u);
    unsigned memory=amb_pending.policy.memory;
    if(amb_pending.version<5 || ((memory&J_MEMORY)?(memory&31)>20:((memory&0xf0)!=MEM_TAG || (memory&3)>MEM_ROAM)))
        amb_pending.policy.memory=MEM_RETURN;
    if(amb_pending.version<3){amb_pending.layer[0].reserved=amb_pending.layer[1].reserved=0;}
    if(amb_pending.version<4){memset(amb_pending.layer_eq,0,sizeof amb_pending.layer_eq);amb_pending.release_ms=3000;}
    if(amb_pending.version<5){
        amb_pending.layer[2].reserved=amb_pending.layer[3].reserved=0;
        amb_anchor_master(&amb_pending);
        for(unsigned k=0;k<4;k++){amb_pending.grain[k][1]=50;amb_pending.grain[k][3]=20;}
    }
    amb_pending.version=AMB_VERSION;
    return 1;
}
/* Check and cancel together: an audio interrupt can start a queued transition
 * on any downbeat between main-loop instructions. */
static int amb_cancel_recall(void)
{
    ambr.loading=1;
    unsigned queued=amb_pending_ready && !recall_bar;
    if(queued)amb_pending_ready=0;
    ambr.loading=0;
    return queued;
}
static void amb_queue_recall(void)
{
    /* Keep knob pickup on the panel thread. A live turn after queuing
     * can then keep its reference through the change of song. */
    ambr.gain_target=255;
    recall_bars=recall_layers?(4u<<recall_length):0;
    RING_PUBLISH();amb_pending_ready=1;
    amb_say("RECALL QUEUED TO NEXT BAR");
}
static int amb_recall(unsigned slot)
{
    if(!amb_stage_slot(slot))return 0;
    if(song.playing)amb_queue_recall();
    else {ambr.gain_target=255;amb_install(&amb_pending);amb_say("RECALLED");}
    return 1;
}
static void amb_target(unsigned target)
{
    ambr.target=(uint8_t)(target%5);
    if(target) {ambr.edit_layer=(uint8_t)(target-1);song.sel=target-1;}
    ambr.dirty=1;
}
static const param_desc_t *amb_param_desc(const amb_layer_t *l,unsigned id)
{
    /* The queued sound can differ from the sounding track until its tail
     * ends. Resolve mode-specific names from the saved destination. */
    const param_desc_t *d=0;
    if(l->engine==ENGI_AMB_A22){
#define A22_PERCENT(label) {label,F_PCT,0,0,100,0,0}
        static const param_desc_t controls[2][4]={
            {A22_PERCENT("BARK"),A22_PERCENT("TINE"),A22_PERCENT("TREM"),A22_PERCENT("WARMTH")},
            {A22_PERCENT("SHAPE"),A22_PERCENT("TZFM"),A22_PERCENT("CUTOFF"),A22_PERCENT("RESO")}
        };
        static const param_desc_t env[4]={
            A22_PERCENT("ATK"),A22_PERCENT("DEC"),A22_PERCENT("SUS"),A22_PERCENT("REL")
        };
#undef A22_PERCENT
        if(id>=P_E1 && id<=P_E4)return &controls[l->base[P_E0]>=8][id-P_E1];
        if(id>=P_ATK && id<=P_REL)return &env[id-P_ATK];
    }
    if(amb_opera(l) && id==P_E1){
        static const param_desc_t swell={"SWELL",F_PCT,0,0,127,64,0};
        return &swell;
    }
    if(id>=P_E0){
        if(amb_uta(l) && FMT_WDESC[id-P_E0].label)return &FMT_WDESC[id-P_E0];
        if(l->engine==3)d=lofi_param_desc(l->base,id-P_E0);
        if(l->engine==11)d=noise_param_desc(l->base,id-P_E0);
    }
    return d?d:param_desc_of(l->engine,id);
}
static unsigned amb_sound_id(const amb_layer_t *l,unsigned bank,unsigned knob)
{
    static const uint8_t analog[2][4]={{P_E0,P_E1,P_E4,P_E5},{P_E2,P_E3,P_E6,P_E7}};
    static const uint8_t fm[2][4]={{P_E3,P_E2,P_E1,P_FCUT},{P_E6,P_GLIDE,P_E4,P_E0}};
    static const uint8_t filter[4]={P_FTYPE,P_FCUT,P_FRES,P_DIST};
    static const uint8_t play[4]={P_GLIDE,P_VOICE,P_TRANS,P_PAN};
    if(l->role==6){
        static const uint8_t ids[3][4]={{P_E4,P_E5,P_LN7,P_LN6},{P_E1,P_E2,P_E3,P_E6},{P_E6,P_FCUT,P_APDEP,P_REV}};
        return ids[bank%3][knob];
    }
    if(bank && ambr.detail==1){if(l->engine==0 && knob>0)return P_E3+knob;return filter[knob];}
    if(bank && ambr.detail==2){
        if(l->role==4){
            static const uint8_t lanes[4]={P_LN0+DV_KICK,P_LN0+DV_SNARE,P_LN0+DV_HATC,P_LN0+DV_TOM};
            return lanes[knob];
        }
        if(knob==1 && l->generated && l->mode==3 && l->role!=4 && l->role!=5)return P_CHOR;
        return play[knob];
    }
    if(l->engine==ENGI_AMB_A22){
        static const uint8_t mix[4]={P_CHOR,P_DLY,P_REV,P_PAN};
        return bank?mix[knob]:P_E1+knob;
    }
    if(l->engine==0)return analog[bank%2][knob];
    if(amb_opera(l)){
        static const uint8_t opera_ids[2][4]={{P_E1,P_E4,P_E5,P_E3},{P_ATK,P_REL,P_FCUT,P_REV}};
        return opera_ids[bank%2][knob];
    }
    if(amb_uta(l)){
        static const uint8_t words[2][4]={{P_E2,P_E4,P_E5,P_E3},{P_E0,P_E7,P_E6,P_CHOR}};
        return words[bank%2][knob];
    }
    if(l->engine==ENGI_VOICE){
        static const uint8_t voice[2][4]={{P_E0,P_E4,P_E5,P_E3},{P_E1,P_E2,P_E6,P_E7}};
        return voice[bank%2][knob];
    }
    if(l->engine==12)return fm[bank%2][knob];
    unsigned id=P_E0+(bank%2)*4+knob;
    if(l->engine==3 && amb_param_desc(l,id)==&LOFI_NONE)return P_FCUT;
    return id;
}

static const uint8_t amb_master_fx[4][4]={
    {G_RSIZE,G_RFILT,G_RDAMP,G_RTYPE},{G_DMIX,G_DTIME,G_DFDBK,G_DTYPE},
    {G_CDEPTH,G_CRATE,G_WIDTH,G_RMOD},{G_DJF,G_CLIP,G_DCOLOR,G_DMOD}
};
static unsigned amb_fx_id(const amb_layer_t *l,unsigned knob)
{
    static const uint8_t ids[5][4]={
        {P_DTYPE,P_DIST,P_DTONE,P_FCUT},{P_CHOR,P_APRATE,P_APDEP,P_APWAVE},
        {P_DLY,P_FCUT,P_PAN,P_DIST},{P_REV,P_FCUT,P_PAN,P_CHOR},{P_PAN,P_APDEP,P_APRATE,P_APWAVE}
    };
    unsigned id=ids[ambr.fx%5][knob];
    return id==P_FCUT && l->engine==0?P_E4:id;
}
static unsigned amb_pattern_param(const amb_layer_t *l,unsigned knob)
{
    /* STEADY noise is held continuously. Its three performance controls
     * shape that held voice. Non-pitched noise cannot follow a chord. */
    if(l->generated && l->role==5 && !amb_legacy_texture(l)){
        if(l->mode==0 && knob==1)return l->engine==ENGI_AMB_SAMPLE?P_E2:P_E1;
        if(l->mode==0 && knob==2)return P_E6;
        if(knob==3)return P_FCUT;
    }
    if(l->generated && knob==3 && (l->role==0 || l->mode==3) && l->role!=4)return P_TRANS;
    return 0;
}
static const char *const amb_speeds[]={"1/16","1/8","1/4","1/2"};
static const char *const amb_drum_lanes[]={"KICK","SNARE","HATS","PERC"};
static void amb_remember_edit(unsigned route)
{
    ambr.last_edit_route[ambr.edit_layer]=(uint8_t)(route+1);
}
static void amb_manual_knob(amb_layer_t *l,unsigned knob,int delta)
{
    unsigned at=ambr.cursor;
    if(knob==0){if(amb_mono_role(l)){amb_remember_edit(ROUTE_SLIDE);unsigned bit=1u<<at;if(delta>0)l->drums[3]|=bit;else l->drums[3]&=~bit;}else if(l->role==4)ambr.cursor=(uint8_t)amb_wrap(at+delta,16);}
    else if(l->role==4){
        if(knob==1)ambr.lane=(uint8_t)amb_wrap(ambr.lane+delta,4);
        if(knob==2){
            uint16_t bit=(uint16_t)(1u<<at);
            if(delta>0)l->drums[ambr.lane]|=bit;else l->drums[ambr.lane]&=(uint16_t)~bit;
            amb_remember_edit(ROUTE_HIT+ambr.lane);
        }
        if(knob==3){
            l->swing=(uint8_t)clamp(l->swing+delta*2,0,100);
            amb_remember_edit(ROUTE_SWING);
        }
    }else if(knob==1){
        l->speed=(uint8_t)clamp(l->speed+delta,0,3);
        amb_remember_edit(ROUTE_SPEED);
    }
    else if(knob==2){
        if(!l->notes[at] && delta>0)l->notes[at]=(uint8_t)ambr.voicing[ambr.edit_layer];
        else l->notes[at]=(uint8_t)clamp(l->notes[at]+delta,0,127);
        if(l->notes[at] && !l->velocity[at])l->velocity[at]=76;
        amb_remember_edit(ROUTE_NOTE);
    }else {
        l->velocity[at]=(uint8_t)clamp(l->velocity[at]+delta,1,127);
        amb_remember_edit(ROUTE_VEL);
    }
}
static unsigned amb_envelope_id(const amb_layer_t *l,unsigned knob)
{
    if(l->role==4){
        static const uint8_t hit[4]={P_E3,P_E2,P_E5,P_E4};
        return hit[knob];
    }
    if(l->role==6 && l->base[P_E1]==3){
        static const uint8_t one_shot[4]={P_E4,P_E5,P_LN7,P_LN6};
        return one_shot[knob];
    }
    return P_ATK+knob;
}
static const char *const theme_names[]={"Dial","Studio Dark","Studio Light"};
/* Global PER4 settings, spare engine-15 byte between hint counters and CPU settings. */
static unsigned amb_theme(void)
{
    unsigned value=favorites.factory[15][14];
    return value<THEME_COUNT?value:THEME_TE_DARK;
}
static void amb_theme_turn(int delta)
{
    unsigned theme=amb_wrap((int)amb_theme()+delta,THEME_COUNT);
    if(theme!=amb_theme()){
        favorites.factory[15][14]=(uint8_t)theme;
        settings_save();
        ambr.dirty=1;
    }
}
static const char *amb_route_name(const amb_layer_t *l,unsigned route)
{
    static const char *const original[]={"FILTER","PITCH","PAN","VOLUME"};
    static const char *const other[]={"EQ LOW","EQ MID","EQ HIGH","EQ OUTPUT","PAT MODE","PAT SPEED","DENSITY","FOLLOW","SWING","FILL","MUTATE","STEP NOTE","VELOCITY"};
    if(route<4)return original[route];
    if(route<ROUTE_MACRO){
        unsigned id=amb_route_param[route-4];
        if(l->engine==ENGI_AMB_A22 && id==P_E0)return 0; /* model changes go through patch handoff */
        const param_desc_t *d=amb_param_desc(l,id);
        if(route>=ROUTE_MACRO-6){
            if(route>=ROUTE_MACRO-2)return l->role==6?(route==ROUTE_MACRO-2?"GAIN":"FADE"):0;
            if(l->role!=4)return 0;
            static const char *const lanes[]={"KICK","SNARE","HATS","TOM"};
            return lanes[route-(ROUTE_MACRO-6)];
        }
        return d->min<d->max?d->label:0;
    }
    if(route<ROUTE_EQ)return amb_acid(l)?acid_macro[route-ROUTE_MACRO]:(amb_uta(l) || amb_opera(l)) && route==ROUTE_MACRO?"BUZZ MACRO":l->engine==ENGI_VOICE && route==ROUTE_MACRO?"VOWEL MACRO":AMB_MACRO[l->role][route-ROUTE_MACRO];
    if(route>=ROUTE_SLIDE){
        static const char *const hits[]={"KICK HIT","SNARE HIT","HATS HIT","PERC HIT"};
        if(route==ROUTE_HOLD)return amb_uta(l) && l->base[P_VLYR]?"HOLD":0;
        if(l->generated || route>=ROUTE_COUNT)return 0;
        if(route==ROUTE_SLIDE)return amb_mono_role(l)?"SLIDE IN":0;
        return l->role==4?hits[route-ROUTE_HIT]:0;
    }
    if(route>=ROUTE_ARP_SOURCE){
        static const char *const names[]={"ARP SOURCE","ARP TIMING","ARP GATE","ARP ORDER","ARP RANGE","MELODY MODE","ARP STYLE","ARP HITS"};
        if(!amb_pitched(l) || route>=ROUTE_COUNT)return 0;
        if(l->generated ? route>=ROUTE_MELODY_MODE : route<ROUTE_ARP_ORDER)return 0;
        return names[route-ROUTE_ARP_SOURCE];
    }
    if(route>=ROUTE_FX_TYPE){
        static const char *const names[]={"FX TYPE","FX FREQ","FX RES/WIDTH","FX BELL GAIN","FX SLOPE","BELL GAIN","FILTER SLOPE","TREM RATE","TREM DEPTH","TREM SHAPE","TREM PHASE","DELAY TYPE","EQ TYPE"};
        return route<ROUTE_COUNT?names[route-ROUTE_FX_TYPE]:0;
    }
    if(route==ROUTE_HOME_DENSITY)return "HOME DENSITY";
    if(route>=ROUTE_GRAIN)return amb_grain_label[route-ROUTE_GRAIN];
    if(route>=ROUTE_MODE){
        if(amb_arp_active(l) && route==ROUTE_FOLLOW)return 0;
        if(route==ROUTE_NOTE || route==ROUTE_VEL){if(l->generated || l->role==4)return 0;}
        else if(route==ROUTE_SWING){if(l->role!=4)return 0;}
        else if(route==ROUTE_FILL || route==ROUTE_MUTATE){if(l->role!=4 || !l->generated)return 0;}
        else if(route==ROUTE_SPEED){if(l->role==4)return 0;}
        else if(!l->generated || (route!=ROUTE_DENSITY && l->role==4))return 0;
    }
    return other[route-ROUTE_EQ];
}
static const char *const amb_route_groups[]={"Basic","Instrument","Envelope","Filter","Drive","Space","Play","LFO","Macros","EQ","Pattern","Grain"};
static unsigned amb_route_group(unsigned r)
{
    if(r<4)return 0;
    if(r>=ROUTE_ARP_SOURCE)return 10;
    if(r>=ROUTE_FX_TYPE)return r==ROUTE_EQ_TYPE?9:r>=ROUTE_TREM_RATE?5:3;
    if(r==ROUTE_HOME_DENSITY)return 8;
    if(r>=ROUTE_GRAIN)return 11;
    if(r>=ROUTE_MODE)return 10;
    if(r>=ROUTE_EQ)return 9;
    if(r>=ROUTE_MACRO)return 8;
    unsigned id=amb_route_param[r-4];
    if(r<12 || r>=ROUTE_MACRO-6)return 1;
    if(id>=P_ATK && id<=P_REL)return 2;
    switch(id){
    case P_FTYPE:case P_FRES:return 3;
    case P_DIST:case P_DTYPE:case P_DTONE:return 4;
    case P_CHOR:case P_DLY:case P_REV:case P_APDEP:case P_APRATE:case P_APWAVE:return 5;
    case P_LRATE:case P_LWAVE:return 7;
    default:return 6;
    }
}
static unsigned amb_group_turn(const amb_layer_t *l,int delta)
{
    unsigned group=amb_route_group(amb_edit_dest(l)),route=amb_edit_dest(l);
    int direction=delta<0?-1:1;
    while(delta){
        do{
            group=amb_wrap((int)group+direction,NELEM(amb_route_groups));
            for(route=0;route<ROUTE_COUNT;route++)
                if(amb_route_group(route)==group && amb_route_name(l,route))break;
        }while(route==ROUTE_COUNT);
        delta-=direction;
    }
    return route;
}
static unsigned amb_route_turn(const amb_layer_t *l,int delta)
{
    unsigned route=amb_edit_dest(l);
    int direction=delta<0?-1:1;
    while(delta){
        do {route=amb_wrap((int)route+direction,ROUTE_COUNT);}while(!amb_route_name(l,route) || amb_route_group(route)!=amb_route_group(amb_edit_dest(l)));
        delta-=direction;
    }
    return route;
}
static unsigned amb_param_route(unsigned id)
{
    if(id==P_FCUT)return 0;
    if(id==P_PAN)return 2;
    for(unsigned i=0;i<NELEM(amb_route_param);i++)
        if(amb_route_param[i]==id)return ROUTE_PARAM+i;
    return ROUTE_COUNT;
}
static int amb_home_echo(void)
{
    return !ambr.help && ((fm1_in.buttons>>panel.btn[B_HOME])&1u);
}
/* Held HOME edits the same saved values as the detailed pages. A zero
 * delta reads the display without claiming a gesture or an LFO target. */
static int amb_home_low_eq(const amb_layer_t *l)
{
    return l->role==4 || (l->role==6 && l->base[P_E1]==3);
}
static const char *amb_clock_tag(void)
{
#ifdef SYM_DEVICE
    if(syncAdvance>=0)return "MAC";
#endif
    return !amb_clock_request?"BPM":amb_clock_request==1?"USB":"TRS";
}
static int amb_tempo_locked(void)
{
#ifdef SYM_DEVICE
    if(syncAdvance>=0)return 1;
#endif
    return amb_clock_request!=0;
}
static const char *amb_clock_wait(void)
{
    if(amb_clock_request && !midi_clock.bpm)return midi_clock.lost?"Lost":"Waiting";
    return 0;
}
static int amb_home_alt(unsigned knob,int delta,const char **name,int *percent)
{
    int master=!ambr.target;
    unsigned layer=master?0:ambr.target-1;
    amb_layer_t *l=&amb.layer[layer];
    int value,lo,hi;
    const char *label;
    if(knob==2 || (!knob && (master || amb_home_low_eq(l)))){
        unsigned band=knob!=0;
        int8_t *eq=master?amb.eq:amb.layer_eq[layer];
        label=band?"MID EQ":"LOW EQ";
        int ticks=clamp(amb_eq_ticks(eq[band])+2*delta,-48,36);
        value=ticks/2;lo=-24;hi=18;
        if(delta){
            eq[band]=amb_eq_code(ticks);
            if(!master)ambr.last_edit_route[layer]=ROUTE_EQ+band+1;
        }
    }else if(master){
        lo=40;hi=140;label="TEMPO";
        if(amb_tempo_locked()){
            label=amb_clock_tag();value=amb_tempo();hi=240;
        }else{
            value=clamp(amb.global[G_BPM]+delta,lo,hi);
            if(delta)amb.global[G_BPM]=(int16_t)value;
        }
    }else{
        unsigned id=knob?P_DIST:P_ATK;
        lo=0;hi=amb_param_desc(l,id)->max;label=knob?"DRIVE":"ATTACK";
        value=clamp(l->base[id]+delta*2,lo,hi);
        if(delta){
            l->base[id]=(int16_t)value;amb_base_revision[layer]++;
            ambr.last_edit_route[layer]=amb_param_route(id)+1;
        }
    }
    if(name)*name=label;
    if(percent)*percent=(value-lo)*100/(hi-lo);
    return value;
}
static uint8_t *amb_home_thinning(void)
{
    return ambr.target?&amb_controls.layer_thinning[ambr.target-1]:&amb_controls.thinning;
}
static int amb_home_alt_active(unsigned knob)
{
    return !ambr.view && knob!=1 && amb_home_echo();
}
static int amb_filter_editor(const amb_layer_t *l)
{
    return (ambr.page==5 && ambr.fx==6) || (ambr.page==1 && l->role!=6 && ambr.bank && ambr.detail==1);
}
/* Both filter editors use the same physical controls and display units.
 * The synth retains its native 128-step cutoff and legacy modes. */
static unsigned amb_filter_control(unsigned knob,int delta,char *label,char *value)
{
    unsigned k=ambr.edit_layer;amb_layer_t *l=&amb.layer[k];
    int fx=ambr.page==5;
    uint8_t *setting=&amb_controls.filter[k],*shape=&amb_controls.fx_shape[k];
    int mode=fx?(int)(*setting>>4)-1:l->base[P_FTYPE];
    if(fx && mode>=2)mode+=FT_BELL-2;
    unsigned id=amb_sound_id(l,1,knob);unsigned route=knob?ROUTE_FX_FREQ:ROUTE_FX_TYPE;int v=0;const char *name="",*unit="",*text=0;
    if(knob==0){
        if(delta){
            int min=fx?-1:0, rank=mode>=FT_BELL?mode-FT_BELL+2:mode>=FT_BP?(delta>0?1:2):mode;
            rank=clamp(rank+delta,min,3);mode=rank>=2?FT_BELL+rank-2:rank;
            if(fx)*setting=(*setting&15)|((rank+1)<<4);else l->base[P_FTYPE]=mode;
        }
        name="TYPE";text=mode<0?"Off":N_FTYPE[mode];
    }else if(knob==1){
        name="FREQ";unit="Hz";
        if(fx){
            v=amb_frequency_hz(*setting&15,amb_frequency_bank(k));
            if(delta && delta<0 && v+100*delta<100){amb_set_frequency_bank(k,0);*setting&=0xf0;}
            else if(delta){v=amb_turn_hz(v,delta);unsigned step=v/100-1;
                amb_set_frequency_bank(k,1+step/16);*setting=(*setting&0xf0)|(step&15);}
        }else{
            unsigned pitch=l->base[id]&127;v=CUTOFF_HZ[pitch];
            if(delta){
                int target=delta<0 && v+100*delta<100?CUTOFF_HZ[0]:amb_turn_hz(v,delta);
                int next=0;while(next<127 && (CUTOFF_HZ[next]+CUTOFF_HZ[next+1])/2<target)next++;
                if(delta>0 && next<=(int)pitch)next=clamp(pitch+1,0,127);
                if(delta<0 && next>=(int)pitch)next=clamp((int)pitch-1,0,127);
                l->base[id]=next;v=CUTOFF_HZ[next];
            }
        }
    }else if(knob==2 && mode==FT_BELL){
        int gain=fx?((int8_t)*shape>>4):amb_controls.bell_gain[k];
        gain=clamp(gain+delta,-6,6);
        if(delta){if(fx)*shape=(*shape&15)|((gain&15)<<4);else amb_controls.bell_gain[k]=gain;}
        route=fx?ROUTE_FX_GAIN:ROUTE_SYN_GAIN;name="GAIN";unit="dB";v=gain*2;id=0;
    }else if((knob==2 && mode>=0 && mode!=FT_BANDPASS) || (knob==3 && mode>=FT_BELL)){
        route=ROUTE_FX_RES;name=knob==3?"WIDTH":"RES";unit="%";
        if(fx){int n=clamp((*shape&15)+delta,0,15);if(delta)*shape=(*shape&240)|n;v=(n*100+7)/15;}
        else{id=amb_sound_id(l,1,2);if(delta)l->base[id]=param_turn(amb_param_desc(l,id),l->base[id],delta);v=(l->base[id]*100+63)/127;}
    }else if((knob==3 && (mode==FT_LP || mode==FT_HP)) || (knob==2 && mode==FT_BANDPASS)){
        unsigned slope=amb_slope(k,fx);
        if(!slope)slope=mode==FT_BANDPASS || (fx && !(*shape&15))?1:2;
        unsigned order=amb_slope_order(slope);
        if(delta){order=clamp((int)order+delta,1,4);amb_set_slope(k,fx,order==3?5:order==4?3:order);}
        route=fx?ROUTE_FX_SLOPE:ROUTE_SYN_SLOPE;name="SLOPE";unit="dB/oct";v=6*order;id=0;
    }else {if(label)label[0]=value[0]=0;return ROUTE_COUNT;}
    if(!fx && id)route=amb_param_route(id);
    if(delta){if(!fx)amb_base_revision[k]++;amb_remember_edit(route);return route;}
    if(!label)return route;
    str_cpy(label,name,16);
    if(text)str_cpy(value,text,24);
    else if(knob==1 && v>=1000){
        int tenths=(v+50)/100;
        if(tenths%10)fmt_fix(value,tenths,1);
        else fmt_int(value,(v+500)/1000);
        str_cpy(value+str_len(value),"kHz",4);
    }else {if(v<0){value[0]='-';fmt_int(value+1,-v);}else fmt_int(value,v);str_cpy(value+str_len(value),unit,8);}
    return route;
}
static void amb_eq_control(unsigned knob,int delta,char *label,char *value)
{
    unsigned layer=ambr.view==1?ambr.edit_layer:4,bit=1u<<layer;
    int8_t *eq=layer==4?amb.eq:amb.layer_eq[layer];
    int isolated=!!(amb_controls.eq_isolator&bit);
    if(!knob){
        if(delta){if(delta>0)amb_controls.eq_isolator|=bit;else amb_controls.eq_isolator&=~bit;
            if(layer<4)amb_remember_edit(ROUTE_EQ_TYPE);}
        else{str_cpy(label,"TYPE",16);str_cpy(value,isolated?"Isolator":"3-band",24);}
    }else{
        int ticks=clamp(amb_eq_ticks(eq[knob-1])+delta,-48,36);
        if(delta){eq[knob-1]=amb_eq_code(ticks);if(layer<4)amb_remember_edit(ROUTE_EQ+knob-1);}
        else{
            static const char *const names[]={"LOW","MID","HIGH"};
            str_cpy(label,names[knob-1],16);
            if(isolated && ticks==-48)str_cpy(value,"Kill",24);
            else{char *digits=value;if(ticks<0){*digits++='-';ticks=-ticks;}
                fmt_fix(digits,ticks*5,1);str_cpy(digits+str_len(digits),"dB",3);}
        }
    }
}
static void amb_fx_touch(unsigned k)
{
    static const uint8_t family[]={EX_DRIVE,EX_CHORUS,EX_DELAY,EX_ROOM,EX_PAN,EX_GRAIN,EX_FILTER,EX_TREM};
    if(ambr.page==5 && ambr.fx<8)expression[k].touched|=1u<<family[ambr.fx];
    if(ambr.page==6)expression[k].touched|=1u<<EX_EQ;
}
static void amb_knob(unsigned knob,int delta)
{
    amb_layer_t *l=&amb.layer[ambr.edit_layer]; unsigned id=0;

    if(ambr.piece_preview!=255 && !ambr.help){
        if(knob==0)recall_layers=(uint8_t)clamp((int)recall_layers+delta,RECALL_TOGETHER,RECALL_THIN_BUILD);
        if(knob==1 && recall_layers)recall_length=(uint8_t)clamp((int)recall_length+delta,0,3);
        ambr.dirty=1;return;
    }
    if(ambr.local_preset || ambr.reset_pending || ambr.help || ((ambr.view==2 || !ambr.view) && ambr.proposal!=255))return;
    if(ambr.view==3){
        if(amb_save_slot==ambr.slot+1)return;
        if(!knob)amb_letter=amb_wrap((int)amb_letter+delta,7);
        else if(knob==1)amb_draft.ch[amb_letter]=amb_wrap(amb_draft.ch[amb_letter]+delta,sizeof amb_letters-1);
        else if(knob==2)amb_draft.icon=amb_wrap(amb_draft.icon+delta,AMB_SLOT_ICONS+1);
        else if(amb_slot_state[ambr.slot]==AMB_SAVED)amb_name_only=delta>0;
        ambr.overwrite=0;ambr.dirty=1;return;
    }
    if(amb_home_alt_active(knob)){
        amb_home_alt(knob,delta,0,0);ambr.home_used=ambr.dirty=1;return;
    }
    if(amb_reply_page()){
        unsigned r=amb_controls.reply[ensemble_row],caller=r&7;
        if(!knob){
            int pos=caller>ensemble_row+1u?caller-1:caller;
            pos=clamp(pos+delta,0,3);
            caller=pos && (unsigned)pos>=ensemble_row+1u?(unsigned)pos+1u:(unsigned)pos;
            r=caller?((r&~7u)|caller):0;
        }else if(caller && knob<3){
            unsigned bit=knob==1?REPLY_ECHO:REPLY_BAR;
            r=delta>0?r|bit:r&~bit;
        }
        amb_controls.reply[ensemble_row]=r;ambr.dirty=1;return;
    }
    if(ambr.view==4){
        amb_layer_t *part=&amb.layer[knob];
        int level=clamp(part->level+delta*2,0,127);
        part->level=(uint8_t)level;ambr.dirty=1;return;
    }
    if(ambr.view==0 || (ambr.view==1 && ambr.page==0)) {
        if(!ambr.view && knob==1){
            if(!amb_home_echo()){
                uint8_t *thin=amb_home_thinning();
                *thin=(uint8_t)clamp(*thin-delta*2,0,100);
                if(ambr.target)ambr.last_edit_route[ambr.target-1]=ROUTE_HOME_DENSITY+1;
                ambr.dirty=1;return;
            }
            ambr.home_used=1;
        }
        if(ambr.target==0 && ambr.view==0) {
            id=amb_master_macros[knob];amb.global[id]=(int16_t)clamp(amb.global[id]+(knob==3?-delta*2:delta*4),GP[id].min,GP[id].max);
        } else {
            if(ambr.view==0){
                unsigned layer=ambr.target-1;
                l=&amb.layer[layer];
                if(amb_home_glide(l,knob)){
                    expression[layer].glide_edit=1;
                    l->base[P_GLIDE]=param_turn(&TP[P_GLIDE],l->base[P_GLIDE],delta);
                    amb_base_revision[layer]++;
                    ambr.last_edit_route[layer]=amb_param_route(P_GLIDE)+1;
                    ambr.dirty=1;return;
                }
                ambr.last_edit_route[layer]=ROUTE_MACRO+knob+1;
            }
            l->macro[knob]=(uint8_t)clamp(l->macro[knob]+delta*2,0,127);
            if(ambr.view==1)amb_remember_edit(ROUTE_MACRO+knob);
        }
    } else if(ambr.view==1) {
        if(delta)amb_fx_touch(ambr.edit_layer);
        if(ambr.page==5 && ambr.fx==7){
            amb_trem_t *v=&amb_controls.trem[ambr.edit_layer];
            if(!knob)v->rate=clamp(v->rate+2*delta,-64,63);
            else if(knob==1)v->depth=clamp(v->depth+2*delta,0,100);
            else if(knob==2)v->shape=clamp(v->shape+delta,0,3);
            else v->phase=clamp(v->phase+4*delta,0,128);
            amb_remember_edit(ROUTE_TREM_RATE+knob);
        }else if(amb_filter_editor(l))amb_filter_control(knob,delta,0,0);
        else if(ambr.page==1) id=amb_sound_id(l,ambr.bank,knob);
        else if(ambr.page==2) id=amb_envelope_id(l,knob);
        else if(ambr.page==3) {
            int second=amb_second_editor();
            int16_t *stored_rate=second?&amb_edit_second()->rate:&l->base[P_LRATE];
            int rate=*stored_rate;
            int bars=amb_bar_rate(rate);
            if(ambr.bank && (knob==3 || (knob==2 && rate<AMB_RANDOM_BARS)))return;
            expression[ambr.edit_layer].lfo_edit|=1u<<amb_second_editor();
            if(ambr.bank && knob==0){
                int mode=bars?2:rate>=AMB_RANDOM_HZ?1:0;
                int next=clamp(mode+delta,0,2);
                if(mode==next)return;
                if(next==2)*stored_rate=AMB_RANDOM_BARS|3; /* 1 to 4 bars */
                else if(next==1){
                    int center=mode==0 && rate>=0?rate:48;
                    *stored_rate=amb_rate_range(clamp(center-12,0,127),clamp(center+12,0,127));
                }else *stored_rate=bars?-3:amb_cycle_rate(rate,amb_edit_random(),ambr.edit_layer);
                amb_base_revision[ambr.edit_layer]++;
                amb_remember_edit(ROUTE_COUNT);
            }else if(rate>=AMB_RANDOM_BARS && (knob==1 || (ambr.bank && knob==2))){
                int lo=amb_rate_min(rate),hi=amb_rate_max(rate),limit=bars?AMB_MAX_BARS-1:127;
                if(!ambr.bank){int shift=clamp(delta,-lo,limit-hi);lo+=shift;hi+=shift;}
                else if(knob==1)lo=clamp(lo+delta,0,hi);
                else hi=clamp(hi+delta,lo,limit);
                *stored_rate=(bars?AMB_RANDOM_BARS:AMB_RANDOM_HZ)|(lo<<7)|hi;
                amb_base_revision[ambr.edit_layer]++;
                amb_remember_edit(amb_param_route(P_LRATE));
            }else if(second && knob<2){
                unsigned param=knob?P_LRATE:P_LWAVE;
                int changed=param_turn(amb_param_desc(l,param),knob?rate:amb_edit_second()->wave,delta);
                if(knob)*stored_rate=changed;else amb_edit_second()->wave=changed;
            }else if(knob==0)id=P_LWAVE;
            else if(knob==1)id=P_LRATE;
            else if(knob==2){
                uint8_t *depth=second?&amb_edit_second()->depth:&l->lfo_depth;
                *depth=clamp(*depth+delta*2,0,100);
                amb_remember_edit(ROUTE_COUNT);
            }
            else *amb_dest_ptr(l)=amb_route_turn(l,delta);
        } else if(ambr.page==4) {
            if(amb_arp_active(l) && (ambr.bank || knob)){
                unsigned k=ambr.edit_layer;
                amb_arp_t *a=&amb_controls.arp[k];
                uint8_t *field;int limit;
                if(ambr.bank){
                    field=knob==0?&a->source:knob==1?&a->layer_time:knob==2?&a->gate:&a->order;
                    limit=knob==0?2:knob==1?1:knob==2?10:ARP_ORDERS-1;
                }else{
                    field=knob==1?(a->layer_time?&a->layer_time:&l->speed):knob==2?&a->order:&a->spread;
                    limit=knob==3?2:knob==2?ARP_ORDERS-1:field==&a->layer_time?1:3;
                }
                ambr.loading=1;
                if(field==&a->gate)*field=clamp((int)(amb_arp_gate(a)/10)+delta,1,10);
                else {
                    unsigned next=clamp(*field+delta,0,limit);
                    if(next!=*field){
                        if(field==&a->source)memset(&melody_pass[k],0,sizeof melody_pass[k]);
                        else melody_pass[k].arp.position=0;
                        *field=next;
                        if(field==&l->speed || field==&a->layer_time)memset(ambr.recent[k],0,16);
                    }
                }
                static const uint8_t routes[]={ROUTE_MODE,ROUTE_SPEED,ROUTE_ARP_ORDER,ROUTE_ARP_RANGE,
                    ROUTE_ARP_SOURCE,ROUTE_ARP_TIMING,ROUTE_ARP_GATE,ROUTE_ARP_ORDER};
                amb_remember_edit(field==&a->layer_time?ROUTE_ARP_TIMING:routes[4*!!ambr.bank+knob]);
                ambr.loading=0;ambr.dirty=1;return;
            }
            if(amb_melody_editor()){
                unsigned k=ambr.edit_layer,old=amb_controls.melody[k];
                int source=ambr.bank==2;
                unsigned mode=source?amb_source_mode(k):amb_melody_mode(k);
                if(!knob || mode==4){
                    ambr.loading=1;
                    unsigned next;
                    if(!knob){
                        next=clamp((int)mode+delta,0,source?3:4);
                        if(next!=mode){
                            memset(&melody_pass[k],0,sizeof melody_pass[k]);
                            amb_controls.manual_arp[k].enabled=source?1+!!next:next==4;
                            amb_controls.melody[k]=(old&~3u)|(next&3);
                        }
                        amb_remember_edit(source?ROUTE_COUNT:ROUTE_MELODY_MODE);
                    }else{
                        uint8_t *field=knob==1?&amb_controls.manual_arp[k].style:knob==2?&amb_controls.manual_arp[k].order:&amb_controls.manual_arp[k].amount;
                        *field=clamp(*field+delta,0,knob==1?1:knob==2?ARP_ORDERS-1:2);
                        amb_remember_edit(knob==1?ROUTE_ARP_STYLE:knob==2?ROUTE_ARP_ORDER:amb_controls.manual_arp[k].style?ROUTE_ARP_HITS:ROUTE_ARP_RANGE);
                    }
                    manual_run[k].left=0;
                    ambr.loading=0;ambr.dirty=1;return;
                }
                if(knob>2 || (knob==2 && !(mode&1)))return;
                amb_remember_edit(ROUTE_COUNT);
                unsigned shift=knob==2?4:knob*2,mask=knob==2?7:3;
                unsigned next=clamp((int)((old>>shift)&mask)+delta,0,mask);
                unsigned value=(old&~(mask<<shift))|(next<<shift);
                if(value!=old){
                    ambr.loading=1;
                    if(knob!=2)memset(&melody_pass[k],0,sizeof melody_pass[k]);
                    amb_controls.melody[k]=value;
                    ambr.loading=0;
                }
                ambr.dirty=1;return;
            }
            id=amb_pattern_param(l,knob);
            if(!l->generated)amb_manual_knob(l,knob,delta);
            else if(l->role==4) {
                static const uint8_t routes[]={ROUTE_DENSITY,ROUTE_SWING,ROUTE_FILL,ROUTE_MUTATE};
                uint8_t *v0=knob==0?&l->density:knob==1?&l->swing:knob==2?&l->fill:&l->mutation;
                *v0=(uint8_t)clamp(*v0+delta*2,0,100);
                amb_remember_edit(routes[knob]);
            } else if(knob==0){
                unsigned old=l->mode,skip=l->role!=0 && amb_pitched(l);
                unsigned selected=amb_wrap((int)(old-(old==AMB_ARP && skip))+delta,
                    (l->role==0?6u:5u)+amb_pitched(l));
                ambr.loading=1;
                l->mode=(uint8_t)(selected+(skip && selected==AMB_CHANT));
                if(old==AMB_ARP || l->mode==AMB_ARP){
                    garden_cancel(ambr.edit_layer);amb_release(ambr.edit_layer);
                    memset(&melody_pass[ambr.edit_layer],0,sizeof melody_pass[0]);
                    memset(ambr.recent[ambr.edit_layer],0,16);ambr.recent_valid[ambr.edit_layer]=0;
                }
                ambr.loading=0;
                amb_remember_edit(ROUTE_MODE);
                ambr.grid_cue[ambr.edit_layer]=(amb_grid_cue_t){0};
            } else if(!id){
                static const uint8_t routes[]={ROUTE_MODE,ROUTE_SPEED,ROUTE_DENSITY,ROUTE_FOLLOW};
                uint8_t *v0=knob==1?&l->speed:knob==2?&l->density:&l->follow;
                *v0=(uint8_t)clamp(*v0+delta*(knob==1?1:2),0,knob==1?3:100);
                amb_remember_edit(routes[knob]);
            }
        } else if(ambr.page==6){
            amb_eq_control(knob,delta,0,0);
        } else if(ambr.page==5) {
            if(ambr.fx==5){
                int8_t *value=&amb.grain[ambr.edit_layer][knob];
                int before=*value;
                *value=(int8_t)clamp(before+delta*(knob==2?1:2),knob==2?-12:0,knob==2?12:100);
                amb_remember_edit(ROUTE_GRAIN+knob);
            }else if(ambr.fx==2 && knob==3){
                int before=amb.global[G_DTYPE];
                amb.global[G_DTYPE]=param_turn(&GP[G_DTYPE],before,delta);
                amb_remember_edit(ROUTE_DELAY_TYPE);
            }else id=amb_fx_id(l,knob);
        }
        if(id){
            int before=l->base[id];
            if(l->engine==ENGI_AMB_SAMPLE && id==P_E0){
                int pos=clamp((int)amb_sample_position(before)+delta,0,NELEM(amb_sample_choices)-1);
                l->base[id]=amb_sample_choices[pos];
            }else l->base[id]=(int16_t)param_turn(amb_param_desc(l,id),before,delta);
            if(id==P_DIST)expression[ambr.edit_layer].touched|=1u<<EX_DRIVE;
            if(id==P_GLIDE)expression[ambr.edit_layer].glide_edit=1;
            amb_remember_edit(amb_param_route(id));
        }
    } else if(ambr.view==2) {
        if(ambr.page==5)return;
        if(ambr.page==7){
            if(timing_tab==TIMING_HANDOFFS){
                if(!knob)amb.release_ms=(uint16_t)clamp((int)amb.release_ms+delta*250,250,AMB_MAX_TAIL_MS);
                if(knob==1 && amb_crossfade()!=(delta>0))amb_controls.walk[5]^=1;
                if(knob==2){
                    if(delta>0){amb_controls.walk[5]|=2;journey.written=15;}
                    else amb_controls.walk[5]&=~2u;
                }
                if(knob==3)amb_fx_switch(delta>0);
                ambr.dirty=1;
            }else amb_walk_adjust(knob,delta);
            return;
        }
        if(ambr.page==6){amb_journey_adjust(knob,delta);return;}
        if(ambr.page==0) amb.evolve[knob]=(uint8_t)clamp(amb.evolve[knob]+delta*3,0,100);
        else if(ambr.page==1) {
            unsigned old_key=amb.key,old_pool=amb_pool();
            if(knob==0) amb.key=(uint8_t)amb_wrap(amb.key+delta,12);
            else if(knob==1){amb.scale=(uint8_t)amb_wrap(amb.scale+delta,4);amb.layer[0].reserved=amb.layer[1].reserved=0;}
            else if(knob==2){
                if(amb_tempo_locked())amb_say("Tempo follows clock");
                else amb.global[G_BPM]=(int16_t)clamp(amb.global[G_BPM]+delta,40,140);
            }else{
#ifdef SYM_DEVICE
                if(syncAdvance>=0)amb_say("Detach in Symbiosis");
                else
#endif
                if(song.playing || midi_clock.armed)amb_say("Stop to change clock");
                else amb_clock_request=clamp(amb_clock_request+delta,0,2);
            }
            if(knob<2 && (amb.key!=old_key || amb_pool()!=old_pool))amb_revoice();
        } else if(ambr.page==2) {
            ambr.generate_queued=0;
            unsigned cur=knob<3?amb_gen_style(knob):0;
            if(knob<3) {
                ambr.gen_candidate[knob]=(uint8_t)amb_wrap((int)cur+delta,amb_style_count(knob));
                ambr.gen_edit[knob]=1;ambr.gen_time[knob]=fm1_ms;
            } else amb.policy.variation=(uint8_t)clamp(amb.policy.variation+delta*2,0,100);
        } else if(ambr.page==3) {
            if(ambr.fx%5==4){
                if(knob==0)amb_controls.ceiling=clamp(amb_controls.ceiling+delta,-4,2);
                if(knob==1)amb_controls.release=clamp(amb_controls.release+delta,-2,1);
                amb_limiter_settings(amb_controls.ceiling,amb_controls.release);
                ambr.dirty=1;return;
            }
            const param_desc_t *d;id=amb_master_fx[ambr.fx%4][knob];d=&GP[id];
            amb.global[id]=(int16_t)param_turn(d,amb.global[id],delta);
            if(id==G_DFDBK && amb.global[id]>86) amb.global[id]=86;
        } else amb_eq_control(knob,delta,0,0);
    }
    if(ambr.view==1 && id)amb_base_revision[ambr.edit_layer]++;
    ambr.dirty=1;
}
#include "amb_texture_families.h"
/* Keep the displayed recommendation stable until REC. */
static uint8_t amb_auto_sound;
static unsigned amb_sound_count(unsigned role)
{return role==5?NELEM(amb_texture_starts)-1:role==6?NELEM(amb_sample_choices):amb_playable_patch_count(role);}

static unsigned amb_pick_auto_sound(unsigned k,unsigned current)
{
    unsigned role=amb.layer[k].role;
    unsigned chapter=travel.chapter+ambr.step/16;
    int direction=travel.wanted<0?-1:1;
    unsigned best=0,best_cost=5;
    for(unsigned side=0;side<2;side++,direction=-direction){
        unsigned patch=amb_chapter_sound(k,role,direction,chapter,current,travel.previous_sound[k]);
        unsigned engine=role==6?ENGI_AMB_SAMPLE:amb_recipe(role,patch)->engine;
        unsigned cost=0;
        for(unsigned j=0;j<4;j++){
            const amb_layer_t *other=&amb.layer[j];
            if(j!=k && (ambr.solo<0 || ambr.solo==(int)j) && !other->base[P_MUTE] && other->level && other->engine==engine &&
               (role!=6 || other->base[P_E0]==(int)patch))cost++;
        }
        if(cost<best_cost){best=patch;best_cost=cost;}
        if(!cost)break;
    }
    return best;
}
static int amb_sound_picker(void)
{
    return ambr.view==1 && ambr.page==1 && ambr.bank==0;
}
#include "amb_page_presets.h"
static int amb_mic_page(void)
{
    return amb_sound_picker() && amb.layer[ambr.edit_layer].role==6 && amb.layer[ambr.edit_layer].base[P_E0]==AMB_MIC_SOURCE;
}
static void amb_end_capture(void)
{
    int ok=amb_take_finish();amb_capture_page=amb_replace_take=0;
    amb_say(ok?(amb_current_take()->period_q8?"TAKE READY - PITCH MATCHED":"TAKE READY - ROOT C4"):"NO INPUT - TAKE KEPT");
}
#include "amb_compass_controls.h"
static void amb_rec(void)
{
    if(amb_compass_pick()){amb_compass_apply();return;}
    if(ambr.local_preset){amb_apply_page_preset();return;}
    if(ambr.reset_pending){
        unsigned k=ambr.edit_layer;
        ambr.loading=1;amb_sound_change(k);
        memcpy(uta_live[k],uta_reset[k],UTA_CAP);
        amb_copy_layer(k,&amb_reset_piece.layer[k],amb_reset_piece.layer_eq[k],amb_reset_piece.grain[k]);
        if(k==2)amb.layer[k].reserved=amb_reset_piece.layer[k].reserved;
        amb_copy_layer_controls(k,&amb_reset_controls);
        if(!ambr.handoff[k])amb_apply_patch(k);
        amb_travel_rebase(k);ambr.recent_valid[k]=0;ambr.reset_pending=0;ambr.loading=0;
        amb_say("TRACK RESTORED TO LOADED PIECE");return;
    }
    if(amb_melody_editor()){
        unsigned k=ambr.edit_layer;
        ambr.loading=1;
        if(amb_controls.manual_arp[k].enabled){ambr.loading=0;return;}
        for(unsigned i=0;i<16;i++)amb.layer[k].notes[i]=amb_melody_note(k,i);
        amb_controls.melody[k]&=~3u;
        memset(&melody_pass[k],0,sizeof melody_pass[k]);
        ambr.bank=0;ambr.loading=0;amb_say("PHRASE KEPT");return;
    }
    if(amb_generate_page())return;
    if(ambr.view==3) {amb_save();return;}
    if(ambr.view==1 && ambr.page==4) {
        amb_layer_t *l=&amb.layer[ambr.edit_layer];
        if(!ambr.recording && l->generated && l->role!=4){
            ambr.loading=1;amb_capture_generated(ambr.edit_layer);
            if(amb_arp_active(l)){
                if(amb_controls.arp[ambr.edit_layer].layer_time)l->speed=0;
                memset(&melody_pass[ambr.edit_layer],0,sizeof melody_pass[0]);ambr.bank=0;
            }
            l->generated=0;ambr.loading=0;
        }
        journey.written&=~(1u<<ambr.edit_layer);
        ambr.recording=!ambr.recording;l->generated=0;ambr.dirty=1;
        amb_say(!ambr.recording?"RECORDING STOPPED":"STEP ENTRY ACTIVE");return;
    }
    if(ambr.piece_preview!=255) {
        if(amb_pending_ready && recall_bars)return;
        unsigned p=ambr.piece_preview;ambr.preset_position=(uint8_t)p;
        if(p<AMB_SCENE_COUNT){
            amb_pending_ready=0;amb_stage_factory(p);
            /* These listening pieces reopen on the take they were written for.
             * The other generative factory arrangements draw a fresh seed. */
            if(p!=AMB_SCENE_INN && p<AMB_SCENE_BLUE_PLATFORM)amb_pending.policy.seed=amb_hash(amb_pending.policy.seed+fm1_ms+0x9e3779b9u*(++ambr.factory_take));
            if(song.playing)amb_queue_recall();
            else amb_start_factory(p);
        }else amb_recall(p-AMB_SCENE_COUNT);
        ambr.piece_preview=255;return;
    }
    if(amb_mic_page() && ambr.proposal==255 && !amb_pending_ready){
        if(amb_capture_page){amb_end_capture();return;}
        if(amb_current_take()->length && !amb_replace_take){
            amb_replace_take=1;amb_say("REPLACE CURRENT TAKE?");return;
        }
        amb_replace_take=0;amb_take_start();amb_input_seen=0;amb_input_ms=fm1_ms;amb_capture_page=1;
        amb_say("CAPTURE STARTED");return;
    }
    if(ambr.proposal==255) {if(amb_pending_ready){if(amb_cancel_recall())amb_say("QUEUED RECALL CANCELLED");}else if(ambr.chord_q!=255){ambr.chord_q=255;amb_say("QUEUED CHORD CANCELLED");}return;}

    if(ambr.view==1 && ambr.page==0) {
        ambr.loading=1;
        amb_replace_role(ambr.edit_layer,ambr.proposal,0);
        ambr.loading=0;
    } else if(amb_sound_picker()){
        amb_layer_t *l=&amb.layer[ambr.edit_layer];
        unsigned patch=ambr.proposal==amb_sound_count(l->role)?amb_auto_sound:amb_sound_from_browser(l->role,ambr.proposal);
        amb_patch(ambr.edit_layer,l->role,patch);
    } else if(ambr.view==0 || (ambr.view==2 && ambr.page==0)) {
        if(song.playing) ambr.chord_q=ambr.proposal;
        else {amb.chord=ambr.proposal;amb_revoice();}
    }
    if(amb_sound_picker())amb_travel_rebase(ambr.edit_layer);
    ambr.proposal=255;ambr.dirty=1;
}
static void amb_turn_proposal(int delta,int groups)
{
    if(amb_sound_picker()){
        const amb_layer_t *l=&amb.layer[ambr.edit_layer];
        unsigned current=l->role==6?(l->base[P_E0]):l->patch;
        unsigned count=amb_sound_count(l->role);
        unsigned position=amb_browser_position(l->role,current);
        unsigned from=ambr.proposal==255?position:ambr.proposal;
        unsigned next=groups?amb_group_jump(amb_picker_sounds[l->role],from,delta,1):
            amb_wrap((int)from+delta,count+1);
        if(next==count)amb_auto_sound=amb_pick_auto_sound(ambr.edit_layer,current);
        ambr.proposal=(next==position)?255:(uint8_t)next;
    }else if(ambr.view==1 && ambr.page==0) {
        unsigned cur=ambr.proposal==255?amb.layer[ambr.edit_layer].role:ambr.proposal;
        ambr.proposal=(uint8_t)amb_wrap((int)cur+delta,NELEM(AMB_ROLE));
        if(ambr.proposal==amb.layer[ambr.edit_layer].role) ambr.proposal=255;
    } else if(ambr.view==0 || (ambr.view==2 && ambr.page==0)) {
        unsigned cur=ambr.proposal==255?amb.chord:ambr.proposal;
        ambr.proposal=(uint8_t)amb_wrap((int)cur+delta,7);
        if(ambr.proposal==amb.chord) ambr.proposal=255;
    }
}
static void amb_browse_proposal(int delta)
{
    amb_turn_proposal(delta,0);
}
static unsigned amb_help_pages(unsigned *control);
static int amb_help_paragraph(int y,char *text,int limit,char **rest);
static __attribute__((noinline)) int amb_proposing(void)
{
    return ambr.evolve_open || ambr.local_preset || ambr.proposal!=255 ||
           ambr.reset_pending || ambr.piece_preview!=255;
}

static void amb_toggle_layer_stop(unsigned k)
{
    unsigned bit=1u<<k;
    ensemble_stop_mask^=bit;
    if(ensemble_stop_mask&bit){
        manual_run[k].left=0;
        amb_release(k);
        panic_req|=bit | (ambr.fade_slot[k]?(1u<<ambr.fade_slot[k]):0);
    }else ambr.foundation_pending[k]=1;
}

static void amb_input(void)
{
    amb_session_tick(song.playing,fm1_ms);
    if(amb_capture_page){
        if(take_rec.frames!=amb_input_seen){amb_input_seen=take_rec.frames;amb_input_ms=fm1_ms;}
        if(!take_rec.running || fm1_ms-amb_input_ms>(amb_input_seen?750u:10000u))amb_end_capture();
    }
    if(amb_save_slot && !song.playing)amb_commit_snapshot();
    uint32_t released,pressed=fm1_input_edges(&released),notes=fm1_input_note_edges();
    unsigned b,k; int sel=panel_enc(EN_SELECT),algo=panel_enc(EN_ALGO),pre=panel_enc(EN_PRESET);
    unsigned home=(fm1_in.buttons>>panel.btn[B_HOME])&1u,play=(fm1_in.buttons>>panel.btn[B_PLAY])&1u;
    static uint8_t home0,play0;
    for(k=0;k<3;k++)if(ambr.gen_edit[k]){
        if(fm1_ms-ambr.gen_time[k]<90u)continue;
        ambr.gen_edit[k]=0;ambr.dirty=1;
        amb_policy_choose(&amb.policy,k,ambr.gen_candidate[k],song.playing);
        if(k==1 && ambr.gen_candidate[k]==AMB_COUNTERPOINT && amb_generate_page()){
            unsigned count=0;
            for(unsigned i=0;i<4;i++)count+=cp_eligible(i) && amb.layer[i].generated;
            if(!count)amb_say("PRESETS for Counterpoint Auto");
        }
    }
    uint32_t activity=pressed|released|
        ((uint32_t)(sel!=0)<<(NB+EN_SELECT))|
        ((uint32_t)(algo!=0)<<(NB+EN_ALGO))|
        ((uint32_t)(pre!=0)<<(NB+EN_PRESET));
    int deltas[4];
    for(k=0;k<4;k++){
        deltas[k]=panel_enc(EN_K1+k);
        if(deltas[k])activity|=1u<<(NB+EN_K1+k);
    }
    amb_control_activity(activity);
    if(home!=home0)ambr.dirty=1;
    if(!home)ambr.master_clutch=0;
    if(home && !home0)ambr.home_used=ambr.master_clutch;
    if(play && !play0) {
        ambr.play_t=fm1_ms;ambr.play_used=0;
        if(home && !ambr.view && !ambr.help && !ambr.zen && ambr.piece_preview==255){
            ambr.home_used=ambr.play_used=1;
            if(ambr.target){
                unsigned layer=ambr.target-1,bit=1u<<layer,locks=amb_sound_locks()^bit;
                ambr.loading=1;
                amb.layer[3].reserved=(uint8_t)(locks?0xa0u|locks:0);
                // Discard any queued swap for this layer, including on unlock.
                travel.guarded_layers|=bit;travel.pending_layers&=~bit;
                amb_travel_rebase(layer);
                ambr.loading=0;
                amb_say(locks&bit?"SOUND LOCKED":"SOUND UNLOCKED");
            }else amb_say("MASTER HAS NO LAYER LOCK");
        }
    }
    if(algo && !home && ambr.zen)amb_auto_reset();else {
#ifdef SYM_DEVICE
        if(!sy_hold)
#endif
        amb_auto_tick();
    }
    if(play && !ambr.play_used && fm1_ms-ambr.play_t>=800u) {
        ambr.panic=1;transport_req=2;ambr.play_used=1;amb_say("PANIC - OUTPUT FADING");
    }
    if(!play && play0 && !ambr.play_used) {
        if(!song.playing && !ambr.train_session_seed)
            ambr.train_session_seed=fm1_ticks()|1u;
        ambr.panic=0;transport_req=(song.playing || midi_clock.armed)?2:1;ambr.dirty=1;
    }
    /* Help remembers its underlying page. Consume encoder events while
     * reading it, including the frame that closes the overlay. */
    if((home && (pressed&(1u<<panel.btn[B_EDIT]))) || ambr.help){
        if(home && (pressed&(1u<<panel.btn[B_EDIT]))){ambr.help=!ambr.help;ambr.home_used=1;}
        else if(!home && home0 && !ambr.home_used)ambr.help=0;
        else if(sel)ambr.help=(uint8_t)(1+amb_wrap(ambr.help-1+sel,amb_help_pages(0)));
        home0=(uint8_t)home;play0=(uint8_t)play;ambr.dirty|=(sel!=0 || pressed!=0 || !ambr.help);
        amb_arp_keyboard(0);kb_mask=perf_mask=0;song.rec=0;song.grid=2;return;
    }
    if(uta_edit && home && (pressed&(1u<<panel.btn[B_LFO]))){
        ambr.home_used=1;
        if(uta_form && uta_applied(uta_edit-1)){
            amb_remember_edit(ROUTE_HOLD);uta_edit=0;
        }
    }
    if(uta_edit){
        unsigned layer=uta_edit-1;
        if(!amb_uta(&amb.layer[layer]) || (!home && home0 && !ambr.home_used)){
            if(amb_uta(&amb.layer[layer]) && uta_draft_state(layer)!=UTA_CURRENT)uta_open(layer);
            else uta_edit=0;
            ambr.home_used=1;
        }else if(pressed&(1u<<panel.btn[B_EDIT])){
            uta_edit=0;ambr.bank=1;ambr.detail=0;
        }else if(pressed&(1u<<panel.btn[B_REC]))uta_accept(layer);
        else{
            if(deltas[2] && (deltas[2]&1)){
                uta_language=uta_language==LG_ES?LG_JA:LG_ES;
                uta_phrase=255;
            }
            if(deltas[1]){
                unsigned form=amb_wrap((int)uta_form_index()+deltas[1],3);
                if(form!=uta_form_index())uta_words=uta_language;
                uta_form=form==2?UTA_DRIFT:form==1?(uta_form==UTA_SONG2?UTA_SONG2:UTA_SONG1):UTA_TEXT;
            }
            if(pre)uta_choose_phrase(layer,pre);
            if(pre || deltas[1]){uta_browse_line=-1;uta_draft_hold=uta_applied(layer)?uta_hold[layer]:0;}
            if(uta_form){
                if(sel){
                    unsigned now=uta_current_line(layer);
                    int row=clamp(uta_read_line(now)+sel,0,uta_last_readable(now));
                    uta_browse_line=row==(int)now?-1:row;
                }
                if(deltas[3] && !ambr.handoff[layer]){
                    uta_draft_hold=deltas[3]>0;
                    if(uta_applied(layer))uta_hold[layer]=uta_draft_hold;
                }
            }else{
                uta_cursor=(uint8_t)clamp((int)uta_cursor+sel,0,UTA_CAP-2);
                if(deltas[0])uta_letter(deltas[0]);
                if(pressed&(1u<<panel.btn[B_OCTDN])){
                    for(unsigned i=uta_cursor;i<UTA_CAP-2;i++)uta_draft[i]=uta_draft[i+1];
                    uta_draft[UTA_CAP-2]=' ';
                }
                if(pressed&(1u<<panel.btn[B_OCTUP])){
                    for(unsigned i=UTA_CAP-2;i>uta_cursor;i--)uta_draft[i]=uta_draft[i-1];
                    uta_draft[uta_cursor]=' ';
                }
            }
        }
        ambr.dirty|=activity!=0 || !uta_edit;home0=(uint8_t)home;play0=(uint8_t)play;return;
    }
    if(home && algo && !ambr.zen && !ambr.evolve_open &&
       (amb_compass_page() || (!ambr.view && !ambr.target)) && ambr.piece_preview==255 &&
       !ambr.reset_pending && !ambr.local_preset && !explore_open()){
        ambr.home_used=1;
        if(travel.jump || recall_bar || amb_pending_ready || ambr.generate_queued || ambr.chord_q!=255){
            amb_say("Change still pending");algo=0;
        }else{
            /* The opening turn only enters Explore. Follow Now until K1 or K2 moves. */
            if(!travel.aim.left)travel.aim.arrived=2;
            ambr.proposal=EXPLORE_PICK;
        }
    }
    if(explore_open()){
        if(home && (deltas[0] || deltas[1] || algo))ambr.home_used=1;
        explore_input(deltas[0],deltas[1],pressed,!home && home0 && !ambr.home_used);
        ambr.dirty|=activity!=0;home0=home;play0=play;return;
    }
    if(home && algo && !ambr.view && ambr.target && !ambr.zen && !ambr.evolve_queued && !ambr.evolve_open){
        ambr.evolve_layer=ambr.target-1;ambr.evolve_open=1;ambr.home_used=1;
        ambr.evolve_mode=0;
        unsigned seat=ambr.evolve_layer;
        ambr.evolve_serial=role_serial+travel.focused_role[seat];
        ambr.evolve_chapter=travel.chapter>travel.focused_chapter[seat]?travel.chapter:travel.focused_chapter[seat];
        ambr.evolve_previous=travel.previous_sound[seat];
        int move=travel.direction;
        ambr.evolve_direction=move<0?-1:1;
        amb_evolution_preview();
        ambr.evolve_roles[0]=ambr.evolve_role;ambr.evolve_sounds[0]=ambr.evolve_patch;
        if(!amb_role_proposal(seat,amb_hash(amb.policy.seed+ambr.evolve_serial+1),
                              &ambr.evolve_roles[1],&ambr.evolve_sounds[1]))ambr.evolve_roles[1]=255;
        ambr.piece_preview=ambr.proposal=255;algo=0;
    }
    if(ambr.evolve_open){
        if(!home && home0 && !ambr.home_used){ambr.evolve_open=0;ambr.evolve_queued=0;}
        if(algo && !ambr.evolve_queued){
            ambr.evolve_mode=algo>0;
            ambr.evolve_role=ambr.evolve_roles[ambr.evolve_mode];
            ambr.evolve_patch=ambr.evolve_sounds[ambr.evolve_mode];
        }
        if((pressed&(1u<<panel.btn[B_REC])) && ambr.evolve_role<8){
            ambr.evolve_queued=1;
            if(!song.playing)amb_commit_evolution();
        }
        if(ambr.evolve_queued && !song.playing)amb_commit_evolution();
        ambr.dirty=1;home0=home;play0=play;return;
    }
    /* A SELECT turn that dismisses a voicing or exits a pending operation
     * belongs to that operation. Keep recording and replace prompts intact. */
    int can_jump_sound=amb_sound_picker() && !ambr.local_preset && !ambr.reset_pending &&
        !amb_capture_page && !amb_replace_take;
    if(amb_generate_page() && ambr.local_preset>AMB_ALL_GENERATE && sel){pre+=sel;sel=0;}
    if((pressed & ~(1u<<panel.btn[B_HOME] | 1u<<panel.btn[B_REC] | 1u<<panel.btn[B_PLAY])) || sel || algo)ambr.local_preset=0;
    if(ambr.view)ambr.zen=0;
    if(home && sel) {
        ambr.home_used=1;
        if(ambr.view==1) {ambr.edit_layer=(uint8_t)amb_wrap(ambr.edit_layer+sel,4);ambr.bank=ambr.detail=0;song.sel=ambr.edit_layer;ambr.proposal=255;ambr.dirty=1;}
        sel=0;
    }
    if(!home && home0 && !ambr.home_used) {
        /* Dismiss a proposal in its own page before HOME navigates away. */
        if(ambr.proposal!=255 || ambr.local_preset || ambr.reset_pending){
            ambr.local_preset=ambr.reset_pending=ambr.overwrite=0;
            ambr.proposal=255;ambr.dirty=1;
        }else{
            ambr.zen=0;
            ambr.view=0;ambr.recording=0;ambr.reset_pending=0;ambr.overwrite=0;amb_cancel_recall();
            if(ambr.target){ambr.edit_layer=ambr.target-1;song.sel=ambr.edit_layer;}ambr.proposal=ambr.piece_preview=255;ambr.dirty=1;
        }
    }
    home0=(uint8_t)home;play0=(uint8_t)play;
    for(b=0;b<NB;b++) if((pressed>>panel.btn[b])&1u) {
        if(b==B_HOME || b==B_PLAY) continue;
        if(home && b==B_ARP){
            ambr.home_used=1;ambr.zen=!ambr.zen;ambr.view=0;ambr.proposal=ambr.piece_preview=255;
            ambr.recording=ambr.reset_pending=ambr.overwrite=0;ambr.dirty=1;
        }else if(ambr.zen && b==B_SCL && !home){
            ambr.zen_scene=ambr.zen_scene==ZEN_TRAIN?ZEN_CONTOUR:
                ambr.zen_scene==ZEN_CONTOUR?ZEN_COMPASS:
                ambr.zen_scene==ZEN_COMPASS?ZEN_AFTERGLOW:ZEN_TRAIN;
            ambr.dirty=1;
        }else if(home && b==B_GLO && !ambr.view){
            ambr.home_used=1;
            amb_walk_clock(amb_walk_unit(),!amb_walk_value(0));
            amb_say(amb_walk_value(0)?"Auto: On":"Auto: Off");
        }else if(home && b==B_FX){
            ambr.home_used=1;amb_monitor_requested^=1;
            amb_say(amb_monitor_requested?"ALL FX BYPASSED":"EFFECTS ON");
        }else if(home && b==B_LFO && (ambr.view==1 || (ambr.view==0 && ambr.target))){
            if(ambr.view==0){ambr.edit_layer=ambr.target-1;ambr.view=1;}
            unsigned saved=ambr.last_edit_route[ambr.edit_layer];
            amb_layer_t *l=&amb.layer[ambr.edit_layer];
            ambr.home_used=1;ambr.reset_pending=ambr.recording=0;ambr.bank=0;ambr.page=3;
            ambr.proposal=ambr.piece_preview=255;
            if(!saved)amb_say("NO RECENT LAYER CONTROL");
            else if(saved>ROUTE_COUNT || !amb_route_name(l,saved-1))amb_say("THIS CONTROL CANNOT USE LFO");
            else {
                unsigned k=ambr.edit_layer;
                amb_lfo_page[k]=amb_next_link[k];
                amb_next_link[k]^=1;
                *amb_dest_ptr(l)=(uint8_t)(saved-1);
                amb_say(amb_lfo_page[k]?"LFO 2: ":"LFO 1: ");
                str_cpy(ambr.notice+7,amb_route_name(l,saved-1),sizeof ambr.notice-7);
            }
        }else if(!home && b==B_EDIT && (ambr.view==4 || amb_reply_page())){
            ambr.view=amb_reply_page()?4:5;
        }else if(!home && b==B_SCL && amb_reply_page()){
            ambr.view=4;
        }else if((home && b==B_SEQ) || (b==B_SCL && (ambr.view==0 || ambr.view==4))){
            ambr.view=ambr.view==4?0:4;ambr.home_used=(uint8_t)home;
            ambr.proposal=ambr.piece_preview=255;ambr.reset_pending=ambr.recording=ambr.overwrite=0;
            for(k=0;k<4;k++)trk[k].peak=0;
        }else if(home && (b==B_OCTDN || b==B_OCTUP)) {
            ambr.home_used=1;
            unsigned target=b==B_OCTDN && ambr.view==1?ambr.edit_layer+1:ambr.target;
            if(target) {
                k=target-1;
                if(b==B_OCTDN){amb.layer[k].base[P_MUTE]=!amb.layer[k].base[P_MUTE];amb_say(amb.layer[k].base[P_MUTE]?"LAYER MUTED":"LAYER ON");if(amb.layer[k].base[P_MUTE])amb_release(k);else ambr.foundation_pending[k]=(uint8_t)(amb.layer[k].role<2 || amb.layer[k].role==5);}
                else {unsigned j;ambr.solo=ambr.solo==(int)k?-1:(int8_t)k;amb.layer[0].solo_plus1=(uint8_t)(ambr.solo+1);
                    for(j=0;j<4;j++)if(ambr.solo>=0 && j!=(unsigned)ambr.solo)amb_release(j);
                    else ambr.foundation_pending[j]=(uint8_t)(amb.layer[j].role<2 || amb.layer[j].role==5);
                }
            }
        } else if(home && b==B_SAVE && ambr.view==1 && ambr.page==0){
            ambr.home_used=1;ambr.reset_pending=1;ambr.proposal=255;
        } else if(b==B_EDIT) {
            if(ambr.view==2 && ambr.page>=6){ambr.proposal=255;ambr.page=ambr.page==6?7:6;timing_tab=0;}
            else if(ambr.view==1 && ambr.page==0){ambr.reset_pending=0;ambr.proposal=255;ambr.page=1;ambr.bank=0;ambr.detail=0;}
            else if(ambr.view==1 && ambr.page==1){
                ambr.proposal=255;ambr.detail=0;
                if(!ambr.bank && amb_uta(&amb.layer[ambr.edit_layer]))uta_open(ambr.edit_layer);
                else ambr.bank=!ambr.bank;
            }
            else if(ambr.view==1 && ambr.page==3){ambr.local_preset=0;ambr.bank=!ambr.bank;}
            else if(ambr.view==1 && ambr.page==4){
                const amb_layer_t *l=&amb.layer[ambr.edit_layer];
                if(amb_melody_layer(l) || amb_arp_active(l)){ambr.bank=!ambr.bank;ambr.recording=0;}
            }
            else {ambr.view=ambr.target?1:2;ambr.page=ambr.target?0:3;if(!ambr.target)ambr.fx%=5;ambr.bank=0;ambr.detail=0;ambr.proposal=ambr.piece_preview=255;}
        } else if(b==B_GLO) {ambr.view=2;ambr.page=amb_global_order[0];ambr.recording=0;ambr.reset_pending=0;ambr.proposal=ambr.piece_preview=255;}
        else if(b==B_SCL) {
            if(ambr.view==1 || ambr.view==2) {ambr.reset_pending=0;ambr.page=ambr.view==1?(uint8_t)((ambr.page+1)%7):amb_global_order[(amb_global_index(ambr.page)+1)%NELEM(amb_global_order)];if(ambr.view==2 && ambr.page==3)ambr.fx%=5;ambr.recording=0;ambr.bank=0;ambr.detail=0;ambr.proposal=255;}
        } else if(b==B_SAVE && amb_generate_page()){
            ambr.local_preset=AMB_ALL_GENERATE+1;ambr.overwrite=0;
        } else if(b==B_SAVE) {ambr.reset_pending=0;ambr.view=3;amb_slot_edit(0);ambr.recording=0;ambr.proposal=ambr.piece_preview=255;}
        else if(home && b==B_REC && !ambr.view && !ambr.zen && !amb_proposing()){
            ambr.home_used=1;
            if(ambr.target)amb_toggle_layer_stop(ambr.target-1);
            else amb_say("SELECT A LAYER");
        }
        else if(b==B_REC && ambr.view==4 && ambr.piece_preview==255 && ambr.proposal==255){
            amb_toggle_layer_stop(ensemble_row);
        }else if(b==B_REC && !amb_reply_page()) amb_rec();
        else if(b==B_ARP && ambr.view==1 && ambr.page==4){
            amb_layer_t *l=&amb.layer[ambr.edit_layer];
            if(!ambr.bank && !l->generated && l->role!=4){
                l->notes[ambr.cursor]=0;amb_say("SELECTED STEP CLEARED");
            }
        }
        else if(b==B_OCTDN || b==B_OCTUP){
            if(song.playing || ambr.view==0 || ambr.view==4)amb_queue_octave(b==B_OCTUP?1:-1);
            else song.octave=(int8_t)clamp(song.octave+(b==B_OCTUP?1:-1),-3,3);
        }
        else if(b==B_ENV || b==B_LFO || b==B_SEQ || b==B_FX || b==B_ARP) {
            if(b==B_FX && ambr.view==2){
                ambr.page=3;ambr.fx%=5;ambr.bank=0;ambr.proposal=ambr.piece_preview=255;
            }else if(b==B_SEQ && ambr.view==1 && ambr.page==4)amb_set_generated(ambr.edit_layer,!amb.layer[ambr.edit_layer].generated);
            else if(b==B_LFO && ambr.view==1 && ambr.page==3){
                amb_lfo_page[ambr.edit_layer]^=1;ambr.bank=0;ambr.local_preset=0;
            }else if(ambr.target) {ambr.reset_pending=0;ambr.recording=0;ambr.view=1;ambr.bank=0;ambr.page=b==B_ENV?2:b==B_LFO?3:b==B_FX?5:4;ambr.proposal=ambr.piece_preview=255;}
        }
        ambr.dirty=1;
    }
    if(sel) {
        ambr.reset_pending=0;
        if(ambr.piece_preview!=255) ambr.piece_preview=(uint8_t)amb_turn_piece(ambr.piece_preview,sel,1);
        else if(can_jump_sound && amb_sound_picker())amb_turn_proposal(sel,1);
        else if(amb_compass_page() || amb_compass_pick())amb_compass_browse(sel);
        else if(ambr.proposal!=255){ /* The proposal owns this page. */ }
        else if(ambr.view==0) amb_target(amb_wrap(ambr.target+sel,5));
        else if(ambr.view==4 || amb_reply_page())ensemble_row=(uint8_t)amb_wrap(ensemble_row+sel,4);
        else if(ambr.view==3) amb_slot_edit(amb_wrap(ambr.slot+sel,AMB_SLOTS));
        else if(ambr.view==1) {
            amb_layer_t *l=&amb.layer[ambr.edit_layer];
            if(ambr.page==1) {
                if(ambr.bank && l->role==6)ambr.bank=(uint8_t)(1+amb_wrap(ambr.bank-1+sel,2));
                else if(ambr.bank)ambr.detail=(uint8_t)amb_wrap(ambr.detail+sel,3);
            }
            else if(ambr.page==3 && !ambr.bank)*amb_dest_ptr(l)=amb_group_turn(l,sel);
            else if(ambr.page==4) {
                if(amb_melody_editor() && amb_controls.manual_arp[ambr.edit_layer].enabled)
                    ambr.bank=(uint8_t)(1+amb_wrap(ambr.bank-1+sel,2));
                else if(l->role==4) ambr.lane=(uint8_t)amb_wrap(ambr.lane+sel,4);
                else ambr.cursor=(uint8_t)amb_wrap(ambr.cursor+sel,16);
            } else if(ambr.page==5 || ambr.page==6){
                int index=amb_wrap((ambr.page==6?8:ambr.fx)+sel,9);
                ambr.page=index==8?6:5;ambr.fx=index==8?0:index;
            }
        } else if(ambr.view==2) {
            if(ambr.page==0) amb.auto_index=(uint8_t)amb_wrap(amb.auto_index+sel,8);
            else if(ambr.page==3 || ambr.page==4){
                int index=amb_wrap((ambr.page==4?5:ambr.fx)+sel,6);
                ambr.page=index==5?4:3;ambr.fx=index==5?0:index;
            }
            else if(ambr.page==5) amb_theme_turn(sel);
            else if(ambr.page==7)timing_tab=amb_wrap(timing_tab+sel,NELEM(timing_names));
            /* SELECT deliberately inert on GENERATE. */
        }
        ambr.dirty=1;
    }
    if(algo && ambr.piece_preview==255){
        ambr.reset_pending=0;
        if(!ambr.view && ambr.zen){amb_notices.travel=0;amb_landscape_turn(algo);}
        else if(!ambr.view || amb_compass_page())amb_compass_browse(algo);
        else amb_browse_proposal(algo);
        ambr.dirty=1;
    }
    if(pre && amb_local_count()){
        ambr.reset_pending=0;ambr.proposal=255;
        ambr.overwrite=0;
        if(amb_generate_page() && ambr.local_preset>AMB_ALL_GENERATE)
            ambr.local_preset=AMB_ALL_GENERATE+1+amb_wrap(ambr.local_preset-AMB_ALL_GENERATE-1+pre,AMB_USER_GENERATE);
        else ambr.local_preset=1+amb_wrap((ambr.local_preset?ambr.local_preset-1:pre>0?-1:0)+pre,amb_local_count());
        ambr.dirty=1;
    }else if(pre && ambr.view==0 && !(amb_pending_ready && recall_bars)) {
        ambr.reset_pending=0;
        ambr.piece_preview=(uint8_t)amb_next_piece(ambr.piece_preview==255?ambr.preset_position:ambr.piece_preview,pre);
        ambr.proposal=255;ambr.recording=0;ambr.view=0;ambr.dirty=1;
    }
    for(k=0;k<4;k++)if(deltas[k])amb_knob(k,deltas[k]);
    amb_arp_keyboard(notes);
    kb_mask=0;perf_mask=0;perf_solo=0;
    if(ambr.view==0 && ambr.piece_preview==255 && ambr.proposal==255){
        for(k=0;k<27;k++)if((notes>>k)&1u){
            unsigned rel=(53u+k+12u-amb.key)%12u;
            if(rel){unsigned next=amb_pool()^(1u<<rel),count=0,j;for(j=0;j<12;j++)count+=(next>>j)&1u;
                if(count>=3){amb_pool_set(next);amb_revoice();amb_say("SHARED NOTE POOL UPDATED");}
                else amb_say("KEEP AT LEAST THREE NOTES");}
            else amb_say("TONIC STAYS IN NOTE POOL");
        }
    }
    if(ambr.view==1 && ambr.page==4 && ambr.recording) {
        amb_layer_t *l=&amb.layer[ambr.edit_layer];
        for(k=0;k<27;k++) if((notes>>k)&1) {
            if(l->role==4){
                if(key_black(k))continue;
                unsigned at=key_place(k);
                ambr.cursor=(uint8_t)at;
                l->drums[ambr.lane]^=(uint16_t)(1u<<at);
            }else{
                unsigned at=ambr.cursor;
                l->notes[at]=(uint8_t)(53+(int)k+12*song.octave);
                if(!l->velocity[at])l->velocity[at]=88;
            }
            ambr.dirty=1;
        }
        /* Step entry is silent on pitched and drum layers, even during PLAY. */
    }
    song.grid=(ambr.view==0 || ambr.view==4 || amb_reply_page() || (ambr.view==1 && ambr.page==4) || amb_tail_releasing(ambr.edit_layer))?2:0;
    if(!amb_mic_page() || ambr.proposal!=255 || ambr.help){
        take_rec.running=amb_capture_page=amb_replace_take=0;
    }
    song.rec=0;
}
enum { REC_UNAVAILABLE, REC_DIRECT, REC_CONFIRM };
static int amb_rec_action(void)
{
    if(explore_open())return travel.aim.left || travel.aim.arrived?REC_UNAVAILABLE:REC_CONFIRM;
    if(uta_edit)return uta_draft_state(uta_edit-1)==UTA_READY?REC_CONFIRM:REC_UNAVAILABLE;
    if(ambr.evolve_open)return ambr.evolve_role<8 && !ambr.evolve_queued?REC_CONFIRM:REC_UNAVAILABLE;
    if(ambr.local_preset){
        if(amb_generate_page() && ambr.local_preset>AMB_MENU_GENERATE && ambr.local_preset<=AMB_ALL_GENERATE &&
           !amb_recipe_used(amb_user_recipe(ambr.local_preset-1-AMB_MENU_GENERATE)))return REC_UNAVAILABLE;
        return REC_CONFIRM;
    }
    if(ambr.reset_pending || ambr.overwrite || amb_replace_take)return REC_CONFIRM;
    if(amb_generate_page())return REC_UNAVAILABLE;
    if(ambr.view==1 && ambr.page==4)
        return amb_melody_editor() && amb_controls.manual_arp[ambr.edit_layer].enabled?REC_UNAVAILABLE:REC_DIRECT;
    if(ambr.view==3)return amb_save_slot?REC_UNAVAILABLE:REC_DIRECT;
    if(amb_pending_ready || ambr.proposal!=255 || ambr.chord_q!=255 || ambr.piece_preview!=255)return REC_CONFIRM;
    return amb_mic_page() || ambr.view==4?REC_DIRECT:REC_UNAVAILABLE;
}
static int amb_zen_fullscreen(void)
{
    return ambr.zen && !ambr.view && !ambr.help && ambr.piece_preview==255;
}
static void amb_leds(void)
{
    if(amb_zen_fullscreen()){
        for(unsigned k=0;k<FM1_NCOL;k++)
            fm1_led[k]=fm1_led_dim[k]=fm1_led_breath[k]=fm1_led_mid[k]=fm1_led_hi[k]=0;
        return;
    }
    uint8_t lit[FM1_NCOL]={0},dim[FM1_NCOL]={0},breath[FM1_NCOL]={0},hi[FM1_NCOL]={0};unsigned b,k;
    const amb_layer_t *edited=&amb.layer[ambr.edit_layer];
    int pattern=ambr.view==1 && ambr.page==4;
    int pcs[4],nt=amb_chord_tones(amb_pool(),amb.key,amb.chord,pcs);
    const int rec=ambr.help?REC_UNAVAILABLE:amb_rec_action();
    led_pos_init();
    for(b=0;b<NB;b++) {
        int edit_action=ambr.view==4 || amb_reply_page() || (ambr.view==1 && (ambr.page==0 || ambr.page==1 || ambr.page==3 || ambr.page==4)) ||
            (ambr.target?(ambr.view!=1 || ambr.page!=0):(ambr.view!=2 || ambr.page!=3)) || ambr.proposal!=255 || ambr.piece_preview!=255;
        if(pattern)edit_action=amb_melody_layer(edited) || amb_arp_active(edited);
        int action=(b==B_FX && (ambr.view==2 || ((fm1_in.buttons>>panel.btn[B_HOME])&1u))) || b==B_PLAY || (b==B_SAVE && (ambr.view!=3 || ambr.slot || ambr.overwrite)) ||
            (b==B_GLO && (ambr.view!=2 || ambr.page!=amb_global_order[0] || ambr.proposal!=255 || ambr.piece_preview!=255)) ||
            (b==B_EDIT && edit_action) || b==B_OCTDN || b==B_OCTUP ||
            (b==B_HOME && (ambr.target || ambr.view || ambr.proposal!=255 || ambr.piece_preview!=255 || amb_pending_ready)) || (b==B_SCL && ambr.view!=3) ||
            (b==B_REC && rec==REC_DIRECT) || (ambr.target && (b==B_ENV || b==B_LFO || b==B_FX)) || (b==B_SEQ && (ambr.target || pattern)) ||
            (b==B_ARP && (pattern?(!ambr.bank && !edited->generated && edited->role!=4 && edited->notes[ambr.cursor]):ambr.target));
        if(b==B_ARP && (fm1_in.buttons & (1u<<panel.btn[B_HOME])))action=1;
        if(ambr.zen && b==B_HOME)action=1;
        if(ambr.help)action=b==B_HOME || b==B_PLAY;
        if(action) led_put(lit,panel.btn[b],1);
    }
    if(rec==REC_CONFIRM)led_put(breath,panel.btn[B_REC],1);
    for(k=0;k<27;k++) {
        if(ambr.help)break;
        unsigned pc=(53+k+12-amb.key)%12;
        int scale=(amb_pool()>>pc)&1u;
        if(ambr.view==1 && ambr.page==4 && ambr.recording){
            const amb_layer_t *l=&amb.layer[ambr.edit_layer];
            if(l->role==4){
                if(!key_black(k))led_put(l->drums[ambr.lane]&(1u<<key_place(k))?lit:dim,14+k,1);
            }else if(l->notes[ambr.cursor]==53+(int)k+12*song.octave || ((fm1_in.notes>>k)&1u))
                led_put(lit,14+k,1);
            else if(scale)led_put(hi,14+k,1);
            continue;
        }
        if(ambr.view==0 && scale)led_put(hi,14+k,1);
        if(ambr.view==0){int j;
            for(j=0;j<nt;j++)if((53u+k)%12u==(unsigned)pcs[j])led_put(lit,14+k,1);}

        if((fm1_in.notes>>k)&1) led_put(lit,14+k,1);

    }
    if(song.playing) lit[LED_PLAY_GREEN>>3]|=(uint8_t)(1u<<(LED_PLAY_GREEN&7u));
    for(k=0;k<FM1_NCOL;k++) {fm1_led[k]=lit[k];fm1_led_dim[k]=dim[k];fm1_led_breath[k]=breath[k];fm1_led_mid[k]=0;fm1_led_hi[k]=hi[k];}
}
#define ADIM (tono_frame_inks->dim)
#define ALINE (tono_frame_inks->line)
#define ASEL (tono_frame_inks->selection)
#define AQUEUE (tono_frame_inks->queue)
#define SCOPE_BG (tono_frame_inks->scope_bg)
#define SCOPE_INK (tono_frame_inks->scope_ink)
static __attribute__((noinline)) uint16_t amb_accent(unsigned n)
{
    static const uint16_t bright[]={RGB(255,105,57),RGB(114,188,214),RGB(224,130,175),RGB(239,190,95)};
    static const uint16_t vivid[]={RGB(255,66,32),RGB(0,148,246),RGB(245,53,146),RGB(255,167,0)};
    return (TE_LIGHT?vivid:bright)[n%4];
}

/* Use the same primary ink for the title stripe, K1 rule and active keycaps. */
static __attribute__((noinline)) uint16_t amb_primary_accent(void)
{
    return amb_theme()?amb_accent(0):TONO_ORANGE;
}

/* Small lettering uses a denser ink in the same hue as its indicator. */
static uint16_t amb_accent_text(unsigned n)
{
    static const uint16_t inks[]={RGB(202,45,8),RGB(0,99,189),RGB(186,27,111),RGB(147,82,0)};
    return TE_LIGHT?inks[n%4]:amb_accent(n);
}

static void field_curve(int x0,int y0,int x1,int y1,int floor,uint16_t fill)
{
    for(int x=x0;x<x1;x++){
        int y=y0+(y1-y0)*(x-x0)/(x1-x0);
        cv_rect(x,y,1,floor-y,fill);
    }
    cv_line(x0,y0,x1,y1,AINK);
}
static void amb_text(int x,int y,const char *s,uint16_t color,unsigned maxchars)
{
    char b[40];unsigned i=0;
    while(s[i] && i<maxchars && i<sizeof b-1) {b[i]=s[i];i++;}
    b[i]=0;cv_text(x,y+1-AF_TONO_LABEL_CAP_Y,&AF_TONO_LABEL,b,color);
}
static void amb_number(int x,int y,int n,uint16_t color)
{
    char b[24];if(n<0) {b[0]='-';fmt_int(b+1,-n);} else fmt_int(b,n);
    amb_text(x,y,b,color,10);
}
static void amb_pitch_label(char *b,unsigned n)
{
    if(n)note_name(b,n);else str_cpy(b,"REST",8);
}
static const char *const amb_play_modes[]={"UP","DOWN","WALK","CHORD","SPARSE","CHANT","Arp"};
static const char *const amb_noise_modes[]={"STEADY","PULSE","DRIFT","BURSTS","SPARSE"};
/* The HOME meter uses the same snapshot as the base value. */
static int amb_home_meter;
static const param_desc_t *amb_knob_value(unsigned knob,char *label,char *value)
{
    amb_layer_t *l=&amb.layer[ambr.edit_layer]; const param_desc_t *d=0;int v=0;unsigned id=0;
    const char *unit=0;
    if(explore_open()){
        if(knob<2){
            static const char *const captions[2][5]={
                {"Mellow lows","Darker chords","Warm chords","Clearer highs","Airy highs"},
                {"Long rests","Fewer notes","Even pulse","More answers","Shorter rests"}
            };
            int axis=knob?travel.aim.y:travel.aim.x;
            /* Match the centre band to the mood in the Explore header. */
            unsigned band=axis<=-65?0:axis< -15?1:axis<=15?2:axis<65?3:4;
            str_cpy(label,knob?"ACTIVITY":"COLOUR",16);
            str_cpy(value,captions[knob][band],24);
        }
        return 0;
    }
    if(ambr.view==3){
        if(amb_save_slot==ambr.slot+1)return 0;
        if(knob==0){str_cpy(label,"POSITION",16);fmt_int(value,amb_letter+1);}
        if(knob==1){
            str_cpy(label,"LETTER",16);
            if(amb_draft.ch[amb_letter]){value[0]=amb_letters[amb_draft.ch[amb_letter]];value[1]=0;}
            else str_cpy(value,"Space",24);
        }
        if(knob==3 && amb_slot_state[ambr.slot]==AMB_SAVED){
            str_cpy(label,"SAVE",16);str_cpy(value,amb_name_only?"Name only":"Song",24);
        }
        if(knob==2){str_cpy(label,"ICON",16);str_cpy(value,amb_slot_icon_name(amb_draft.icon),24);}
        return 0;
    }
    if(uta_edit){
        if(knob==0 && !uta_form){
            str_cpy(label,"LETTER",16);
            if(uta_draft[uta_cursor]==' ')str_cpy(value,"Space",24);
            else {value[0]=uta_draft[uta_cursor];value[1]=0;}
        }else if(knob==3 && uta_form && !ambr.handoff[uta_edit-1]){
            unsigned k=uta_edit-1;
            str_cpy(label,"HOLD",16);
            str_cpy(value,(uta_applied(k)?uta_hold[k]:uta_draft_hold)?"On":"Off",24);
        }else if(knob==2){
            str_cpy(label,"LANGUAGE",16);str_cpy(value,uta_language==LG_ES?"Spanish":"Japanese",24);
        }else if(knob==1){
            str_cpy(label,"LYRICS",16);str_cpy(value,uta_forms[uta_form_index()],24);
        }
        return 0;
    }
    if(amb_home_alt_active(knob)){
        const char *name;
        v=amb_home_alt(knob,0,&name,&amb_home_meter);str_cpy(label,name,16);
        if(!ambr.target && knob==3){
            const char *wait=amb_clock_wait();
            if(wait){str_cpy(value,wait,24);amb_home_meter=0;return 0;}
        }
        if(!ambr.target)unit=knob==3?" BPM":"dB";
        else if(knob==2 || (!knob && amb_home_low_eq(&amb.layer[ambr.target-1])))unit="dB";
        else {v=amb_home_meter;unit="%";}
    }else if(amb_reply_page()){
        unsigned r=amb_controls.reply[ensemble_row],caller=r&7;
        if(knob==3 || (!caller && knob))return 0;
        str_cpy(label,(const char*[]){"CALLER","REPLY","ENTER"}[knob],16);
        if(!knob && caller){value[0]='L';value[1]='0'+caller;value[2]=0;}
        else str_cpy(value,!knob?"Off":knob==1?(r&REPLY_ECHO?"Echo":"Answer"):(r&REPLY_BAR?"Bar":"Beat"),24);
        return 0;
    }else if(ambr.view==4){
        label[0]='L';label[1]=(char)('1'+knob);str_cpy(label+2," GAIN",14);v=amb.layer[knob].level*100/127;
    }else if(ambr.view==0 || (ambr.view==1 && ambr.page==0)) {
        if(ambr.view==0 && knob==1 && !amb_home_echo()){
            str_cpy(label,"DENSITY",16);
            amb_home_meter=100-*amb_home_thinning();
            fmt_int(value,amb_home_meter);
            str_cpy(value+str_len(value),"%",2);return 0;
        }
        if(ambr.view==0 && ambr.target==0) {
            static const char *const labels[4]={"SPACE","ECHO","MOTION","WARMTH"};
            str_cpy(label,labels[knob],16);v=amb.global[amb_master_macros[knob]];if(knob==3)v=-v*100/64;else if(GP[amb_master_macros[knob]].fmt==F_PCT)v=v*100/127;
        } else {
            if(ambr.view==0) l=&amb.layer[ambr.target-1];
            if(amb_home_glide(l,knob)){
                d=&TP[P_GLIDE];v=l->base[P_GLIDE];
            }else{
                str_cpy(label,amb_acid(l)?acid_macro[knob]:(amb_uta(l) || amb_opera(l)) && knob==0?"BUZZ":l->engine==ENGI_VOICE && knob==0?"VOWEL":AMB_MACRO[l->role][knob],16);v=l->macro[knob]*100/127;
            }
        }
        amb_home_meter=d?v*100/127:v;
    } else if(ambr.view==1) {
        if(ambr.page==5 && ambr.fx==7){
            const amb_trem_t *t=&amb_controls.trem[ambr.edit_layer];
            if(!knob){d=&TP[P_APRATE];v=64+t->rate;}
            else if(knob==1){str_cpy(label,"DEPTH",16);v=t->depth;unit="%";
                if(!v){str_cpy(value,"Off",24);return 0;}}
            else if(knob==2){str_cpy(label,"SHAPE",16);str_cpy(value,N_LWAVE[t->shape],24);return 0;}
            else {str_cpy(label,"PHASE",16);v=(t->phase*180+64)/128;unit="deg";}
        }else if(amb_filter_editor(l)){amb_filter_control(knob,0,label,value);return 0;}
        else if(ambr.page==1) id=amb_sound_id(l,ambr.bank,knob);
        else if(ambr.page==2) id=amb_envelope_id(l,knob);
        else if(ambr.page==3) {
            const char *dest=amb_route_name(l,amb_edit_dest(l));
            int second=amb_second_editor();int rate=amb_edit_rate(l);
            int bars=amb_bar_rate(rate);
            if(ambr.bank && (knob==3 || (knob==2 && rate<AMB_RANDOM_BARS))){label[0]=value[0]=0;return 0;}
            if(ambr.bank && knob==0){
                str_cpy(label,"MODE",16);str_cpy(value,bars?"Rnd Bars":rate>=AMB_RANDOM_HZ?"Rnd Hz":"Fixed",24);return 0;
            }
            if(rate>=AMB_RANDOM_BARS && (knob==1 || (ambr.bank && knob==2))){
                int chosen=ambr.bank?(knob==1?amb_rate_min(rate):amb_rate_max(rate)):
                    amb_cycle_rate(rate,amb_edit_random(),ambr.edit_layer+(second?4:0));
                str_cpy(label,ambr.bank?(knob==1?(bars?"MIN BARS":"MIN HZ"):(bars?"MAX BARS":"MAX HZ")):(bars?"LIVE BARS":"LIVE RATE"),16);
                if(bars)fmt_int(value,chosen+1);
                else{
                    param_format(amb_param_desc(l,P_LRATE),chosen,value,&unit);
                    if(unit)str_cpy(value+str_len(value),unit,24-str_len(value));
                }
                return 0;
            }
            if(second && knob<2){d=amb_param_desc(l,knob?P_LRATE:P_LWAVE);v=knob?rate:amb_edit_second()->wave;}else if(knob==0)id=P_LWAVE;else if(knob==1)id=P_LRATE;
            else {str_cpy(label,knob==2?"DEPTH":"DEST",16);if(knob==2){v=second?amb_edit_second()->depth:l->lfo_depth;if(!v){str_cpy(value,"Off",24);return 0;}}else {str_cpy(value,dest?dest:"INACTIVE",24);return 0;}}
        }
        else if(ambr.page==4) {
            static const char *const drums[4]={"DENSITY","SWING","FILL","MUTATE"};
            if(amb_arp_active(l)){
                const amb_arp_t *a=&amb_controls.arp[ambr.edit_layer];
                static const char *const labels[]={"MODE","SPEED","ORDER","RANGE","SOURCE","TIMING","GATE","ORDER"};

                const char *timing=a->layer_time?"Layer":"Steady";
                const char *word=0;
                str_cpy(label,!ambr.bank && knob==1 && a->layer_time?"TIMING":labels[knob+4*!!ambr.bank],16);
                if(ambr.bank){
                    if(!knob)word=amb_arp_sources[a->source];
                    else if(knob==1)word=timing;
                    else if(knob==2){fmt_int(value,amb_arp_gate(a));str_cpy(value+str_len(value),"%",2);}
                    else word=amb_order_names[a->order];
                }else if(!knob)word="Arp";
                else if(knob==1)word=a->layer_time?timing:amb_speeds[l->speed];
                else if(knob==2)word=amb_order_names[a->order];
                else{fmt_int(value,a->spread+1);str_cpy(value+1," oct",5);}
                if(word)str_cpy(value,word,24);return 0;
            }
            if(amb_melody_editor()){
                unsigned k=ambr.edit_layer,m=amb_controls.melody[k];
                if(amb_manual_arp_page()){
                    int chord=amb_controls.manual_arp[k].style;
                    const char *labels[]={"MODE","STYLE","ORDER",chord?"HITS":"RANGE"};
                    str_cpy(label,labels[knob],16);
                    if(knob<3)str_cpy(value,!knob?"Arp":knob==1?(chord?"Chord":"Phrase"):amb_order_names[amb_controls.manual_arp[k].order],24);
                    else{fmt_int(value,amb_controls.manual_arp[k].amount+1+chord);if(!chord)str_cpy(value+1," oct",5);}
                    return 0;
                }
                unsigned mode=amb_source_mode(k);
                str_cpy(label,knob==0?"MODE":knob==1?"EVERY":knob==2 && (mode&1)?"STRENGTH":"",16);
                if(!knob)str_cpy(value,melody_modes[mode],24);
                else if(knob==1){fmt_int(value,2u<<((m>>2)&3));str_cpy(value+str_len(value)," loops",8);}
                else if(knob==2 && label[0]){fmt_int(value,(m>>4)+1);str_cpy(value+str_len(value),m>>4?" notes":" note",8);}
                else value[0]=0;
                return 0;
            }
            static const char *const pitched[4]={"MODE","SPEED","DENSITY","FOLLOW"};
            id=amb_pattern_param(l,knob);
            if(!l->generated){
                if(!knob && amb_mono_role(l)){str_cpy(label,"SLIDE IN",16);str_cpy(value,(l->drums[3]>>ambr.cursor)&1?"ON":"OFF",24);return 0;}
                if(!knob && l->role!=4){label[0]=value[0]=0;return 0;}
                static const char *const pitched_manual[]={"","SPEED","NOTE","VELOCITY"};
                static const char *const drum_manual[]={"STEP","LANE","HIT","SWING"};
                str_cpy(label,(l->role==4?drum_manual:pitched_manual)[knob],16);
                if(knob==0)v=ambr.cursor+1;
                else if(knob==1){str_cpy(value,l->role==4?amb_drum_lanes[ambr.lane]:amb_speeds[l->speed],24);return 0;}
                else if(knob==2 && l->role==4){str_cpy(value,((l->drums[ambr.lane]>>ambr.cursor)&1u)?"ON":"REST",24);return 0;}
                else if(knob==2){amb_pitch_label(value,l->notes[ambr.cursor]);return 0;}
                else v=l->role==4?l->swing:l->velocity[ambr.cursor];
            }else if(!id){
                str_cpy(label,l->role==4?drums[knob]:pitched[knob],16);
                if(l->role==4) v=knob==0?l->density:knob==1?l->swing:knob==2?l->fill:l->mutation;
                else if(knob==0) {str_cpy(value,l->role==5 && !amb_legacy_texture(l)?amb_noise_modes[l->mode]:amb_play_modes[l->mode],24);return 0;}
                else if(knob==1) {str_cpy(value,amb_speeds[l->speed],24);return 0;}
                else v=knob==2?l->density:l->follow;
            }
        } else if(ambr.page==6){amb_eq_control(knob,0,label,value);return 0;}
        else {
            if(ambr.fx==5){
                str_cpy(label,amb_grain_label[knob],16);
                v=amb.grain[ambr.edit_layer][knob];
                if(knob==1){v=(32+v)*8000/FS;unit="ms";}
                if(knob==2)unit="st";
            }else if(ambr.fx==2 && knob==3){d=&GP[G_DTYPE];v=amb.global[G_DTYPE];}
            else id=amb_fx_id(l,knob);
        }
        if(id) {d=amb_param_desc(l,id);v=l->base[id];}
        if(l->role==6 && ((ambr.page==1 && ambr.bank==0) || (ambr.page==2 && l->base[P_E1]==3)) && knob>=2) {str_cpy(label,knob==2?"GAIN":"FADE",16);d=0;v=l->base[id];}
    } else if(ambr.view==2) {
        if(ambr.page==0) {static const char *const labels[4]={"HARMONY","TIMBRE","RHYTHM","FX"};str_cpy(label,labels[knob],16);v=amb.evolve[knob];}
        else if(ambr.page==1) {
            static const char *const labels[]={"KEY","SCALE","TEMPO","CLOCK"};
            static const char *const scales[4]={"MINOR","MAJOR","DORIAN","LYDIAN"};str_cpy(label,labels[knob],16);
            if(knob==0) {str_cpy(value,N_NOTE[amb.key],24);return 0;}
            if(knob==1) {str_cpy(value,scales[amb.scale],24);return 0;}
            if(knob==3){
                const char *src=amb_clock_request==1?"USB":amb_clock_request?"MIDI In":amb_tempo_locked()?"Mac":"Internal";
                str_cpy(value,src,24);return 0;
            }
            const char *wait=amb_clock_wait();
            if(wait){str_cpy(value,wait,24);return 0;}
            v=amb_tempo();
        } else if(ambr.page==7){
            if(timing_tab==TIMING_HANDOFFS){
                if(knob==1){str_cpy(label,"HANDOFF",16);str_cpy(value,amb_crossfade()?"Crossfade":"Release",24);}
                if(knob==2){str_cpy(label,"WRITTEN",16);str_cpy(value,(amb_controls.walk[5]&2)?"Evolve":"Keep",24);}
                if(knob==3){str_cpy(label,"AUTO FX",16);str_cpy(value,amb_fx_enabled()?"On":"Off",24);}
                if(!knob){
                    str_cpy(label,"TAIL TIME",16);
                    static const char *const fraction[]={" s",".25 s",".5 s",".75 s"};
                    fmt_int(value,amb.release_ms/1000);
                    str_cpy(value+str_len(value),fraction[amb.release_ms%1000/250],12);
                }
                return 0;
            }
            str_cpy(label,amb_walk_labels[knob],16);
            if(!knob){str_cpy(value,amb_walk_clocks[amb_walk_unit()],24);return 0;}
            if(knob==3){str_cpy(value,coh_names[coh_level()],24);return 0;}
            v=amb_walk_value(knob);
        } else if(ambr.page==6){
            static const char *const labels[]={"PACE","CHANGE","MEMORY","AUTO"};
            str_cpy(label,labels[knob],16);
            if(knob==2){fmt_int(value,amb_memory_amount());str_cpy(value+str_len(value),"%",2);}
            else str_cpy(value,!knob?amb_paces[amb_pace()]:knob==1?amb_changes[amb_change()]:amb_walk_value(0)?"On":"Off",24);
            return 0;
        } else if(ambr.page==2) {
            static const char *const labels[4]={"RHYTHM","PHRASE","INTERPLAY","VARIATION"};str_cpy(label,labels[knob],16);
            v=knob==3?(ambr.generate_queued==AMB_CP_TAKE?amb_user_queue[3]:amb.policy.variation):amb_gen_style(knob)+1;
        } else if(ambr.page==3) {
            if(ambr.fx%5==4){
                if(knob>1)return 0;
                str_cpy(label,knob?"RELEASE":"CEILING",16);
                v=knob?((1000*(1<<(13+amb_controls.release))+FS/2)/FS):-6+3*amb_controls.ceiling;
                unit=knob?"ms":"dB";
            }else {id=amb_master_fx[ambr.fx%4][knob];d=&GP[id];v=amb.global[id];}
        } else {amb_eq_control(knob,0,label,value);return 0;}
    }
    if(d) {str_cpy(label,d->label,16);param_format(d,v,value,&unit);if(unit && str_len(value)+str_len(unit)<10)str_cpy(value+str_len(value),unit,24-str_len(value));}
    else {if(v<0) {value[0]='-';fmt_int(value+1,-v);}else fmt_int(value,v);if(unit)str_cpy(value+str_len(value),unit,8);}
    return d;
}
static void amb_chord_label(unsigned degree,char *text)
{
    int pcs[4],n=amb_chord_tones(amb_pool(),amb.key,(int)degree,pcs);
    int third=(pcs[1]-pcs[0]+12)%12,fifth=(pcs[2]-pcs[0]+12)%12,seventh=n>3?(pcs[3]-pcs[0]+12)%12:0;
    str_cpy(text,N_NOTE[pcs[0]],16);
    str_cpy(text+str_len(text),fifth==6?(n>3?"m7b5":"dim"):third==3?(n>3?"m7":"m"):n>3?(seventh==11?"maj7":"7"):"",16-str_len(text));
}
static uint32_t amb_lfo_phase(unsigned k){return amb_lfo_page[k]?amb_second[k].phase:trk[k].lfo_ph;}
#include "amb_lfo_display.h"
/* Compare the programmed destination to the current edited baseline. */

static __attribute__((noinline)) const char *amb_current_sound(const amb_layer_t *l)
{return l->role==6?N_AS_SOURCE[l->base[P_E0]]:amb_patch_name(l);}
static __attribute__((noinline)) const char *amb_proposed_sound(unsigned role,unsigned patch)
{return role==6?N_AS_SOURCE[patch]:amb_recipe(role,patch)->name;}

static void amb_sound_preview(const amb_layer_t *current,unsigned next,char *cue)
{
    amb_text(12,55,"CURRENT",ADIM,9);amb_text(83,55,amb_current_sound(current),AINK,22);
    amb_text(12,72,"PROPOSED",ADIM,9);
    if(next==amb_sound_count(current->role)){
        cv_text(83,68,&AF_M,"Auto",AINK);
        next=amb_auto_sound;
        cv_text(12,88,&AF_S,amb_proposed_sound(current->role,next),AINK);
    }else{
        next=amb_sound_from_browser(current->role,next);
        cv_text(83,68,&AF_M,current->role==5 && next==22?"Voices":amb_proposed_sound(current->role,next),AINK);
    }
    amb_help_paragraph(106,cue,135,0);

}

/* An impulse-response sketch: the horizontal axis is elapsed time. */
static void amb_space_plot(int reverb,int y,int amount,uint16_t ink)
{
    int type=amb.global[G_DTYPE], time=delay_samples();
    int spacing=clamp(time/(FS/48)+4,5,60);
    int reflection=0;
    int feedback=clamp(dly_fb(amb.global[G_DFDBK])*100/32768,0,100);
    if(type==6){spacing=clamp(spacing,6,11);feedback=clamp(feedback,0,32);}
    int height=amount?10+amount*16/127:0;
    int h=height;
    cv_line(17,y,219,y,ALINE);
    for(int x=18;x<217 && h>0;){
        cv_rect(x,y-h,2,h,!reverb && type==5 && (reflection++&1)?TONO_ORANGE:ink);
        if(reverb){
            x+=fx.rtype==1?6:fx.rtype==4?2:3;
            int decay=9+amb.global[G_RSIZE]/3;
            h=height*(220-x)/(202+(x-18)*50/decay);
            if((x/3)%3==0)h=h*(192-amb.global[G_RDAMP])/192;
        }else{
            if((type==3 || type==4) && x+spacing/2<219)cv_rect(x+spacing/2,y-h/2,2,h/2,ink);
            x+=spacing;
            /* Display level on a compressed scale so quiet repeats stay legible. */
            h=feedback?h*(50+feedback/2)/100:0;
        }
    }
}
static void amb_fx_diagram(unsigned k,unsigned module)
{
    track_t *t=&trk[k];int send=0,x;
    if(module==7){
        const amb_trem_t *v=&amb_controls.trem[k];
        for(unsigned channel=0;channel<2;channel++){
            int last=0;
            for(unsigned i=0;i<=52;i++){
                int wave=lfo_shape(v->shape,0,(i<<27)+(channel?(unsigned)v->phase<<24:0));
                int y=82+(32767-wave)*v->depth/160000;
                if(i)cv_line(12+(i-1)*4,last,12+i*4,y,channel?TONO_ORANGE:AINK);
                last=y;
            }
        }
    }else if(module==5){
        const int8_t *v=amb_grain_controls[k];amb_text(12,78,"OVERLAPPING GRAINS",ADIM,24);
        int width=24+v[1]/2;
        for(unsigned i=0;i<4;i++){
            int start=13+i*35;
            cv_line(start,119,start+width/2,119-v[0]/4,AINK);
            cv_line(start+width/2,119-v[0]/4,start+width,119,AINK);
        }
    }else if(module==2 || module==3){
        send=t->p[module==2?P_DLY:P_REV]*100/127;
        amb_text(12,78,module==2?N_DLYTYPE[amb.global[G_DTYPE]]:N_RTYPE[fx.rtype],AINK,17);
        amb_text(143,78,"SHARED BUS",ADIM,12);
        amb_space_plot(module==3,119,t->p[module==2?P_DLY:P_REV],AINK);
        amb_text(12,129,"SEND %",ADIM,8);amb_number(62,129,send,AINK);
    }else if(module==0){
        int last=118;amb_text(12,79,"DRIVE RESPONSE / MODEL",ADIM,32);
        for(x=0;x<100;x++){int v=(x-50)*300;int y=clamp(119-softclip(v*(128+t->p[P_DIST]*2)/128)/1100,95,141);
            if(x)cv_line(12+(x-1)*2,last,12+x*2,y,AINK);last=y;}
    }else if(module==1){
        amb_text(12,85,"CHORUS AMOUNT",ADIM,22);cv_rect(12,105,204,5,ALINE);cv_rect(12,105,204*t->p[P_CHOR]/127,5,AINK);
        amb_text(12,128,"MOTION USES SHARED CHORUS",ADIM,32);
    }else{
        amb_text(12,85,"STEREO POSITION",ADIM,26);cv_line(22,113,214,113,ADIM);
        int pan=mp_seen[k]?mp_pan[k]/256:t->p[P_PAN];
        cv_rect(118,109,1,9,ADIM);
        x=22+clamp(pan+64,0,127)*192/127;cv_rect(x-2,107,5,13,TONO_ORANGE);
        amb_text(12,129,"L",ADIM,1);amb_text(208,129,"R",ADIM,1);
    }
}
#include "amb_arp_view.h"
#include "amb_panel_help.h"


static const char *const amb_layer_fx_names[]={"DRIVE","CHORUS / PAN","DELAY SEND","REVERB SEND","SPATIAL","GRANULAR","LAYER FILTER","TREMOLO"};
static const char *const amb_master_fx_names[]={"REVERB","DELAY / TAPE","MOTION","WARMTH","LIMITER"};
static const char *amb_edit_title(const amb_layer_t *l)
{
    if(ambr.page==4 && amb_arp_active(l))return ambr.bank?"ARP SETTINGS":"ARPEGGIATOR";
    if(amb_melody_editor())return ambr.bank==2?"Arp / Evolve":"Evolve melody";
    return ambr.page==1 && ambr.bank?(l->role==6?(ambr.bank==1?"Sound / Playback":"Sound / Character"):ambr.detail==2?"Sound / Play":ambr.detail==1?"Sound / Filter":"Sound / Engine"):ambr.page==2 && l->role==4?"HIT SHAPE":ambr.page==3?(amb_second_editor()?(ambr.bank?"LFO 2 / Rate":"LFO 2"):(ambr.bank?"LFO 1 / Rate":"LFO 1")):AMB_EDIT[ambr.page];
}
static const char *amb_guide_title(const amb_layer_t *l)
{
    if(uta_edit)return "Sung lyrics";
    if(explore_open())return "Explore";
    if(amb_proposing())return "Preview";
    if(ambr.view==1)return ambr.page==5?amb_layer_fx_names[ambr.fx%8]:amb_edit_title(l);
    if(ambr.view==2)return ambr.page==3?amb_master_fx_names[ambr.fx%5]:
        ambr.page==7?timing_names[timing_tab]:AMB_GLO[ambr.page];
    return amb_reply_page()?"REPLY LINKS":ambr.view==3?"SAVE":ambr.view==4?"ENSEMBLE":ambr.zen?"ZEN":"HOME";
}

static int amb_take_preview(void)
{
    return amb_generate_page() && ambr.local_preset && ambr.local_preset<=AMB_MENU_GENERATE &&
        amb_generate_menu[ambr.local_preset-1].recipe==&amb_take_recipe;
}
static unsigned amb_screen_card(const amb_layer_t *l)
{
    if(uta_edit)return H_uta_lyrics;
    if(ambr.evolve_open)return H_modal+4;
    if(ambr.reset_pending)return H_modal+3;
    if(ambr.piece_preview!=255)return H_modal;
    if(ambr.overwrite && (ambr.view==3 || ambr.local_preset))return H_modal+2;
    if(amb_take_preview())return H_counterpoint_preview;
    if(ambr.local_preset)return H_modal+5+(amb_generate_page() && ambr.local_preset>AMB_ALL_GENERATE);
    if(explore_open())return H_explore;
    if(amb_compass_pick())return H_compass_pick;
    if(ambr.proposal!=255)return H_modal+7+(ambr.view==1?(ambr.page==0?1:2):0);
    if(ambr.view==3)return amb_save_slot?H_slot_label+4:H_modal+1;
    if(amb_reply_page())return H_reply_links;
    if(ambr.view==4)return H_ensemble;
    if(!ambr.view)return ambr.zen?H_zen:H_home+!!ambr.target;
    if(ambr.view==2){
        switch(ambr.page){
        case 3:return H_masterfx+ambr.fx%5;
        case 4:return H_eq+1;
        case 5:return H_global+3;
        case 6:return H_memory_journey;
        case 7:return H_timing+timing_tab;
        default:return H_global+ambr.page;
        }
    }
    switch(ambr.page){
    case 0:return H_mode;
    case 1:
        if(amb_uta(l) && !ambr.bank)return H_uta_sound;
        if(amb_opera(l) && (!ambr.bank || !ambr.detail))return H_opera_sound;
        if(l->role==6)return H_sample+(amb_mic_page()?3:ambr.bank);
        return H_sound+(ambr.bank?1+ambr.detail+(ambr.detail==2 && l->role==4):0);
    case 2:return H_env+(l->role==4?1:l->role==6 && l->base[P_E1]==3?2:0);
    case 3:return H_lfo+!!ambr.bank;
    case 4:if(amb_arp_active(l))return ambr.bank?H_arp_settings:H_arpeggiator;
        if(amb_melody_editor())return amb_manual_arp_page()?H_manual_arp:ambr.bank==2?H_arp_evolve:H_evolve_melody;return H_pattern+(l->generated?(l->role==4?1:l->role==5?2:0):3+(l->role==4));
    case 5:return ambr.fx==7?H_tremolo:H_fx+ambr.fx%7;
    default:return H_eq;
    }
}

/* Layer numbers are shared by HOME and ENSEMBLE. The orange mark tracks
 * the selected target, including when several tracks have the same role. */
#define DISPLAY_GRID (tono_frame_inks->grid)
#define DISPLAY_TRACE (tono_frame_inks->trace)
static void amb_display(int top,int height)
{
    cv_bg=SCOPE_BG;cv_rect(8,top,224,height,SCOPE_BG);
    cv_rect(8,top,3,height,amb_primary_accent());
}

/* All time and response plots share the same 200-pixel plotting area. */
static void amb_scope(int reference_y)
{
    amb_display(49,75);
    for(int x=19;x<=219;x+=50)
        for(int y=57;y<109;y+=5)cv_rect(x,y,1,1,DISPLAY_GRID);
    cv_line(19,reference_y,219,reference_y,DISPLAY_GRID);
}

#include "amb_live_plots.h"
static void amb_eq_plot(const int8_t *bands,unsigned target)
{
    amb_display(49,75);
    amb_plot_spectrum(107);
    cv_line(14,82,231,82,DISPLAY_GRID);
    int gain[4];
    int isolate=amb_controls.eq_isolator&(1u<<(target?target-1:4));
    for(unsigned i=0;i<4;i++){
        int ticks=amb_eq_ticks(bands[i]);
        if(target)ticks=i<3?amb_routed(target-1,ROUTE_EQ+i,ticks,-48,36):2*amb_routed(target-1,ROUTE_EQ+i,bands[i],-12,12);
        gain[i]=i<3?(int)amb_eq_gain(ticks,isolate)/16:ticks;
    }
    int last=0;
    for(unsigned i=0;i<32;i++){
        int y=amb_eq_response_scaled(i,gain);
        if(i)cv_line(14+(i-1)*7,last,14+i*7,y,TONO_ORANGE);
        last=y;
    }
    amb_text(14,112,"30 Hz",SCOPE_INK,6);amb_text(189,112,"16 kHz",SCOPE_INK,8);
    cv_bg=ABG;
}

static void amb_led_number(int x,int y,unsigned value)
{
    static const uint8_t digits[]={63,6,91,79,102,109,125,7,127,111};
    static const uint8_t segments[][4]={{2,0,9,2},{11,2,2,7},{11,11,2,7},{2,18,9,2},{0,11,2,7},{0,2,2,7},{2,9,9,2}};
    unsigned place=value>=100?100:value>=10?10:1;
    for(;place;place/=10,x+=16){
        unsigned mask=digits[(value/place)%10];
        for(unsigned i=0;i<7;i++){
            const uint8_t *seg=segments[i];
            if((mask>>i)&1)cv_rect(x+seg[0],y+seg[1],seg[2],seg[3],amb_accent(0));
        }
    }
    amb_text(x, y+12,"%",amb_accent_text(0),1);
}

static void amb_mix_ring(void)
{
    /* One revolution per eight bars; arc lengths still show layer gain. */
    unsigned phase=song.playing?ambr.step*8u:0;

    for(unsigned k=0;k<4;k++){
        int last_x=0,last_y=0;
        for(unsigned j=0;j<=5;j++){
            unsigned angle=phase+k*256+8+j*48;
            int x=(SINE[(angle+256)&1023]+1024)>>11;
            int y=(SINE[angle&1023]+1024)>>11;
            if(j)cv_line_t(203+last_x,52+last_y,203+x,52+y,
                (j-1)*127<5u*amb.layer[k].level?amb_accent(k):DISPLAY_GRID,3);
            last_x=x;last_y=y;
        }
    }
}

/* Role pictograms keep their shapes when a layer is reassigned. */
static void amb_role_symbol(int x,int y,unsigned role,uint16_t ink)
{
    static const uint16_t rows[][9]={
        {0x104,0x28a,0x451,0x820,0x104,0x28a,0x451,0x820,0}, /* pad */
        {0,0xfff,0,0,0xfff,0,0,0xfff,0},                     /* drone */
        {0x060,0x198,0x204,0x492,0x801,0x060,0x060,0x060,0x1f8}, /* bells */
        {0x060,0x060,0x060,0x060,0x060,0x0f0,0x1f8,0x0f0,0}, /* bass */
        {0x060,0x060,0x063,0x663,0x663,0x66f,0x66f,0x66f,0}, /* drums */
        {0x444,0,0x111,0,0x888,0,0x222,0,0x444},             /* texture */
        {0x180,0x1c0,0x1e0,0x1f0,0x1f8,0x1f0,0x1e0,0x1c0,0x180}, /* sample */
        {0,0x00e,0x012,0x022,0x042,0x082,0xf02,0,0} /* lead */
    };
    _Static_assert(NELEM(rows)==NELEM(AMB_ROLE),"one symbol per layer role");
    const uint16_t *bits=role<NELEM(rows)?rows[role]:amb_slot_marks[role-NELEM(rows)].rows;
    for(int row=0;row<9;row++)
        for(int col=0;col<12;col++)
            if(bits[row]&(1u<<(11-col)))cv_rect(x+col,y+row,1,1,ink);
}

/* Match the six banks on any of the neutral slot surfaces. The high
 * red bit distinguishes paper from charcoal, including inverted cells
 * and Dial's dark title strip. Saved marks store only their symbol. */
static uint16_t amb_slot_ink(unsigned symbol,uint16_t bg)
{
    static const uint16_t inks[][6]={
        {RGB(237,121,80),RGB(131,189,208),RGB(225,153,188),
         RGB(240,203,117),RGB(146,201,174),RGB(194,171,217)},
        {RGB(164,54,15),RGB(8,84,122),RGB(148,37,93),
         RGB(122,79,0),RGB(20,93,63),RGB(101,57,134)}
    };
    _Static_assert(AMB_SLOT_ICONS==8*NELEM(inks[0]),"one colour per song icon family");
    return inks[bg>>15][symbol/8];
}

static void amb_slot_title(const amb_tag_t *tag,int y)
{
    if(tag->icon)amb_role_symbol(15,y+4,tag->icon-1,amb_slot_ink(tag->icon-1,ambr.view==3?SCOPE_BG:ABG));
    for(unsigned i=0;i<7;i++){
        int x=33+16*i;
        char c[]={amb_letters[tag->ch[i]],0};
        cv_text(x,y,&AF_M,c,ambr.view==3?SCOPE_INK:AINK);
        if(ambr.view==3)cv_rect(x,y+17,14,2,i==amb_letter?TONO_ORANGE:DISPLAY_GRID);
    }
}
static void amb_stop_icon(int x,int y)
{
    cv_rect(x,y,7,7,AQUEUE);
}

static void amb_draw_home(void)
{
    unsigned target=amb_level_feedback(),value=target?amb.layer[target-1].level:amb_live_master();
    unsigned percent=value*100u/(target?127u:1023u);
    char label[16]="MASTER",chord[16];
    if(target){label[0]='L';label[1]=(char)('0'+target);label[2]=' ';str_cpy(label+3,AMB_ROLE[amb.layer[target-1].role],sizeof label-3);}
    amb_display(29,56);
    if(!ambr.target || (target && amb_theme())){
        cv_bg=TONO_ORANGE;cv_rect(14,32,target?text_w(&AF_TONO_LABEL,label)+6:53,13,cv_bg);
        amb_text(17,35,label,TONO_INK,14);cv_bg=SCOPE_BG;
    }else amb_text(17,35,label,SCOPE_INK,14);
    amb_text(98,35,"CHORD",SCOPE_INK,7);
    char level[8];
    fmt_int(level,percent);
    if(amb_theme()){
        amb_led_number(17,50,percent);
        if(ambr.chord_q==255)amb_mix_ring();
    }else{
        cv_text(17,45,&AF_TONO_LEVEL,level,SCOPE_INK);
        amb_text(20+text_w(&AF_TONO_LEVEL,level),61,"%",SCOPE_INK,1);
    }
    amb_chord_label(amb.chord,chord);cv_text(98,48,&AF_M,chord,SCOPE_INK);
    if(ambr.chord_q!=255)amb_text(162,52,"QUEUED",TONO_ORANGE,7);
    for(unsigned i=0;i<24;i++)cv_rect(17+9*i,77,7,2,i*100<24*percent?TONO_ORANGE:DISPLAY_GRID);
    unsigned locks=amb_sound_locks();
    for(unsigned k=0;k<4;k++){
        const amb_layer_t *l=&amb.layer[k];int left=8+(k%2)*114,y=90+(k/2)*28;
        if(amb_theme()){
            uint16_t accent=amb_accent(k);cv_bg=ABG;
            amb_role_symbol(left,y+1,l->role,accent);
            uint16_t ink=amb_accent_text(k);
            if(ambr.target==k+1){
                cv_bg=TONO_ORANGE;ink=TONO_INK;
                cv_rect(left+16,y-2,15+text_w(&AF_TONO_LABEL,AMB_ROLE[l->role]),13,cv_bg);
            }
            amb_number(left+19,y,k+1,ink);
            amb_text(left+28,y,AMB_ROLE[l->role],ink,8);cv_bg=ABG;
        }else{
            cv_bg=ambr.target==k+1?TONO_ORANGE:AINK;cv_rect(left,y,14,13,cv_bg);
            amb_number(left+4,y+2,k+1,ABG);cv_bg=ABG;
            amb_text(left+19,y,AMB_ROLE[l->role],AINK,8);
        }
        amb_text(left+19,y+13,amb_current_sound(l),ADIM,l->engine==ENGI_AMB_A22?20:14);
        if(ensemble_stop_mask & (1u<<k))amb_stop_icon(left+80,y+3);
        if(recall_bar && (recall_mask&(1u<<k)))cv_rect(left+15,y+13,2,8,TONO_ORANGE);
        if(locks&(1u<<k)){
            cv_frame(left+91,y+1,5,6,AQUEUE);
            cv_rect(left+90,y+5,7,5,AQUEUE);
        }
        if(l->base[P_MUTE] || (ambr.solo>=0 && ambr.solo!=(int)k))amb_text(left+99,y,"M",AQUEUE,1);
    }
}

static unsigned ensemble_percent(uint32_t ticks)
{
    /* One core's elapsed time per CTL frames at 544 timer ticks per frame. */
    return (ticks * 100u + CTL * 272u) / (CTL * 544u);
}
static void amb_draw_ensemble(void)
{
    amb_text(10,33,"LAYER",ADIM,9);amb_text(113,33,"GEN%",ADIM,4);amb_text(154,33,"FX%",ADIM,3);amb_text(192,33,"STATE",ADIM,7);
    for(unsigned k=0;k<4;k++){
        track_t *track=&trk[k];
        const unsigned role=amb.layer[k].role;
        const unsigned muted=track->p[P_MUTE] || (ambr.solo>=0 && ambr.solo!=(int)k);
        const int y=46+20*(int)k;
        const int width=meter_px(track->peak)*72/(TS_MH-2);
        unsigned held=0,active=0;
        track->peak=0;
        for(unsigned i=0;i<NVOICE;i++)if(track->v[i].active){active++;held+=track->v[i].gate!=0;}
        cv_bg=k%2?ASEL:ABG;cv_rect(8,y,224,20,cv_bg);
        cv_rect(8,y+19,224,1,ALINE);
        if(ensemble_stop_mask & (1u<<k))amb_stop_icon(15,y+6);
        else if(held && !muted)tono_disc(18,y+9,3,TONO_ORANGE);
        amb_number(35,y+5,k+1,ADIM);amb_text(46,y+5,AMB_ROLE[role],AINK,8);
        cv_rect(31,y+16,72,2,ALINE);cv_rect(31,y+16,width,2,TONO_ORANGE);
        if(k==ensemble_row)cv_rect(8,y,3,18,TONO_ORANGE);
        unsigned fx=0,gen=0;
        if(active || (track->tail && track->p[P_DIST] && !(ensemble_stop_mask & (1u<<k)))){
            gen=ensemble_ticks[k][ENSEMBLE_GEN];fx=ensemble_ticks[k][ENSEMBLE_FX];
        }
        unsigned slot=ambr.fade_slot[k];
        if(slot && ambr.handoff[slot]){fx+=ensemble_ticks[slot][ENSEMBLE_FX];gen+=ensemble_ticks[slot][ENSEMBLE_GEN];}
        amb_number(114,y+5,ensemble_percent(gen),AINK);
        amb_number(155,y+5,ensemble_percent(fx),AINK);
        amb_text(192,y+5,(ensemble_stop_mask & (1u<<k))?"STOP":muted?"MUTE":ambr.handoff[k]?"TAIL":held?"NOTE":active?"REL":"REST",
                 muted || ambr.handoff[k]?AQUEUE:held?AINK:ADIM,6);
    }
    amb_text(113,130,"SHARED",ADIM,6);
    amb_number(155,130,ensemble_percent(prf.rest_ph>=6?0:mc_fx_tk),AINK);
}

#include "amb_zen.h"
static void amb_draw_tempo(int x,uint16_t ink)
{
    if(midi_clock.armed)amb_text(x,8,"ARM",AQUEUE,3);
    else if(amb_clock_wait())amb_text(x,8,midi_clock.lost?"!":"--",AQUEUE,2);
    else amb_number(x,8,amb_tempo(),ink);
}
static void amb_draw_home_status(void)
{
    char cpu[16];
    fmt_int(cpu, (int32_t)((song.cpu_q8 * 100u) >> 8));
    str_cpy(cpu + str_len(cpu), "%", 2);
    amb_text(114,8,amb_clock_tag(),ADIM,3);
    amb_draw_tempo(136,song.playing?AQUEUE:AINK);
    cv_rect(156, 12, 2, 2, ADIM);
    amb_text(163, 8, "CPU", ADIM, 3);
    amb_text(185, 8, cpu, AINK, 8);
    cv_rect(209, 12, 2, 2, ADIM);

    // The stock ADC thresholds give a coarse level, even on USB power.
    int32_t level = batt_level();
    uint16_t ink = !song.batt_raw ? ADIM : level == 0 ? AQUEUE : AINK;
    cv_frame(216, 8, 13, 9, ink);
    cv_rect(229, 11, 2, 3, ink);
    for (int32_t segment = 0; segment < level; segment++)
        cv_rect(218 + segment * 3, 10, 2, 5, ink);
    if (!song.batt_raw)
        cv_rect(222, 12, 3, 1, ADIM);
    if(batt_shown()==4){
        cv_line(236,8,233,12,AQUEUE);
        cv_rect(233,12,5,1,AQUEUE);
        cv_line(237,12,234,16,AQUEUE);
    }
}

/* Some engine parameters divide their numeric range among named choices. */
static unsigned amb_help_choices(const param_desc_t *d)
{
    if(!d || !d->names)return 0;
    if(d->fmt==F_ENUM)return d->max-d->min+1;
    unsigned n=0;
    if(d->fmt==F_INT)while(d->names[n])n++;
    return n;
}

/* The low two bits identify the physical knob. The rest select its reference leaf. */
static unsigned amb_help_pages(unsigned *control)
{
    unsigned count=1;
    if(explore_open()){
        if(control && ambr.help>1)*control=ambr.help-2;
        return 3;
    }
    if(amb_proposing() || (ambr.view==2 && ambr.page==5))return count;
    count+=!ambr.view?2+!!ambr.target:ambr.view==1 && !ambr.page?NELEM(AMB_ROLE):0;
    for(unsigned k=0;k<4;k++){
        char label[16]={0},value[24]={0};
        const param_desc_t *d=amb_knob_value(k,label,value);
        if(!*label)continue;
        unsigned leaves=1;
        if(amb_generate_page() && k<3)leaves=(amb_style_count(k)+1)/2;
        else {unsigned n=amb_help_choices(d);if(n)leaves=(n+5)/6;}
        if(control && ambr.help>count && ambr.help<=count+leaves)
            *control=k+4*(ambr.help-count-1);
        count+=leaves;
    }
    return count;
}

static __attribute__((noinline)) void amb_help_append(char *out,const char *text)
{
    unsigned end=str_len(out);
    str_cpy(out+end,text,HELP_TEXT_CAP-end);
}

static void amb_help_limits(char *out,const param_desc_t *d,unsigned part)
{
    if(!d)return;
    unsigned n=amb_help_choices(d);
    if(n){
        for(unsigned i=6*part;i<n && i<6*(part+1);i++){
            if(*out)amb_help_append(out," / ");
            amb_help_append(out,d->names[i+(d->fmt==F_ENUM?d->min:0)]);
        }
    }else{
        amb_help_append(out,*out?" Range: ":"Range: ");
        char val[24];const char *unit=0;
        for(unsigned end=0;end<2;end++){
            param_format(d,end?d->max:d->min,val,&unit);
            if(end)amb_help_append(out," to ");
            amb_help_append(out,val);
            if(unit && *unit){
                if((*unit>='A' && *unit<='Z') || (*unit>='a' && *unit<='z'))amb_help_append(out," ");
                amb_help_append(out,unit);
            }
        }
    }
}
static void amb_auto_toast(void)
{
    if(amb_notices.showing && fm1_ms-amb_notices.started>=2400){
        amb_notices.tail=(amb_notices.tail+1)&15;amb_notices.showing=0;
    }
    if(amb_notices.tail==amb_notices.head)return;
    if(!amb_notices.showing){amb_notices.started=fm1_ms;amb_notices.showing=1;}
    amb_auto_event_t e=amb_notices.events[amb_notices.tail];
    /* Discard stale display events before looking up names. The audio
     * thread can reset the queue when a new piece takes over. */
    if(e.kind>AUTO_TRAVEL || e.layer>=4 || e.role>=NELEM(AMB_ROLE))return;
    unsigned limit=e.kind==AUTO_ROLE?NELEM(AMB_ROLE):
        e.kind==AUTO_SOUND?(e.role==6?NELEM(N_AS_SOURCE):amb_patch_count(e.role)):
        e.kind==AUTO_RHYTHM?NELEM(AMB_RHYTHMS):e.kind==AUTO_PHRASE?NELEM(AMB_PHRASES):
        e.kind==AUTO_INTERPLAY?NELEM(AMB_INTERPLAY):e.kind==AUTO_PRESET?NELEM(amb_generate_recipes):256;
    if(e.before>=limit || e.after>=limit)return;
    char title[42]="Auto: Layer 1";
    const char *from=0,*to=0;
    if(e.kind<=AUTO_SOUND){
        title[12]+=e.layer;
        str_cpy(title+13,e.kind==AUTO_ROLE?" changed":" sound changed",24);
        if(e.kind==AUTO_ROLE){from=AMB_ROLE[e.before];to=AMB_ROLE[e.after];}
        else if(e.role==6){from=N_AS_SOURCE[e.before];to=N_AS_SOURCE[e.after];}
        else{from=amb_recipe(e.role,e.before)->name;to=amb_recipe(e.role,e.after)->name;}
    }else{
        static const char *const labels[]={"Rhythm changed","Phrase changed","Interplay changed","Generate preset changed","Travel"};
        str_cpy(title+6,labels[e.kind-AUTO_RHYTHM],34);
        if(e.kind<=AUTO_INTERPLAY){
            const char *const *names=e.kind==AUTO_RHYTHM?AMB_RHYTHMS:e.kind==AUTO_PHRASE?AMB_PHRASES:AMB_INTERPLAY;
            from=names[e.before];to=names[e.after];
        }else if(e.kind==AUTO_PRESET)to=amb_generate_recipes[e.after].name;
        else{from=amb_landscape_name((int)e.before-20);to=amb_landscape_name((int)e.after-20);}
    }
    const char *lines[]={title,from,to,e.tail==1?"Crossfade":"Release"};
    int count=2+!!from+!!e.tail,top=89-12*count-2;
    GFX_HOOK_COVER(4,top,236,89);tono_round(4,top,232,89-top,2,AINK);
    cv_rect(4,top+2,2,85-top,amb_primary_accent());
    for(unsigned i=0;i<3u+!!e.tail;i++)if(lines[i]){
        char line[64];const char *prefix=i==1?"From ":i==2 && from?"To ":"";
        str_cpy(line,prefix,sizeof line);str_cpy(line+str_len(prefix),lines[i],sizeof line-str_len(prefix));
        cv_text_in(4,top+CAP_IN(TONO_LABEL,13),232,&AF_TONO_LABEL,line,ABG,AINK);top+=12;
    }
}
#include "amb_navigation.h"
/* Early saves recorded the position in the old menu. Three five-bit
 * articulation IDs per sound preserve their captions after a menu changes.
 * cue_roles indexes these sounds in the same firmware bank order. */
static const uint16_t amb_old_sound_menus[]={
    0x5693,0x0082,0x0141,0x0045,0x0103,0x0048,0x0027,0x0123,0x01e4,0x0043,
    0x0081,0x0143,0x00e3,0x002a,0x00e8,0x0049,0x1ca6,0x00e3,0x0045,0x0043,
    0x01e3,0x01e4,0x0043,0x01e4,0x00e6,0x0141,0x0046,0x01e9,0x0148,0x0041,
    0x01e4,0x0043,0x00e8,0x0081,0x01e4,0x0148,0x0081,0x01e3,0x0044,0x01e9,
    0x0025,0x0043,0x00a6,0x01e3,0x00e9,0x0046,0x00e5,0x01ee,0x0049,0x01e5,
    0x0062,0x00a9,0x004e,0x08a6,0x01e5,0x00ee,0x01e6,0x00a6,0x00e4,0x00c5,
    0x00e9,0x0043,0x01e5,0x0128,0x00e9,0x0088,0x00e3,0x0128,0x00e3,0x00e6,
    0x0148,0x0124,0x00a8,0x0089,0x1d69,0x00e3,0x0103,0x0148,0x00e9,0x0105,
    0x0104,0x0128,0x0169,0x01ac,0x00e9,0x01cc,0x00ee,0x01ed,0x00ed,0x012c,
    0x01ee,0x1dac,0x01ee,0x01ee,0x01ee,0x01ee,0x01ee,0x01ee,0x01ee,0x01ee,
    0x01ee,0x01ee,0x01ee,0x01ee,0x00ec,0x00ec,0x00ec,0x00ec,0x00ec,0x0043,
    0x01e8,0x00ec,0x00ec,0x00ec,0x01f0,0x00e3,0x01f0,0x01e3,0x0050,0x01ee,
    0x01e3,0x00f0,0x0251,0x0012,0x00e5,0x0043,0x0043,0x01e3,0x01e6,0x00e3,
    0x0043,0x01ec,0x01cc,0x00e3,0x01ee,0x00e9,0x0041,0x01f0,0x00e3,0x01f0,
    0x01e3,0x01e3,0x00f0,0x00e3,0x1d69,0x0144,0x01e3,0x00e5,0x0149,0x0043,
    0x00e4,0x01e5,0x00ea,0x0025,0x00e4,
};
static const char *amb_saved_voicing(const amb_layer_t *l,unsigned choice)
{
    if(!choice)return 0;
    unsigned id;
    if(choice&128)id=choice&127;
    else{
        unsigned family=amb_family_size(l);
        if(choice<=family)return amb_sound_preset_name(l,choice-1);
        unsigned slot=choice-family-1;
        if(slot>=3)return 0;
        unsigned sound=l->role==6?l->base[P_E0]:l->patch;
        /* Legacy menus predate the two appended Pad and Sample choir entries. */
        static const uint8_t old_roles[]={0,28,42,63,83,92,124,143};
        if(l->engine==ENGI_AMBO || (l->role==0 && sound>=AMB_PAD_LOWER_CHOIR) || (l->role==6 && sound>=AMB_LOWER_CHOIR_SOURCE))return 0;
        id=(amb_old_sound_menus[old_roles[l->role]+sound]>>(slot*5))&31;
    }
    return id && id<NELEM(amb_voicing)?amb_voicing[id].name:0;
}

static unsigned amb_sound_cue_card(unsigned role,unsigned patch,unsigned variant)
{
    unsigned pos=amb_playable_position(role,patch);
    if(!role && patch>=AMB_MEZZO_SLOT && patch<=AMB_ARIA_SLOT)return H_opera_cues+(patch-AMB_MEZZO_SLOT)*2+!!variant;
    if(role<2 && patch>=amb_bank[role].count+AMBO_OLD_SLOTS){
        if(!variant)return H_ambo_cues+patch-amb_bank[role].count-AMBO_OLD_SLOTS;
        pos=amb_bank[role].count; /* Octave halo is shared with PRIS. */
    }
    unsigned entry=cue_roles[role]+pos;
    return HELP_GUIDE_COUNT+3*entry+cue_patch_delta[entry]+variant;
}

#include "amb_score.h"
/* Match the song proposal. Describe the audible result above the line
 * and keep the actual generator settings visible until confirmation. */
static const uint8_t *amb_generate_selection(unsigned index)
{
    if(index<AMB_MENU_GENERATE)return amb_generate_menu[index].recipe->values;
    const uint8_t *v=amb_user_recipe(index-AMB_MENU_GENERATE);
    return amb_recipe_used(v)?v:0;
}
/* This preset also switches part sources and starts Travel. Give the
 * player those consequences first. The slot colours match HOME. */
static void amb_take_card(unsigned index,const char *number)
{
    unsigned parts=0,written=0;
    for(unsigned k=0;k<4;k++)if(cp_eligible(k)){
        parts|=1u<<k;
        if(!amb.layer[k].generated)written|=1u<<k;
    }
    const unsigned shown=written?written:parts;
    cv_bg=ABG;
    /* Keep the timing cue with the title in the body strip. The
     * preset number shares the shorter description on the next row. */
    amb_text(144,32,song.playing?"On next 4-bar mark":"Apply now",ADIM,19);
    cv_text(12,27,&AF_M,amb_take_recipe.name,AINK);
    amb_text(206,46,number,ADIM,3);
    amb_text(12,46,amb_generate_menu[index].first,AINK,38);
    amb_text(12,61,written?"Switch to Auto":parts?"Already on Auto":"No free pitched layers",parts?AINK:AQUEUE,25);
    for(unsigned k=0;k<4;k++)if(shown&(1u<<k)){
        int x=122+27*k;
        char id[]="L1";id[1]+=k;
        cv_bg=amb_accent(k);
        cv_rect(x,59,23,14,cv_bg);
        amb_text(x+5,61,id,TONO_INK,2);
    }
    cv_bg=ABG;
    amb_text(12,75,written?amb_generate_menu[index].second:parts?
        "These layers get a new melody.":"Use a pitched layer without Arp.",ADIM,36);
    amb_text(12,88,"Your sounds stay at the start.",AINK,36);
    cv_rect(12,101,216,1,ALINE);
    amb_text(12,105,amb_walk_value(0)?"Auto stays on":"Turns Auto on",AINK,24);
    amb_text(12,119,"Keeps your pace and memory.",ADIM,36);
    amb_text(12,133,amb_change()?"Unlocked sounds can change later.":"No automatic sound swaps.",AINK,36);
}
static void amb_generate_card(unsigned index)
{
    const uint8_t *v=amb_generate_selection(index);
    unsigned factory=index<AMB_MENU_GENERATE;
    unsigned players=0,melodies=0,bass=0;
    char number[]="1/6",title[]="User 1";
    if(factory)number[0]+=index;
    else title[5]+=index-AMB_MENU_GENERATE;
    if(amb_take_preview()){amb_take_card(index,number);return;}
    for(unsigned k=0;k<4;k++){
        const amb_layer_t *l=amb.layer+k;
        if(l->generated && amb_chair_on(k)){
            players++;
            if(amb_mono_role(l) && amb_play_mode(k)!=AMB_ARP)bass++;
        }
        if(amb_reply_auto(k) && l->role!=4 && !(amb_controls.reply[k]&7))melodies++;
    }
    cv_bg=ABG;
    amb_text(12,32,!v?"USER PRESET":song.playing?"APPLY AT NEXT 4-BAR MARK":"APPLY NOW",ADIM,30);
    if(factory)amb_text(206,32,number,ADIM,3);
    cv_text(12,48,&AF_M,factory?amb_generate_menu[index].recipe->name:title,AINK);
    if(!v){
        amb_text(12,76,"Empty slot",AINK,18);
        amb_text(12,94,"SAVE stores your Generate settings.",ADIM,36);
        return;
    }
    amb_text(12,69,factory?amb_generate_menu[index].first:"Recall your four Generate settings.",AINK,36);
    amb_text(12,84,factory?amb_generate_menu[index].second:"Keep the sounds in this song.",AINK,36);
    const char *need=v[2]==AMB_ORCHESTRA && melodies<2?"Needs 2 free Auto melodies":
        v[1]==AMB_ACID_PHRASE && !bass?"Acid runs need Auto bass or lead":
        !players?"No active Auto layers":0;
    amb_text(12,106,need?need:"Auto layers only",need?AQUEUE:amb_accent_text(1),36);
    amb_text(12,122,need?"Use SEQ to set a layer to Auto.":"Manual parts and Travel stay.",ADIM,36);
}
static void amb_generate_values(const uint8_t *v)
{
    amb_text(12,5,"RHYTHM",amb_accent_text(0),8);amb_text(79,5,AMB_RHYTHMS[v[0]],AINK,14);
    if(amb_take_preview()){
        amb_text(12,20,"INTERPLAY",amb_accent_text(2),10);amb_text(79,20,AMB_INTERPLAY[v[2]],AINK,14);
        amb_text(12,35,"HANDOFF",amb_accent_text(1),8);amb_text(79,35,amb_crossfade()?"Crossfade":"Release",AINK,12);
        amb_text(175,35,amb_changes[amb_change()],amb_accent_text(3),9);
    }else{
        amb_text(12,20,"PHRASE",amb_accent_text(1),8);amb_text(79,20,AMB_PHRASES[v[1]],AINK,14);
        amb_text(12,35,"INTERPLAY",amb_accent_text(2),10);amb_text(79,35,AMB_INTERPLAY[v[2]],AINK,14);
    }
    amb_text(177,5,"VAR",amb_accent_text(3),4);amb_number(205,5,v[3]&127,AINK);
}
#include "amb_timing_display.h"
#include "amb_zen_compass.h"
static void amb_travel_title(void)
{
    cv_text(16,30,&AF_M,ambr.page==6?AMB_GLO[6]:timing_tab==TIMING_HANDOFFS?"HANDOFFS":"MOVEMENT",SCOPE_INK);
    amb_text(170,35,amb_walk_value(0)?"AUTO ON":"AUTO OFF",SCOPE_INK,9);
}

static void amb_draw(void)
{
    if(ambr.control_activity && (int32_t)(fm1_ms-ambr.control_until)>=0){
        ambr.control_activity=0;ambr.dirty=1;
    }
    unsigned i,k;char b[32];amb_layer_t *l=&amb.layer[ambr.edit_layer];
    unsigned scope=ambr.view==1 && !ambr.help && !amb_proposing() &&
        ((ambr.page==1 && ambr.bank && ambr.detail==1 && amb.layer[ambr.edit_layer].role!=6) ||
        (ambr.page==5 && ambr.fx==6) || ambr.page==6)?ambr.edit_layer+1:0;
    if(ambr.view==2 && ambr.page==4 && !ambr.help && !amb_proposing())scope=AMB_SCOPE_MASTER;
    if(scope!=amb_scope_target || ambr.page!=amb_scope_page){
        amb_scope_target=0;amb_scope_fill=0;amb_scope_page=ambr.page;amb_scope_target=scope;
    }
    lim_meter_on=ambr.view==2 && ambr.page==3 && ambr.fx%5==4 && !ambr.help && !amb_proposing();
    ensemble_metering=(ambr.view==4 && !ambr.help);
    int map=!ambr.help && ((!amb_proposing() && amb_compass_page()) || amb_compass_pick());
    int sky=amb_zen_fullscreen() && ambr.zen_scene==ZEN_COMPASS;
    int movement=ambr.view==2 && ambr.page==7 && !timing_tab && !ambr.help && !amb_proposing();
    if(!map && !sky)
        compass_motion.moving=compass_motion.valid=0;
    if(!ambr.dirty && fm1_ms-ambr.last_draw<(((movement && song.playing) || compass_motion.moving || sky || (map && (explore_open() || travel.aim.left)))?40u:(scope || lim_meter_on || ambr.zen)?80u:(ambr.view==4 || (ambr.view==1 && ambr.page==4))?50u:((ambr.view==1 && (ambr.page==3 || ambr.page==6 || (ambr.page==5 && ambr.fx==4))) || (ambr.view==2 && ambr.page==4))?80u:250u))return;
    ambr.last_draw=fm1_ms;ambr.dirty=0;
    tono_frame_inks=&tono_inks[amb_theme()];
    /* Tono supplies RGB inks independently of the upstream palette. */
    if(ux.mono || ux.light!=!TE_DARK){ux.mono=0;ux.light=!TE_DARK;ux.gen++;}
    static uint8_t was_zen;
    unsigned zen_layout=amb_zen_fullscreen();
    if(zen_layout)zen_layout+=ambr.zen_scene;
    dc_frame(zen_layout!=was_zen || movement!=movement_valid);
    if(!movement)movement_valid=0;
    if(zen_layout!=was_zen){glow_fresh=1;compass_motion.valid=compass_motion.moving=0;}
    was_zen=(uint8_t)zen_layout;
    if(zen_layout){amb_draw_zen();return;}
    /* Only this panel frame needs the two decoded cards. */
    char overview[HELP_TEXT_CAP],hint[HELP_TEXT_CAP];
    char *continued=0;
    int continued_y=0;
    unsigned slot=0,part=0;
    const char *section=0;
    if(ambr.help){
        if(ambr.help>amb_help_pages(&slot))ambr.help=1;
        part=slot/4;slot%=4;
        unsigned first=amb_screen_card(l),second=0;
        if(!ambr.view && !explore_open() && ambr.help>1 && ambr.help<=3+!!ambr.target){
            section=ambr.help==2?"Hold HOME + knobs":ambr.help==3?"Performance shortcuts":"Layer shortcuts";
            first=0;
        }else if(ambr.view==1 && !ambr.page && ambr.help>1 && ambr.help<=1+NELEM(AMB_ROLE)){
            unsigned role=(l->role+ambr.help-2)%NELEM(AMB_ROLE);
            section=AMB_ROLE[role];first=H_role_jobs+role;
        }else if(ambr.help>1){
            second=0;
            first=amb_knob_card(l,slot);
            if(ambr.view==1 && ambr.page==3 && !ambr.bank && slot==3)second=amb_route_card(l);
            if(amb_generate_page() && slot<3){
                unsigned offset=slot?amb_style_count(0):0;
                if(slot==2)offset+=amb_style_count(1);
                first=H_generate_options+offset+2*part;
                if(2*part+1<amb_style_count(slot))second=first+1;
            }
        }
        amb_help_read(overview,hint,first,second);

    }
    if(!ambr.help && ambr.piece_preview<AMB_SCENE_COUNT){
        unsigned index=amb_scene_catalog_index(ambr.piece_preview);
        amb_help_read(overview,hint,1+2*index,2+2*index);
    }else if(!ambr.help && ambr.view==1 && ambr.page==1 && (ambr.local_preset || ambr.proposal!=255)){
        unsigned patch=l->role==6?l->base[P_E0]:l->patch,index=0;
        if(ambr.local_preset){
            index=ambr.local_preset-1;
            unsigned family=amb_family_size(l);
            if(family>1 && index<family){patch=amb_texture_member(patch,index);index=0;}
            else index+=1-family;
        }else patch=ambr.proposal==amb_sound_count(l->role)?amb_auto_sound:amb_sound_from_browser(l->role,ambr.proposal);
        unsigned card=amb_sound_cue_card(l->role,patch,index);
        static unsigned previous;
        static char cached[HELP_TEXT_CAP];
        if(card!=previous){amb_help_read(overview,cached,card,card);previous=card;}
        str_cpy(hint,cached,HELP_TEXT_CAP);
    }
    unsigned header=movement?MOVE_TOP:27;
    cv_begin(240,header,ABG);

    tono_logo(8,6,3,ABG,AINK);
    int proposal=amb_proposing() && !ambr.help;
    if(map){
        amb_text(60,8,explore_open()?"EXPLORE":"JOURNEY",ADIM,9);
        amb_elapsed_text(b,session_time.elapsed/1000u);
        amb_text(146-text_w(&AF_TONO_LABEL,b)/2,8,b,song.playing?AINK:ADIM,11);
        amb_draw_tempo(188,ADIM);amb_text(211,8,amb_clock_tag(),ADIM,3);
    }else if(proposal)cv_text(60,5,&AF_M,ambr.evolve_open?"Layer evolution":"Preview",AINK);
    else{
    amb_text(60,8,ambr.help?"HELP":amb_reply_page()?"REPLIES":ambr.view==4?"ENSEMBLE":ambr.view==0?(ambr.zen?(ambr.zen_scene==ZEN_COMPASS?"COMPASS":ambr.zen_scene==ZEN_AFTERGLOW?"AFTERGLOW":ambr.zen_scene?"TRAIN RIDE":"CONTOUR"):"HOME"):ambr.view==1?"EDIT":ambr.view==2?"GLOBAL":"SAVE",ADIM,10);
    int home_header=!ambr.view && !ambr.help;
    if(!ambr.help && (ambr.view==0 || ambr.view==1 || ambr.view==4)){
        unsigned target=ambr.view==1?ambr.edit_layer+1:ambr.target;
        int queued=amb_octave_delta(0)+(target?amb_octave_delta(target):0);
        int active=amb_bar_octave[target?target-1:0];
        if(!target)for(unsigned k=1;k<4;k++)if(amb_bar_octave[k]!=active){active=0;break;}
        int offset=clamp(queued?queued:active,-3,3);
        if(offset){
            char tag[]="Q+1";tag[0]=queued?'Q':'O';tag[1]=offset<0?'-':'+';
            tag[2]='0'+(offset<0?-offset:offset);amb_text(home_header?92:116,8,tag,AQUEUE,3);
        }
    }
    if(home_header)amb_draw_home_status();
    else{
        if(ambr.view<4 && !ambr.help){
            amb_number(ambr.view==3?(ambr.slot<9?140:132):146,8,ambr.view==0?ambr.target+1:ambr.view==3?ambr.slot+1:ambr.view==2?amb_global_index(ambr.page)+1:ambr.page+1,AINK);
            amb_text(ambr.view==3?149:155,8,ambr.view==0?"/5":ambr.view==3?"/32":ambr.view==2?"/6":"/7",AINK,3);
        }
        amb_text(177,8,song.playing?">":"-",song.playing?TONO_ORANGE:ADIM,1);amb_draw_tempo(188,AINK);amb_text(211,8,amb_clock_tag(),ADIM,3);
    }
    }
    cv_rect(8,25,224,1,ALINE);
    if(movement){
        amb_display(29,20);
        amb_travel_title();
    }
    /* Send the header separately. The body keeps its panel coordinates. */
    cv_blit_cells(0,0);
    cv_begin(240,147-header,ABG);cv_oy=-(int)header;
    if(ambr.help){
        if(ambr.help==1){
            cv_text(12,32,&AF_M,amb_guide_title(l),AINK);
            amb_help_paragraph(54,overview,138,0);
            amb_help_actions(0);
        }else if(section){
            cv_text(12,32,&AF_M,section,AINK);
            if(ambr.view)amb_help_paragraph(54,overview,138,0);
            else amb_help_actions(0);
        }else{
            char label[16]={0},value[24]={0},key[]="1";
            key[0]+=(char)slot;const param_desc_t *d=amb_knob_value(slot,label,value);
            amb_help_limits(hint,d,part);
            if(amb_generate_page() && slot<3){
                unsigned style=amb_gen_style(slot);
                str_cpy(value,(slot==0?AMB_RHYTHMS:slot==1?AMB_PHRASES:AMB_INTERPLAY)[style],sizeof value);
            }
            int x=amb_nav_cap(34,12,key,1,0);
            cv_text(x+3,32,&AF_M,label,AINK);
            amb_text(12,56,"CURRENT",ADIM,8);amb_text(75,56,value,AINK,23);
            int y=amb_help_paragraph(76,overview,138,0);
            y=amb_help_paragraph(y,hint,138,&continued);
            continued_y=y>147?y-147:1;
        }
    }else if(map)amb_compass_draw();
    else if(proposal && (!ambr.view || ambr.proposal==255)){
        /* Standalone preview content is drawn below. */
    }else if(amb_reply_page()){
        amb_text(12,34,"RECEIVER",ADIM,10);amb_text(120,34,"FROM",ADIM,5);amb_text(165,34,"STATE",ADIM,6);
        for(k=0;k<4;k++){
            int y=52+20*k;unsigned r=amb_controls.reply[k]&7;
            cv_bg=k==ensemble_row?ASEL:ABG;cv_rect(8,y,224,19,cv_bg);
            if(k==ensemble_row)cv_rect(8,y,3,18,TONO_ORANGE);
            amb_number(16,y+4,k+1,ADIM);amb_text(30,y+4,amb_patch_name(&amb.layer[k]),AINK,14);
            if(r){
                amb_reply_t *link=&reply_due[k];
                int lit=song.playing && link->lit;
                amb_number(132,y+4,r,TONO_ORANGE);
                amb_text(165,y+4,!amb_reply_auto(k)?"Blocked":!amb_chair_on(r-1)?"Silent":
                    lit?(amb_controls.reply[k]&REPLY_ECHO?"Echo":"Answer"):
                    song.playing && link->cell.count?"Queued":"Ready",lit?TONO_ORANGE:ADIM,8);
            }else amb_text(125,y+4,"Off",ADIM,4);
        }
    }else if(ambr.view==4){
        amb_draw_ensemble();
    }else if(ambr.view==0) {
        amb_draw_home();
    }else if(movement){
        movement_score();
    } else {
        amb_display(29,20);
        if(ambr.view==1){
            cv_text(16,30,&AF_M,uta_edit?"SUNG LYRICS":amb_edit_title(l),SCOPE_INK);
            if(amb_sound_picker() && !uta_edit && !ambr.local_preset){
                unsigned index=ambr.proposal==255?amb_browser_position(l->role,l->role==6?l->base[P_E0]:l->patch):ambr.proposal;
                amb_text(83,35,amb_sound_group(l->role,index),amb_accent_text(0),14);
            }
            amb_text(151,35,"L",SCOPE_INK,1);amb_number(158,35,ambr.edit_layer+1,SCOPE_INK);
            amb_text(173,35,AMB_ROLE[l->role],SCOPE_INK,8);
        }else if(ambr.view==3){
            unsigned state=amb_slot_state[ambr.slot];
            amb_slot_title(&amb_draft,29);
            amb_text(153,34,amb_save_slot==ambr.slot+1?"QUEUED":ambr.overwrite?"REPLACE?":
                state==AMB_SAVED?(amb_name_only?"RENAME":"SAVED"):state==AMB_EMPTY?"EMPTY":"UNREADABLE",SCOPE_INK,12);
        }else if(ambr.page>=6){
            amb_travel_title();
        }else cv_text(16,30,&AF_M,AMB_GLO[ambr.page],SCOPE_INK);
        cv_bg=ABG;
        int lyric_top=72;
        if(uta_edit){
            unsigned k=uta_edit-1;
            int proposed=uta_draft_state(k)!=UTA_CURRENT;
            for(int row=0;row<=proposed;row++){
                unsigned voice=row?uta_language:l->base[P_VLANG];
                unsigned choice=row?uta_selection():l->base[P_VLYR];
                unsigned form=choice & 3;
                const char *name=form==UTA_SONG1 || form==UTA_SONG2 ?
                    uta_songs[uta_text_lang(voice,choice)==LG_JA][form-1] : uta_forms[form==UTA_DRIFT?2:0];
                int y=54+15*row;
                amb_text(12,y,row?"PROPOSED":"CURRENT",row?AQUEUE:ADIM,9);
                amb_text(78,y,name,AINK,24);
                amb_text(179,y,voice==LG_ES?"Spanish":"Japanese",ADIM,12);
            }
            lyric_top+=proposed*15;
        }
        if(uta_edit && uta_form){
            unsigned k=uta_edit-1;
            unsigned now=uta_current_line(k);
            int center=uta_read_line(now);
            int first=clamp(center-1,0,uta_last_readable(now)-3);
            for(int i=0;i<4;i++){
                unsigned number=first+i;
                int y=lyric_top+i*15;
                char line[UTA_CAP];
                uta_line_at(k,uta_words,uta_form,number,line);
                if(number==now)cv_rect(8,y-1,224,14,SCOPE_BG);
                if(number==(unsigned)center)cv_rect(8,y-1,2,14,AQUEUE);
                cv_bg=number==now?SCOPE_BG:ABG;
                amb_text(15,y+2,line,number==now?amb_accent_text(0):ADIM,UTA_CAP-1);
                cv_bg=ABG;
            }
        }else if(uta_edit){
            unsigned end=UTA_CAP-1;
            while(end>uta_cursor+1u && uta_draft[end-1]==' ')end--;
            int left=12,y=lyric_top;
            for(unsigned j=0;j<end;j++){
                char letter[2]={uta_draft[j],0};
                int width=letter[0]==' '?5:1+text_w(&AF_M,letter);
                if(letter[0]!=' ' && (!j || uta_draft[j-1]==' ')){
                    char word[UTA_CAP];unsigned n=0;
                    while(j+n<end && uta_draft[j+n]!=' '){word[n]=uta_draft[j+n];n++;}
                    word[n]=0;
                    if(left>12 && left+text_w(&AF_M,word)+(int)n>227){left=12;y+=22;}
                }
                if(left+width>227){left=12;y+=22;}
                cv_text(left,y,&AF_M,letter,j==uta_cursor?AQUEUE:AINK);
                if(j==uta_cursor)cv_rect(left,y+16,width,2,AQUEUE);
                left+=width;
            }
        }else if(ambr.view==1 && ambr.page==0) {
            cv_rect(12,97,83,1,ALINE);if(ambr.proposal!=255)cv_rect(130,97,83,2,TONO_ORANGE);
            amb_text(12,58,ambr.handoff[ambr.edit_layer]?"NEXT":"CURRENT",ADIM,12);amb_text(130,58,"PROPOSED",ADIM,12);
            amb_text(12,78,AMB_ROLE[l->role],AINK,12);amb_text(130,78,ambr.proposal==255?"-":AMB_ROLE[ambr.proposal],AQUEUE,12);
        } else if(ambr.view==1 && ambr.page==1) {
            if(amb_sound_picker() && ambr.proposal!=255)amb_sound_preview(l,ambr.proposal,hint);
            else if(l->role!=6 && ambr.bank){
                static const char *const group[3]={"ENGINE","FILTER","PLAY"};
                amb_text(12,54,ENGINES[l->engine]->name,ADIM,12);amb_text(125,54,l->engine==ENGI_AMB_A22 && !ambr.detail?"MIX":group[ambr.detail],AINK,12);
                if(ambr.detail==1)amb_wave_plot(0);
                else for(i=0;i<4;i++){
                    unsigned id=amb_sound_id(l,1,i);const param_desc_t *d=amb_param_desc(l,id);char val[24];const char *unit=0;
                    int width=(l->base[id]-d->min)*78/(d->max-d->min?d->max-d->min:1);param_format(d,l->base[id],val,&unit);
                    amb_text(12,73+i*18,d->label,ADIM,10);amb_text(76,73+i*18,val,AINK,10);
                    cv_rect(150,76+i*18,78,4,ALINE);cv_rect(150,76+i*18,width,4,AINK);
                }
            }else{
                
                amb_text(12,60,l->role==6?(ambr.bank==0?"SOURCE":ambr.bank==1?"PLAYBACK":"CHARACTER"):"PATCH",ADIM,12);
                unsigned preset=amb_controls.sound_preset[ambr.edit_layer];
                const char *subtitle=amb_saved_voicing(l,preset);
                const char *title=subtitle && preset<=amb_family_size(l) && amb_family_size(l)>1?amb_sound_preset_name(l,0):amb_current_sound(l);
                if(l->role==5 && amb_texture_member(l->patch,0)==22){
                    title="Voices";
                    subtitle=amb_patch_name(l);
                }
                cv_text(12,76,&AF_M,title,AINK);
                if(subtitle)amb_text(12,94,subtitle,ADIM,30);
                if(amb_uta(l))amb_text(12,120,uta_line(ambr.edit_layer),AINK,UTA_CAP-1);
                if(amb_mic_page()){
                    const amb_take_t *t=amb_current_take();
                    amb_text(12,subtitle?109:103,amb_capture_page?(take_rec.frames?"Recording":"Waiting for USB audio"):t->length?"Recorded take":"No recording",AINK,32);
                    if(amb_capture_page)cv_rect(12,123,210*take_rec.frames/AMB_TAKE_FRAMES,3,TONO_ORANGE);
                    else if(t->length){
                        char note[8];str_cpy(note,N_NOTE[t->root%12],6);
                        unsigned len=0;while(note[len])len++;
                        note[len]=(char)('0'+t->root/12-1);note[len+1]=0;
                        amb_text(12,121,t->period_q8?"Matched root":"Reference root",ADIM,20);amb_text(99,121,note,AINK,5);
                    }
                }else{amb_text(12,subtitle?111:102,ENGINES[l->engine]->name,ADIM,12);amb_number(188,113,l->patch+1,AINK);}
            }
        } else if(ambr.view==1 && ambr.page==2) {
            amb_scope(106);
            if(l->role==4){
                for(i=0;i<4;i++){
                    unsigned id=amb_envelope_id(l,i);
                    const param_desc_t *d=amb_param_desc(l,id);
                    int height=clamp((l->base[id]-d->min)*46/(d->max-d->min),0,46);
                    cv_rect(29+i*50,106-height,25,height,DISPLAY_TRACE);
                    cv_rect(29+i*50,105-height,25,2,TONO_ORANGE);
                }
                amb_text(17,112,"HIT PARAMETERS",SCOPE_INK,18);
            }else if(l->role==6 && l->base[P_E1]==3){
                int start=19+2*clamp(l->base[P_E4],0,100);
                int end=19+2*clamp(l->base[P_E5],0,100);
                cv_line(19,82,219,82,DISPLAY_GRID);
                cv_rect(start,79,end>start?end-start:1,7,DISPLAY_TRACE);
                cv_line(start,74,start,90,TONO_ORANGE);
                cv_line(end,74,end,90,TONO_ORANGE);
                amb_text(17,112,"ONE-SHOT REGION",SCOPE_INK,18);
            }else{
                int peak=23+l->base[P_ATK]/3,hold=peak+6+l->base[P_DEC]/2;
                int release=215-l->base[P_REL]/3,sustain=106-l->base[P_SUS]*48/127;
                cv_line(19,106,peak,58,DISPLAY_TRACE);
                cv_line(peak,58,hold,sustain,DISPLAY_TRACE);
                cv_line(hold,sustain,release,sustain,DISPLAY_TRACE);
                cv_line(release,sustain,219,106,DISPLAY_TRACE);
                tono_disc(peak,58,2,TONO_ORANGE);tono_disc(hold,sustain,2,TONO_ORANGE);
                tono_disc(release,sustain,2,TONO_ORANGE);
                amb_text(17,112,"NOTE ON",SCOPE_INK,8);amb_text(174,112,"RELEASE",SCOPE_INK,8);
            }
            cv_bg=ABG;
        } else if(ambr.view==1 && ambr.page==3) {
            unsigned shape=amb_second_editor()?amb_edit_second()->wave:trk[ambr.edit_layer].p[P_LWAVE];uint32_t rnd=amb_edit_random();uint32_t ph=amb_lfo_phase(ambr.edit_layer);int last=0;
            amb_scope(75);
            for(i=0;i<=200;i++){
                int y=75-lfo_shape(shape,rnd,i*21474836u)*17/32768;
                if(i){cv_line(18+i,last,19+i,y,DISPLAY_TRACE);cv_rect(19+i,y+1,1,1,DISPLAY_TRACE);}
                last=y;
            }
            int x=19+(int)((ph>>16)*200u/65536u),y=75-lfo_shape(shape,rnd,ph)*17/32768;
            cv_line(x,55,x,95,TONO_ORANGE);tono_disc(x,y,3,TONO_ORANGE);
            amb_lfo_range(ambr.edit_layer,amb_edit_dest(l));cv_bg=ABG;
            if(!ambr.bank){char label[16],dest[24];amb_knob_value(3,label,dest);
            amb_text(10,133,amb_route_groups[amb_route_group(amb_edit_dest(l))],ADIM,12);amb_text(84,133,dest,AINK,18);}
        } else if(ambr.view==1 && ambr.page==4 && amb_arp_active(l)){
            amb_draw_arp(ambr.edit_layer);
        } else if(amb_melody_editor()){
            amb_draw_melody(ambr.edit_layer);
        } else if(ambr.view==1 && ambr.page==4) {
            amb_display(49,75);
            unsigned lane=ambr.edit_layer,at=ambr.playhead[lane]&15;
            const uint8_t *pitch=l->generated?ambr.recent[lane]:l->notes;
            for(i=0;i<16;i++){
                int x=20+27*i/2,n=l->role==4?(l->drums[ambr.lane]>>i)&1u:pitch[i];
                int height=l->generated || l->role==4?21:6+l->velocity[i]*26/127;
                if(n && l->role!=4){
                    const char *name=N_NOTE[n%12];
                    amb_text(x-text_w(&AF_TONO_LABEL,name)/2,51,name,i==ambr.cursor?amb_accent_text(lane):SCOPE_INK,3);
                }
                if(i%4==0)cv_rect(x-4,63,9,1,DISPLAY_GRID);
                cv_rect(x-4,98-(n?height:1),9,n?height:1,n?(amb_theme()?amb_accent(lane):DISPLAY_TRACE):DISPLAY_GRID);
                if(song.playing && ambr.playhead_valid[lane] && at==i)cv_rect(x-4,101,9,2,TONO_ORANGE);
                if(i==ambr.cursor){cv_line(x-4,108,x,105,SCOPE_INK);cv_line(x,105,x+4,108,SCOPE_INK);}
            }
            amb_text(17,112,l->generated?"AUTO":amb_melody_layer(l) && amb_melody_mode(ambr.edit_layer)?melody_modes[amb_melody_mode(ambr.edit_layer)]:"MANUAL",SCOPE_INK,12);
            amb_text(175,112,"16 STEPS",SCOPE_INK,9);cv_bg=ABG;
            amb_text(10,132,"PLAY",ADIM,5);
            char note[8];
            if(song.playing && ambr.playhead_valid[lane]){
                amb_number(41,132,at+1,AQUEUE);
                if(l->role!=4){amb_pitch_label(note,pitch[at]);amb_text(61,132,note,AQUEUE,5);}
            }else amb_text(40,132,"-",ADIM,1);
            if(l->role==4)amb_text(98,132,amb_drum_lanes[ambr.lane],AINK,12);
            else{
                amb_text(123,132,"EDIT",ADIM,5);amb_number(154,132,ambr.cursor+1,AINK);
                amb_pitch_label(note,pitch[ambr.cursor]);amb_text(176,132,note,amb_accent_text(lane),5);
            }
        } else if(ambr.view==1 && ambr.page==6) {
            amb_eq_plot(amb.layer_eq[ambr.edit_layer],ambr.edit_layer+1);
            amb_text(12,130,"LAYER SPECTRUM / EQ (DB)",ADIM,35);
        } else if(ambr.view==1 && ambr.page==5) {
            cv_text(12,53,&AF_M,amb_layer_fx_names[ambr.fx%8],AINK);
            if(ambr.fx==6)amb_wave_plot(1);
            else amb_fx_diagram(ambr.edit_layer,ambr.fx);
        } else if(ambr.view==2 && ambr.page==0) {
            amb_drift_display();
        } else if(ambr.view==2 && ambr.page==2) {
            amb_display(49,94);

            for(k=0;k<2;k++){
                int y=53+k*23;
                unsigned style=amb_gen_style(k);
                amb_policy_t preview=amb.policy;preview.active[k]=(uint8_t)style;
                if(ambr.generate_queued==AMB_CP_TAKE || ambr.gen_edit[k] || amb.policy.pending[k]!=255)amb_text(209,y,"Q",TONO_ORANGE,1);
                amb_text(17,y,k==0?"RHYTHM":"PHRASE",amb_theme()?amb_accent_text(k):DISPLAY_TRACE,10);
                amb_text(88,y,k==0?AMB_RHYTHMS[style]:AMB_PHRASES[style],SCOPE_INK,24);
                /* A miniature score for pitch-based modes. The older phrase
                 * modes describe rhythmic gates, so retain their gate view. */
                if(k==1 && style>=AMB_ACID_PHRASE){
                    static const uint8_t contour[][8]={
                        {1,0,3,5,0,2,4,1}, {2,4,3,1,2,6,5,3},
                        {2,4,3,1,2,6,5,3}, {2,5,3,2,5,6,3,2}, {1,3,3,2,4,5,3,2}
                    };
                    int previous=y+17;
                    for(unsigned t=0;t<24;t++){
                        unsigned j=t%8, pass=t/8;
                        int x=19+pass*70+j*8;
                        unsigned pitch=contour[style-AMB_ACID_PHRASE][j];
                        if(style==AMB_COUNTERPOINT)cv_rect(18+t*8,y+20,8,1,amb_accent(0));
                        int accent=0;
                        if(style==AMB_DRIFT && pass && (j==3 || (pass==2 && j==6))){
                            pitch+=2;accent=1;
                        }else if(style==AMB_MARKOV && pass && (j==2 || j==5)){
                            pitch=pass==1?1:4;accent=1;
                        }
                        int py=y+20-pitch;
                        if(style==AMB_ACID_PHRASE && !pitch)continue;
                        uint16_t ink=accent?TONO_ORANGE:amb_theme()?amb_accent(k):DISPLAY_TRACE;
                        if(j && (style!=AMB_ACID_PHRASE || j==3 || j==6))
                            cv_line(x-4,previous,x,py,ink);
                        cv_rect(x,py,5,style==AMB_ACID_PHRASE && !j?3:2,ink);
                        previous=py;
                    }
                    continue;
                }
                int prev=y+17;
                for(i=0;i<26;i++){
                    int x=19+i*8;
                    if(k==0){
                        int on=amb_rhythm_event(&preview,i,0,40);
                        cv_rect(x,y+(on?12:16),5,on?5:1,on?(amb_theme()?amb_accent(k):DISPLAY_TRACE):DISPLAY_GRID);
                    }else{
                        int next=y+17-(amb_phrase_event(&preview,i*16,0)?5:0);
                        if(i)cv_line(x-8,prev,x,next,amb_theme()?amb_accent(k):DISPLAY_TRACE);prev=next;
                    }
                }
            }
            unsigned interplay=amb_gen_style(2);
            amb_text(17,100,"INTERPLAY",amb_theme()?amb_accent_text(2):DISPLAY_TRACE,10);
            amb_text(88,100,AMB_INTERPLAY[interplay],SCOPE_INK,24);
            if(ambr.generate_queued==AMB_CP_TAKE || ambr.gen_edit[2] || amb.policy.pending[2]!=255)amb_text(209,100,"Q",TONO_ORANGE,1);
            amb_score(interplay);
            cv_bg=ABG;
        } else if(ambr.view==2 && ambr.page==3) {
            if(ambr.fx%5==4)amb_limiter_plot();else {
            amb_display(49,75);
            cv_text(17,50,&AF_M,amb_master_fx_names[ambr.fx%5],SCOPE_INK);
            if(ambr.fx%4==0)amb_text(162,58,N_RTYPE[fx.rtype<NELEM(N_RTYPE)?fx.rtype:0],TE_LIGHT?amb_accent_text(1):DISPLAY_TRACE,11);
            if(ambr.fx%4==1)amb_text(162,58,N_DLYTYPE[amb.global[G_DTYPE]],TE_LIGHT?amb_accent_text(1):DISPLAY_TRACE,11);
            const char *const names[]={"SIZE","MIX","DEPTH","CLIP"};
            const unsigned ids[]={G_RSIZE,G_DMIX,G_CDEPTH,G_CLIP};
            unsigned id=ids[ambr.fx%4], v=amb.global[id], max=GP[id].max;
            if(ambr.fx%4<2)amb_space_plot(ambr.fx%4==0,102,ambr.fx%4?v:127,DISPLAY_TRACE);
            else for(i=0;i<25;i++){
                int x=19+i*8,h=4+i*22/24;
                cv_rect(x,101-h,6,h,i*max<25*v?DISPLAY_TRACE:DISPLAY_GRID);
            }
            if(ambr.fx%4>=2){int x=19+v*198/max;cv_line(x,73,x,103,TONO_ORANGE);}
            amb_text(17,112,names[ambr.fx%4],SCOPE_INK,6);amb_number(189,112,v*100/max,SCOPE_INK);
            amb_text(208,112,"%",SCOPE_INK,1);cv_bg=ABG;
            amb_text(10,132,ambr.fx%4==0 && fx.rtype!=amb.global[G_RTYPE]?"ECO: LIGHTER EFFECT ACTIVE":"SHARED MASTER PROCESSING",ADIM,32);}
        } else if(ambr.view==2 && ambr.page==1) {
            amb_display(49,75);cv_text(17,51,&AF_M,N_NOTE[amb.key],SCOPE_INK);
            amb_text(43,58,amb.scale==0?"MINOR":amb.scale==1?"MAJOR":amb.scale==2?"DORIAN":"LYDIAN",TE_LIGHT?amb_accent_text(1):DISPLAY_TRACE,8);
            for(i=0;i<12;i++){
                int x=17+i*17;unsigned in=(amb_pool()>>i)&1u;
                cv_bg=i==0?TONO_ORANGE:in?DISPLAY_TRACE:DISPLAY_GRID;cv_rect(x,77,15,24,cv_bg);
                amb_text(x+1,85,N_NOTE[(amb.key+i)%12],in?(TE_LIGHT?TONO_INK:SCOPE_BG):SCOPE_INK,2);
            }
            cv_bg=SCOPE_BG;amb_text(17,112,"NOTE POOL",SCOPE_INK,10);
            if(amb_clock_request){
                if(song.playing){
                    unsigned beat=((ambr.step-1)>>2)&3;
                    for(i=0;i<4;i++)cv_rect(155+17*i,114,15,4,i==beat?TONO_ORANGE:DISPLAY_GRID);
                }else{
                    const char *cue=midi_clock.armed?"Armed for pulse":midi_clock.lost?"Clock lost":midi_clock.bpm?"Clock ready":"Waiting for clock";
                    amb_text(219-text_w(&AF_TONO_LABEL,cue),112,cue,SCOPE_INK,20);
                }
            }
            cv_bg=ABG;
        } else if(ambr.view==2 && ambr.page==7){
            amb_handoffs();
        } else if(ambr.view==2 && ambr.page==4) {
            amb_eq_plot(amb.eq,0);
            amb_text(12,130,"MIX SPECTRUM / EQ (DB)",ADIM,34);
        } else if(ambr.view==2 && ambr.page==5){
            for(i=0;i<THEME_COUNT;i++){
                int y=55+26*i;
                unsigned theme=(i+THEME_TE_DARK)%THEME_COUNT;
                int selected=theme==amb_theme();
                cv_bg=selected?ASEL:ABG;cv_rect(8,y,224,22,cv_bg);
                if(selected)cv_rect(8,y,3,22,TONO_ORANGE);
                amb_text(17,y+6,theme_names[theme],AINK,32);
            }
        } else if(ambr.view==3) {
            for(i=0;i<AMB_SLOTS;i++){
                int x=9+28*(i%8),y=53+23*(i/8),selected=i==ambr.slot;
                unsigned state=amb_slot_state[i];
                cv_bg=selected?AINK:ASEL;
                cv_rect(x,y,26,20,cv_bg);
                unsigned icon=selected?amb_draft.icon:i+1==amb_save_slot?amb_capture_tag.icon:amb_tags[i].icon;
                amb_number(x+(i<9?9:5),y+(icon?0:5),i+1,selected?ABG:state==AMB_EMPTY?ADIM:AINK);
                if(icon)amb_role_symbol(x+7,y+11,icon-1,amb_slot_ink(icon-1,cv_bg));
                else if(state!=AMB_EMPTY || i+1==amb_save_slot)
                    cv_rect(x,y+17,26,3,selected || i+1==amb_save_slot?TONO_ORANGE:state==AMB_SAVED?AINK:AQUEUE);
            }
            cv_bg=ABG;
        }
    }
    if(ambr.evolve_open && !ambr.help){
        cv_bg=ABG;
        amb_text(15,34,"LAYER",ADIM,8);amb_number(48,34,ambr.evolve_layer+1,AINK);
        amb_text(66,34,AMB_ROLE[amb.layer[ambr.evolve_layer].role],AINK,15);

        for(unsigned option=0;option<2;option++){
            int y=64+option*45,selected=ambr.evolve_mode==option;
            cv_bg=selected?ASEL:ABG;
            if(selected){cv_rect(8,y,224,34,cv_bg);cv_rect(8,y,3,34,AQUEUE);}
            cv_text(18,y+8,&AF_M,option?"Change layer type":"Keep type / change sound",AINK);
        }
        cv_bg=ABG;
    }else if(!ambr.help && ambr.local_preset && amb_generate_page() && ambr.local_preset<=AMB_ALL_GENERATE){
        amb_generate_card(ambr.local_preset-1);
    }else if(!ambr.help && ambr.local_preset && amb_local_count()){
        cv_bg=ABG;
        const char *subject=ambr.page==1 && ambr.view==1?(amb_current_sound(l)):"PROPOSED VARIATION";
        if(amb_generate_page() && ambr.local_preset>AMB_ALL_GENERATE)subject="SAVE GENERATOR";
        amb_text(16,62,subject,ADIM,32);
        unsigned index=ambr.local_preset-1;
        int gen=amb_generate_page();
        if(gen){
            unsigned slot=(index-AMB_MENU_GENERATE)%AMB_USER_GENERATE;
            const uint8_t *v=amb_user_recipe(slot);
            char title[]="User 1";
            title[5]+=(char)slot;
            cv_text(16,79,&AF_M,title,AINK);
            if(amb_recipe_used(v)){
                amb_text(16,102,AMB_RHYTHMS[v[0]],AINK,20);amb_text(100,102,AMB_PHRASES[v[1]],AINK,20);
                amb_text(16,118,AMB_INTERPLAY[v[2]],ADIM,20);amb_number(100,118,v[3]&127,ADIM);
            }else amb_text(16,102,"Empty slot",AINK,12);
        }else if(ambr.view==1 && ambr.page==1){
            cv_text(16,79,&AF_M,amb_sound_preset_name(l,index),AINK);
            amb_help_paragraph(105,hint,175,0);
        }else cv_text(16,79,&AF_M,amb_page_bank()->name[index],AINK);
    }else if(!ambr.help && ambr.reset_pending){
        cv_bg=ABG;
        amb_text(16,61,"RESTORE THIS TRACK?",AQUEUE,30);
        amb_text(16,81,"LAST LOADED PIECE VERSION",ADIM,31);
        amb_text(16,101,"SOUND / MACROS / PATTERN",ADIM,31);
    }else if(!ambr.help && ambr.piece_preview!=255) {
        cv_bg=ABG;
        unsigned preview=ambr.piece_preview;
        amb_text(16,44,"PRESET",ADIM,30);
        amb_text(62,44,amb_piece_group(preview),AQUEUE,14);
        if(preview<AMB_SCENE_COUNT){
            const char *name=amb_scene_text(preview);
            cv_text(16,64,&AF_M,name,AINK);
            amb_text(16,96,overview,ADIM,39);
            amb_text(16,112,hint,ADIM,39);
        }else{
            cv_text(16,64,&AF_M,"USER SLOT",AINK);
            amb_number(113,69,preview-AMB_SCENE_COUNT+1,AINK);
            amb_slot_title(&amb_tags[preview-AMB_SCENE_COUNT],94);
        }
    }
    cv_oy=0;cv_blit_cells(0,header);
    cv_begin(240,93,ABG);
    if(!ambr.help)
        cv_rect(8,0,224,1,ALINE);
    const char *notice=0;
    char gain[40]="LAYER GAIN ";
    if(uta_edit && !ambr.help){
        if(ambr.notice[0] && fm1_ms-ambr.notice_ms<2500u)notice=ambr.notice;
    }else if(!ambr.help){
        if(ambr.view==1 && ambr.level_feedback_active &&
           ambr.level_feedback_target==ambr.edit_layer+1 && fm1_ms-ambr.level_feedback_ms<1200u){
            fmt_int(gain+11,l->level*100/127);
            char *end=gain+11+str_len(gain+11);end[0]='%';end[1]=0;
            notice=gain;
        }else if(!proposal){
            if(recall_bar && !ambr.view){
                char *end=gain;
                unsigned dest=ambr.preset_position;
                if(dest<AMB_SCENE_COUNT)str_cpy(end,amb_scene_text(dest),24);
                else{str_cpy(end,"SLOT ",6);fmt_int(end+5,dest-AMB_SCENE_COUNT+1);}
                end+=str_len(end);*end++=' ';
                fmt_int(end,recall_bar);end+=str_len(end);*end++='/';fmt_int(end,recall_bars);notice=gain;
            }else if(ambr.notice[0] && fm1_ms-ambr.notice_ms<2500u)notice=ambr.notice;
            else if(ambr.generate_queued==AMB_CP_TAKE && amb_generate_page())notice="Auto at next 4-bar mark";
            else if(ambr.generate_queued && amb_generate_page())notice="Queued for next four-bar downbeat";
            else if(amb_tail_any())notice=ambr.handoff[4] || ambr.handoff[5]?"Crossfade":"Old sound releasing";
            else if(amb_monitor_requested)notice="FX bypassed";
        }
    }
    if(ambr.help){
        if(continued)amb_help_paragraph(continued_y,continued,61,0);
        else if(ambr.help==1)amb_help_actions(1);
    }
    amb_footer(l);
    if(proposal && amb_generate_page() && ambr.local_preset && ambr.local_preset<=AMB_ALL_GENERATE){
        const uint8_t *values=amb_generate_selection(ambr.local_preset-1);
        if(values)amb_generate_values(values);
    }
    if(proposal && ambr.piece_preview!=255){
        amb_text(12,4,"HANDOFF",amb_accent_text(0),11);
        cv_rect(12,18,18,2,amb_accent(0));
        cv_text(12,22,&AF_M,amb_handoff_names[recall_layers],AINK);
        if(recall_layers){
            amb_text(132,4,"LENGTH",amb_accent_text(1),11);
            cv_rect(132,18,18,2,amb_accent(1));
            fmt_int(b,4u<<recall_length);str_cpy(b+str_len(b)," bars",6);
            cv_text(132,22,&AF_M,b,AINK);
        }
    }
    if(map && proposal && !explore_open())amb_compass_detail();
    if(proposal && ambr.evolve_open){
        if(ambr.evolve_queued)amb_text(15,10,"Queued for next bar",AQUEUE,24);
        else if(ambr.evolve_role==255)amb_text(15,10,"No eligible role",ADIM,24);
    }
    if(ambr.help || (proposal && !explore_open()))goto finish_footer;
    if(ambr.view==3 && amb_save_slot==ambr.slot+1){
        amb_text(12,10,amb_save_bytes?"Song and label captured":"Label captured",AINK,30);
        amb_text(12,28,"Writes when playback stops",ADIM,32);
    }else if(!(ambr.view==2 && ambr.page==5))for(unsigned divider=1,k=0;k<4;k++) {
        char label[16]={0},value[24]={0};amb_knob_value(k,label,value);if(!label[0])continue;cv_bg=ABG;
        /* Explore uses two full-width captions for its paired axes. */
        int width=explore_open()?114:amb_melody_editor() && !amb_manual_arp_page()?76:57;
        int left=9+k*width;
        /* An unassigned knob still occupies its physical slot. */
        for(;divider<=k;divider++)cv_rect(5+divider*width,4,1,39,ALINE);
        uint16_t accent=amb_theme()?amb_accent(k):TONO_ORANGE;
        amb_text(left,4,label,amb_theme()?amb_accent_text(k):ADIM,9);
        if(!amb_link_card(k,left,value,amb_theme()?amb_accent_text(k):accent))cv_rect(left,19,17,2,accent);
        if(text_w(&AF_M,value)<=width-3)cv_text(left,24,&AF_M,value,AINK);
        else amb_text(left,27,value,AINK,width==114?18:width==76?12:9);
        if(amb_theme() && ambr.view==0 && !proposal){
            for(int tick=0;tick<9;tick++)cv_rect(left+5*tick,41,4,2,
                tick*100<9*amb_home_meter?accent:ALINE);
        }
    }
    cv_bg=ABG;
finish_footer:
    if(notice){
        GFX_HOOK_COVER(4,76,236,89);
        tono_round(4,76,232,13,2,AINK);
        cv_rect(4,78,2,9,amb_primary_accent());
        cv_text_in(4,76+CAP_IN(TONO_LABEL,13),232,&AF_TONO_LABEL,notice,ABG,AINK);
    }

    if(!ambr.help && !proposal && (!notice || (notice!=gain && notice!=ambr.notice)))amb_auto_toast();
    cv_blit_cells(0,147);
    (void)b;
}
