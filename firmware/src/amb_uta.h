/* SPDX-License-Identifier: GPL-3.0-only */
/* The active, incoming and reset scores own their lines separately. Voices
 * still read the original singing engine's per-track lyric at note onset. */
enum { UTA_CAP = 32, UTA_DRIFT_LOOKAHEAD = 4 };
typedef char uta_line_t[UTA_CAP];
static const char uta_default[] = "hi ga shizumu tsuki ga noboru";
static const char *const uta_phrases[] = {
    uta_default, "hoshi no uta", "kaze ga fuku", "ame no oto",
    "umi wa shizuka", "yoru ga akeru"
};
static uint8_t uta_phrase __attribute__((section(".pool")));
static uint8_t uta_form, uta_language, uta_words, uta_draft_hold;
static const char *const uta_es_phrases[] = {"la luz del mar", "vuelve la marea", "canta la lluvia", "bajo la luna"};
static const char *const uta_songs[2][2] = {{"Song - Sal y luz","Song - Tras la lluvia"},{"Song - Shio no uta","Song - Ame no niwa"}};
static const char *const uta_forms[] = {"Phrase", "Song", "Drift"};
static unsigned uta_form_index(void)
{
    return uta_form == UTA_DRIFT ? 2 : !!uta_form;
}
static int uta_selection(void)
{
    return uta_form && uta_language != uta_words ? uta_form | 4 : uta_form;
}
static int uta_applied(unsigned k)
{
    return !ambr.handoff[k] && trk[k].p[P_VLYR]==uta_selection() && trk[k].p[P_VLANG]==uta_language;
}
static int uta_browse_line; /* -1 follows the singer */
static unsigned uta_current_line(unsigned k)
{
    uint32_t next=sing[k].phr;
    if (!next || sing[k].rst || sing[k].gen!=lyr_gen[k] || !uta_form ||
        sing[k].lyr!=uta_program(uta_language, uta_selection()) || ambr.handoff[k]) return 0;
    return uta_form==UTA_DRIFT ? next-1 : (next-1)&7u;
}
static int uta_last_readable(unsigned now)
{
    return uta_form==UTA_DRIFT ? (int)now+UTA_DRIFT_LOOKAHEAD : 7;
}
static int uta_read_line(unsigned now)
{
    return uta_browse_line<0 ? (int)now : clamp(uta_browse_line,0,uta_last_readable(now));
}
static uta_line_t uta_live[4] __attribute__((section(".pool")));
static uta_line_t uta_pending[4] __attribute__((section(".pool")));
static uta_line_t uta_reset[4] __attribute__((section(".pool")));
static uta_line_t uta_draft;
static uint8_t uta_edit, uta_cursor;

static int amb_uta(const amb_layer_t *l)
{
    return l->role == 0 && l->patch == AMB_UTA_SLOT && l->engine == ENGI_VOICE;
}
static int amb_opera(const amb_layer_t *l)
{
    return l->engine==ENGI_VOICE && !l->role && l->patch>=AMB_MEZZO_SLOT && l->patch<=AMB_ARIA_SLOT;
}
static const char *uta_line(unsigned k)
{
    return uta_live[k][0] ? uta_live[k] : uta_default;
}

static unsigned uta_length(void)
{
    unsigned n=UTA_CAP-1;
    while(n && uta_draft[n-1]==' ') n--;
    return n;
}
enum { UTA_CURRENT, UTA_READY, UTA_BLANK };
static int uta_draft_state(unsigned k)
{
    unsigned n=uta_length();
    if(!uta_form && !n)return UTA_BLANK;
    if(amb.layer[k].base[P_VLYR]!=uta_selection() || amb.layer[k].base[P_VLANG]!=uta_language)return UTA_READY;
    return !uta_form && (str_len(uta_line(k))!=n || memcmp(uta_line(k),uta_draft,n)) ? UTA_READY : UTA_CURRENT;
}

/* On disk only. These 32 mixer/matrix/operator baselines are byte-valued
 * on a VOICE track. Using their spare high bytes keeps old slot offsets and
 * leaves the full mic take and manual note/velocity pattern available.
 * All parameters are expanded back to signed 16-bit before validation. */
_Static_assert(P_FM4_LEVEL - P_M1SRC + 1 == UTA_CAP, "lyric wire span");
static int uta_wire(amb_layer_t *l, uta_line_t line, int write)
{
    for (unsigned i = 0; i < UTA_CAP; i++) {
        int16_t *v = &l->base[P_M1SRC + i];
        if (write) {
            if (*v != (int8_t)*v) return 0;
            *v = (int16_t)((uint8_t)*v | ((uint16_t)(uint8_t)line[i] << 8));
        } else {
            unsigned c = (uint16_t)*v >> 8;
            if (c && c != ' ' && c != '-' && (c < 'a' || c > 'z')) return 0;
            line[i] = (char)c;
            *v = (int8_t)*v;
        }
    }
    return line[UTA_CAP - 1] == 0;
}

static void uta_load_draft(const char *line)
{
    unsigned n = str_len(line);
    memset(uta_draft, ' ', UTA_CAP - 1);
    memcpy(uta_draft, line, n);
    uta_draft[UTA_CAP - 1] = 0;
    uta_cursor = 0;
}

static unsigned uta_factory_count(void)
{
    return uta_language == LG_JA ? NELEM(uta_phrases) : NELEM(uta_es_phrases);
}
static const char *uta_factory_phrase(unsigned i)
{
    return uta_language == LG_JA ? uta_phrases[i] : uta_es_phrases[i];
}
/* A layer's editable line stays available even while a full song or Drift is selected. */
static void uta_choose_phrase(unsigned k, int delta)
{
    unsigned n = uta_factory_count();
    int index = uta_form ? (int)(n + uta_form) : uta_phrase==255 ? (delta>0?-1:0) : uta_phrase;
    uta_words=uta_language;
    index = amb_wrap((int)index + delta, n + UTA_FORMS);
    uta_form = index > n ? index - n : UTA_TEXT;
    if (!uta_form) {
        uta_phrase = index;
        uta_load_draft(index == n ? uta_line(k) : uta_factory_phrase(index));
    }
}
static void uta_open(unsigned k)
{
    const char *line = uta_line(k);
    uta_language = amb.layer[k].base[P_VLANG] == LG_ES ? LG_ES : LG_JA;
    unsigned selection=amb.layer[k].base[P_VLYR];
    uta_form=selection & 3;
    uta_words=uta_text_lang(uta_language,selection);
    uta_browse_line=-1;
    for (uta_phrase = 0; uta_phrase < uta_factory_count(); uta_phrase++)
        if (str_eq(line, uta_factory_phrase(uta_phrase))) break;
    uta_draft_hold = uta_hold[k];
    uta_load_draft(line);
    uta_edit = (uint8_t)(k + 1);
    ambr.notice[0] = 0;
    ambr.dirty = 1;
}
static void uta_letter(int delta)
{
    static const char letters[] = " abcdefghijklmnopqrstuvwxyz-";
    unsigned i = 0;
    while (letters[i] && letters[i] != uta_draft[uta_cursor]) i++;
    uta_draft[uta_cursor] = letters[amb_wrap((int)i + delta, sizeof letters - 1)];
}
static void uta_accept(unsigned k)
{
    int draft=uta_draft_state(k);
    if(draft==UTA_CURRENT)return;
    if(draft==UTA_BLANK){
        amb_say("ENTER A LYRIC FIRST");
        return;
    }
    unsigned selection=uta_selection(),n=uta_length();
    if(!uta_form){
        memcpy(uta_live[k],uta_draft,n);
        uta_live[k][n]=0;
    }
    amb.layer[k].base[P_VLANG]=uta_language;
    amb.layer[k].base[P_VLYR]=selection;
    if(!ambr.handoff[k]){
        trk[k].p[P_VLANG]=uta_language;
        trk[k].p[P_VLYR]=selection;
        uta_hold[k]=uta_form && uta_draft_hold;
        if(!uta_form && !str_eq(lyr_get(k),uta_live[k]))lyr_set(k,uta_live[k]);
    }
    uta_browse_line=-1;
    amb_say("LYRIC APPLIED");
}
