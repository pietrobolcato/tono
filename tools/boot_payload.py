# SPDX-License-Identifier: GPL-3.0-only
"""Losslessly pack the RAM code and initialized data loaded at Tono boot."""
from collections import Counter
from heapq import heapify, heappop, heappush
from struct import pack

import lz4blk


def pack_payload(code, data):
    # The two destinations are disjoint. Their LZ4 blocks share one literal
    # alphabet; the startup code borrows the as-yet uninitialized pool to unpack it.
    blocks = [lz4blk.compress(section, thorough=True) for section in (code, data)]
    for block, section in zip(blocks, (code, data)):
        if lz4blk.decompress(block) != section:
            raise ValueError("RAM initialization block failed round-trip")
    raw = b"".join(blocks)
    heap = [(n, [symbol]) for symbol, n in Counter(raw).items()]
    heapify(heap)
    lengths = Counter()
    while len(heap) > 1:
        n, left = heappop(heap)
        m, right = heappop(heap)
        leaves = left + right
        lengths.update(leaves)
        heappush(heap, (n + m, leaves))
    if not lengths:
        lengths[raw[0]] = 1
    order = sorted(lengths, key=lambda symbol: (lengths[symbol], symbol))
    depth = lengths[order[-1]]
    if depth > 16 or max(map(len, blocks)) > 65535:
        raise ValueError("RAM initialization payload exceeds decoder limits")
    histogram = [sum(lengths[s] == bits for s in order) for bits in range(1, depth + 1)]
    codes = {}
    next_code = previous = 0
    for symbol in order:
        bits = lengths[symbol]
        next_code <<= bits - previous
        codes[symbol] = next_code
        next_code += 1
        previous = bits
    encoded = bytearray()
    acc = pending = 0
    for symbol in raw:
        n = lengths[symbol]
        acc = acc << n | codes[symbol]
        pending += n
        while pending >= 8:
            pending -= 8
            encoded.append(acc >> pending)
            acc &= (1 << pending) - 1
    if pending:
        encoded.append(acc << (8 - pending))
    if len(encoded) > 65535:
        raise ValueError("compressed RAM initialization payload exceeds 64 KiB")
    return (pack("<HHHB", len(blocks[0]), len(blocks[1]), len(encoded), depth)
            + pack(f"<{depth}H", *histogram) + bytes(order) + encoded)
