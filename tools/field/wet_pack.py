# SPDX-License-Identifier: GPL-3.0-only
"""Lossless random-access storage for the rain recording's sign bits."""


def pack_wet(codes):
    offsets, literals, ones, mixed = [], [], [], []
    for start in range(0,len(codes),32):
        offsets.append(len(mixed))
        mask = full = 0
        for bit,value in enumerate(codes[start:start+32]):
            if value==255:
                full |= 1<<bit
            elif value:
                mask |= 1<<bit
                mixed.append(value)
        literals.append(mask)
        ones.append(full)
    for ix,value in enumerate(codes):
        block, bit = divmod(ix,32)
        mask = literals[block]
        decoded = (mixed[offsets[block]+(mask% (1<<bit)).bit_count()]
                   if mask & (1<<bit) else 255*((ones[block]>>bit)&1))
        if decoded!=value:
            raise ValueError('Rain packing round trip failed')
    return [('uint16_t','wet_offset',offsets),('uint32_t','wet_literal_mask',literals),
            ('uint32_t','wet_full_mask',ones),('uint8_t','wet_literal',mixed)]
