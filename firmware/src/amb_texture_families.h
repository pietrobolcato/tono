/* SPDX-License-Identifier: GPL-3.0-only */
/* Members are existing sound IDs. Songs and Auto Travel keep using those IDs.
 * The first member is the family shown under ALGO. */
static const uint8_t amb_texture_members[]={
    0,1,2,4,6,7,11,27,   /* Ocean Air */
    3,5,8,9,10,21,       /* Paper Grain */
    12,13,14,15,16,19,20,/* Ocean Beads */
    17,18,
    23,                   /* Radio Check */
    25,26,30,31
};
static const uint8_t amb_texture_starts[]={0,8,14,21,22,23,24,25,26,27,28};
static unsigned amb_texture_family(unsigned id)
{
    for(unsigned f=0;f+1<NELEM(amb_texture_starts);f++)
        for(unsigned j=amb_texture_starts[f];j<amb_texture_starts[f+1];j++)
            if(amb_texture_members[j]==id)return f;
    return 0;
}
static unsigned amb_texture_count(unsigned id)
{
    unsigned f=amb_texture_family(id);
    return amb_texture_starts[f+1]-amb_texture_starts[f];
}
static unsigned amb_texture_member(unsigned id,unsigned index)
{
    return amb_texture_members[amb_texture_starts[amb_texture_family(id)]+index];
}
static unsigned amb_sound_from_browser(unsigned role,unsigned index)
{
    index=amb_picker_lookup(amb_picker_sounds[role],index,0,0);
    return role==6?amb_sample_choices[index]:role==5?amb_texture_members[amb_texture_starts[index]]:amb_playable_patch(role,index);
}

static unsigned amb_browser_position(unsigned role,unsigned patch)
{
    unsigned id=role==6?amb_sample_position(patch):role==5?amb_texture_family(patch):amb_playable_position(role,patch);
    return amb_picker_lookup(amb_picker_sounds[role],id,1,0);
}
static const char *amb_sound_group(unsigned role,unsigned index)
{
    const char *label;
    amb_picker_lookup(amb_picker_sounds[role],index,0,&label);
    return label;
}
