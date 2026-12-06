/* SPDX-License-Identifier: GPL-3.0-only */
/* A stanza stays in one place. Each line has two openings and two
 * grammatically compatible endings, in ordinary Spanish or Japanese romaji. */
enum { UTA_TEXT, UTA_SONG1, UTA_SONG2, UTA_DRIFT, UTA_FORMS };
static const char *const uta_parts[2][3][4] = {
    {
        {"el mar|la marea|respira|despierta", "una ola|la espuma|me roza|se acerca",
         "mis pasos|mis huellas|bordean el mar|marcan la arena", "el agua|la espuma|borra mi huella|vuelve a la sal"},
        {"abro la puerta|entro en casa|al caer el sol|sin hacer ruido", "la luz|tu sombra|cruza la sala|toca la mesa",
         "tu taza|tu carta|sigue en su sitio|espera en la mesa", "cierro los ojos|me quedo|un rato contigo|hasta la noche"},
        {"tras la lluvia|al alba|salgo al patio|abro la verja", "la hiedra|la rama|roza mi mano|guarda una gota",
         "de hoja en hoja|bajo la hiedra|tiembla la luz|corre una gota", "el patio|la tierra|huele a lluvia|vuelve a respirar"}
    },{
        {"asa no umi ga|shio no iro ga|hikaru|kawaru", "nami ga|shio ga|ashi ni fureru|sotto michiru",
         "suna ni|nagisa ni|ato ga nokoru|sen o egaku", "shiroi nami ga|yuu no shio ga|ato o kesu|umi ni kaeru"},
        {"hi ga shizumu|yoru ga kuru|ie ni kaeru|doa o hiraku", "mado no hi ga|tsuki no hi ga|yuka ni ochiru|kabe o terasu",
         "heya ni|mado ni|kimi no koe|kimi no kage", "me o tojite|koko de|asa o matsu|oto o kiku"},
        {"ame no ato|asayake ni|niwa e deru|soto e deru", "wakaba ni|eda ni|tsuyu ga hikaru|shizuku ga yureru",
         "ha no ue o|ishi no ue o|kaze ga wataru|hikari ga suberu", "tsuchi ni|niwa ni|ame no nioi|natsu no nioi"}
    }
};
static volatile uint8_t uta_hold[NTRK] __attribute__((section(".pool")));

static __attribute__((noinline)) void uta_next_line(unsigned track, sing_t *s, unsigned lang,
                                                    unsigned form, char line[32])
{
    unsigned index = s->phr & 3u, stanza = s->phr >> 2, scene, choices;
    if (form == UTA_DRIFT) {
        if (!s->phr) {
            s->rng = (fm1_ms ^ (0x9e3779b9u * (track + 1u))) | 1u;
            sy_rnd(&s->rng);
        }
        scene = (s->rng % 3u + stanza) % 3u;
        /* An odd multiplier and a reversible byte shuffle use all 256
         * arrangements of a scene before revisiting one. */
        choices = (uint8_t)((stanza / 3u) * 157u + (s->rng >> 8) + scene * 89u);
        choices ^= choices >> 4;
        choices = (uint8_t)(choices * 173u);
    } else {
        /* Two authored eight-line songs, with a fixed turn into verse two. */
        scene = form == UTA_SONG1 ? stanza % 2u : 2u - stanza % 2u;
        choices = (form == UTA_SONG1 ? 0x6c39u : 0xb4d2u) >> ((stanza & 1u) * 8u);
    }
    s->tpl = (uint8_t)scene;
    const char *part = uta_parts[lang == LG_JA][scene][index];
    unsigned length = 0;
    choices >>= index * 2u;
    for (unsigned i = 0; i < 4; i++) {
        int take = (i & 1u) == ((choices >> (i >> 1)) & 1u);
        if (i == 2) line[length++] = ' ';
        while (*part && *part != '|') {
            if (take && length < 31) line[length++] = *part;
            part++;
        }
        if (*part) part++;
    }
    line[length] = 0;
    s->phr++;
    if (form != UTA_DRIFT && s->phr == 16) s->phr = 8;
    if (form == UTA_DRIFT && s->phr == 3072) {
        sy_rnd(&s->rng);
        s->phr = 12;
    }
}
