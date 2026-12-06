/* SPDX-License-Identifier: GPL-3.0-only */
/* Measured integrated LUFS at a common fader, velocity and dry routing. */
static const int8_t through_level_0[]={-26,-21,-27,-25,-26,-34,-22,-34,-22,-23,-20,-30,-49,-25,-23,-32,-48,-23,-27,-50,-39,-35,-33,-51,-48,-51,-50,-49,-37,-34};
static const int8_t through_level_1[]={-29,-22,-32,-29,-23,-33,-41,-26,-26,-25,-26,-29,-24,-43};
static const int8_t through_level_2[]={-33,-31,-44,-41,-26,-41,-37,-40,-27,-34,-55,-27,-41,-33,-38,-48,-47,-49,-46,-47,-49};
static const int8_t through_level_3[]={-29,-28,-28,-32,-24,-24,-34,-27,-28,-48,-28,-37,-45,-51,-23,-46,-44,-27,-54,-51};
static const int8_t through_level_4[]={-48,-37,-48,-40,-37,-42,-36,-31,-42};
static const int8_t through_level_5[]={-39,-36,-33,-54,-59,-52,-35,-54,-40,-50,-63,-38,-43,-52,-49,-50,-48,-44,-45,-51,-50,-50};
static const int8_t through_level_7[]={-23,-36,-34,-30,-41,-44,-27,-40,-28,-51,-50,-49};
static const int8_t *const through_levels[]={through_level_0,through_level_1,through_level_2,through_level_3,through_level_4,through_level_5,0,through_level_7};
/* Colour measurements from the same level calibration phrase. */
static const uint8_t through_colour_0[]={29,35,28,33,30,23,27,29,40,33,29,28,32,29,26,27,30,29,31,37,36,34,28,33,32,49,37,41,43,29};
static const uint8_t through_colour_1[]={16,24,32,16,16,19,21,19,29,36,23,22,22,26};
static const uint8_t through_colour_2[]={30,32,27,44,27,28,38,29,35,35,38,34,34,39,27,33,43,38,51,31,29};
static const uint8_t through_colour_3[]={19,21,20,25,22,19,20,17,19,22,22,29,26,28,19,34,21,37,20,35};
static const uint8_t through_colour_4[]={21,13,25,24,16,22,20,31,17};
static const uint8_t through_colour_5[]={25,20,39,36,27,30,38,35,19,30,24,25,41,47,41,50,45,37,34,52,36,37};
static const uint8_t through_colour_7[]={27,38,28,28,34,29,35,31,34,38,30,42};
static const uint8_t *const through_colours[]={through_colour_0,through_colour_1,through_colour_2,through_colour_3,through_colour_4,through_colour_5,0,through_colour_7};
