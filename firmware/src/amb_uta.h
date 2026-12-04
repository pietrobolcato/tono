/* SPDX-License-Identifier: GPL-3.0-only */
/* The active, incoming and reset scores own their lines separately. Voices
 * still read the original singing engine's per-track lyric at note onset. */
enum { UTA_CAP = 32 };
typedef char uta_line_t[UTA_CAP];
static const char uta_default[] = "hi ga shizumu tsuki ga noboru";
static uta_line_t uta_live[4] __attribute__((section(".pool")));
static uta_line_t uta_pending[4] __attribute__((section(".pool")));
static uta_line_t uta_reset[4] __attribute__((section(".pool")));
static uta_line_t uta_draft;
static uint8_t uta_edit, uta_cursor;

static int amb_uta(const amb_layer_t *l)
{
    return l->role == 0 && l->patch == AMB_UTA_SLOT && l->engine == ENGI_VOICE;
}
static const char *uta_line(unsigned k)
{
    return uta_live[k][0] ? uta_live[k] : uta_default;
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

static void uta_open(unsigned k)
{
    const char *line = uta_line(k);
    unsigned n = str_len(line);
    memset(uta_draft, ' ', UTA_CAP - 1);
    memcpy(uta_draft, line, n);
    uta_draft[UTA_CAP - 1] = 0;
    uta_cursor = 0;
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
    unsigned n = UTA_CAP - 1;
    while (n && uta_draft[n - 1] == ' ') n--;
    if (!n) {
        amb_say("ENTER A LYRIC FIRST");
        return;
    }
    uta_draft[n] = 0;
    memcpy(uta_live[k], uta_draft, n + 1);
    if (!ambr.handoff[k]) lyr_set(k, uta_live[k]);
    uta_edit = 0;
    amb_say("LYRIC APPLIED");
}
