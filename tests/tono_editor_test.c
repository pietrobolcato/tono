/* SPDX-License-Identifier: GPL-3.0-only */
/* Exercise Tono's dispatch through USB SysEx framing, using the shared host fixture. */
#define EDITOR_TEST_NO_MAIN 1
#define TONO_USB_MAINTENANCE 1
#include "editor_test.c"

static void put_u32(uint8_t *out, uint32_t value)
{
    for (unsigned i = 0; i < 5; i++) out[i] = (value >> (7 * i)) & 127;
}

/* Read the settings, change the palette, then send the same archive back in chunks. */
static int restore_preferences(void)
{
    uint8_t raw[sizeof(persist_t)];
    uint8_t args[128] = {0};
    const unsigned chunk = 84;
    panel_init();
    if (!request(ED_BACKUP_LIST, NULL, 0) || host_wire[6] != 0) return 0;
    const uint8_t *entry = host_wire + 8 + 11;
    if (entry[0] != 1 || ed_bk_r32(entry + 1) != sizeof raw) return 0;
    uint32_t crc = ed_bk_r32(entry + 6);
    for (unsigned off = 0; off < sizeof raw; off += chunk) {
        unsigned n = sizeof raw - off < chunk ? sizeof raw - off : chunk;
        args[0] = 1;
        put_u32(args + 1, off);
        args[6] = n;
        args[7] = 0;
        uint32_t frame = request(ED_BACKUP_GET, args, 8);
        if (frame < 15 || host_wire[6] || ed_unpack7(host_wire + 14, frame - 15, raw + off, n) != n) return 0;
    }
    if (st_crc32(raw, sizeof raw) != crc) return 0;
    args[0] = 0; args[1] = 3;
    if (!request(ED_UI_SET, args, 2) || settings.palette != 3) return 0;
    args[1] = 1;
    put_u32(args + 2, sizeof raw);
    put_u32(args + 7, crc);
    if (!request(ED_BACKUP_PUT, args, 12) || host_wire[7]) return 0;
    for (unsigned off = 0; off < sizeof raw; off += chunk) {
        unsigned n = sizeof raw - off < chunk ? sizeof raw - off : chunk;
        args[0] = 1;
        put_u32(args + 2, off);
        unsigned len = pack7(raw + off, n, args + 7);
        if (!request(ED_BACKUP_PUT, args, 7 + len) || host_wire[7]) return 0;
    }
    args[0] = 2;
    return request(ED_BACKUP_PUT, args, 2) && host_wire[7] == 0 && settings.palette == 7;
}

int main(void)
{
    uint8_t args[4] = {0, 7, 0, 0};
    int bad = 0;
    reset();
    uint32_t size = request(ED_INFO, NULL, 0);
    bad += check("Tono name and retained capability tags", size > 20 && !strcmp((char *)host_wire + 5, "TONO " TONO_RELEASE_VERSION));
    if (bad) return 1;
    unsigned pos = 5 + strlen((char *)host_wire + 5) + 1;
    unsigned engines = host_wire[pos];
    pos += 5;
    for (unsigned i = 0; i < engines; i++) pos += strlen((char *)host_wire + pos) + 1;
    pos += 2; /* number of tracks and chain rows */
    unsigned caps = 0;
    while (pos + 2 < size - 1) {
        uint8_t tag = host_wire[pos++];
        uint8_t version = host_wire[pos++];
        uint8_t value = host_wire[pos++];
        bad += check("advertises only working capabilities", version == 1 &&
                     (tag == 0x55 || tag == 0x42 || tag == 0x4e || tag == 0x4a));
        if (tag == 0x55 && value == ed_ui_caps()) caps |= 1;
        if (tag == 0x42 && value == 3) caps |= 2;
        if (tag == 0x4e && value == ED_MENU_N) caps |= 4;
        if (tag == 0x4a && value == 1) caps |= 8;
    }
    bad += check("all four discovery tags present", caps == 15 && pos == size - 1);
    bad += check("PING reply and argument validation", request(ED_PING, NULL, 0) == 7 &&
                 host_wire[5] == 0 && !request(ED_PING, args, 1));
    bad += check("palette can be changed and read back", request(ED_UI_SET, args, 2) &&
                 settings.palette == 7 && request(ED_UI_STATE, NULL, 0) && host_wire[6] == 7);
    bad += check("palette list and menu settings remain readable",
                 request(ED_UI_PALETTES, NULL, 0) && request(ED_MENU_DESC, args, 1));
    bad += check("backup manifest available through the wire", request(ED_BACKUP_LIST, NULL, 0) &&
                 host_wire[5] == 1 && host_wire[6] == 0 && host_wire[7] == ED_BK_N);
    bad += check("settings archive GET and PUT restore the saved palette", restore_preferences());
    args[0] = 1;
    bad += check("remote editing and push subscription disabled",
                 !request(ED_WATCH, args, 1) && !request(ED_PROJECT, args, 2) &&
                 !request(ED_TRACK_DUMP, args, 1) && !request(ED_SET, args, 4) &&
                 !request(ED_DUMP, NULL, 0) && !ed_w.on);
    return bad != 0;
}
