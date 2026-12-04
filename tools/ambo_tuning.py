# SPDX-License-Identifier: GPL-3.0-only
"""Concert-pitch voicings for independently synthesized AMBO motion models."""
import math

Q20 = 1 << 20
# These voices had a competing pitch within 6 dB of the lead in the
# attack or sustain. Root, octave and fifth anchors follow the played note.
REVOICE = {"RAIN", "LAMP", "A432", "H174", "H639", "H963", "JAHO", "KAZE"}


def pitch_fields(name, index, carrier, shimmer):
    if name == "DEEP":
        lift = 2 ** (19.7 / 1200)
        return round(carrier * lift), round(shimmer * lift)
    if name != "PLNT" and name not in REVOICE:
        return carrier, shimmer

    if name == "PLNT":
        anchors = [.25, .5, 1, *range(2, 13)]
        limit, retain = 2.6, .055
    elif name == "RAIN":
        anchors = [.25, .5, .75, 1, 1.5, *range(2, 14)]
        limit, retain = 3, .07
    else:
        # Keep existing high shimmer colours, and preserve octave-down
        # fifths. In the low register these are the loudest competing notes.
        if carrier / Q20 > 4:
            return carrier, shimmer
        anchors = [.125, .1875, .25, .375, .5, .75, 1, 1.5, 2, 3, 4]
        limit, retain = 3, .07

    ratio = carrier / Q20
    center = min(anchors, key=lambda h: abs(math.log2(ratio / h)))
    if name == "PLNT" and index == 16:
        center = 2
    def cents(ratio, fraction, limit):
        return max(-limit, min(limit, 1200 * math.log2(ratio) * fraction))
    tuned = center * 2 ** (cents(ratio / center, retain, limit) / 1200)
    air = 2 * tuned * 2 ** (cents(shimmer / (2 * carrier), .12, 4) / 1200)
    return round(Q20 * tuned), round(Q20 * air)


def shimmer_step(name, step):
    if name == "PLNT":
        return round(step * .10)
    if name == "DEEP":
        return round(step * 2 ** (19.7 / 1200))
    return step
