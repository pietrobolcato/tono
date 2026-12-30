# SPDX-License-Identifier: GPL-3.0-only
"""Losslessly pack the RAM code and initialized data loaded at Tono boot."""
from collections import Counter
from heapq import heapify, heappop, heappush
from struct import pack

import lz4blk


def _parse(src, cost):
    """Choose LZ4 runs by encoded bit cost. Preserve the boot block format."""
    n = len(src)
    if not n:
        return b'\x00'  # LZ4 terminal sequence has zero literals.
    previous, positions = {}, {}
    for i in range(n - 12):
        key = src[i:i+4]
        if key in positions:
            previous[i] = positions[key]
        positions[key] = i
    prefix = [0]
    for byte in src:
        prefix.append(prefix[-1] + cost[byte])

    def extended(x):
        return (x // 255) * cost[255] + cost[x % 255] if x >= 0 else 0

    # A sequence contains literals followed by one offset and match.
    # First find the cheapest match at each position. Then look ahead
    # over the nearest candidate positions for a good literal length.
    best = [0] * (n+1)
    choice, matches, heads = {}, {}, []
    # Scanning backwards, consecutive matches at the same offset can
    # extend by one byte in O(1) even across a whole bank of zeroes.
    runs = {}
    for i in range(n-1, -1, -1):
        if i in previous:
            j = previous[i]
            longest, least = 3, 1 << 30
            for _ in range(48):
                distance = i-j
                if distance > 65535:
                    break
                start, limit = runs.get(distance, (-1, 0))
                end = limit-i if start == i+1 else 4
                while i + end < n-5 and src[i+end] == src[j+end]:
                    end += 1
                runs[distance] = i, i+end
                offset = cost[distance & 255] + cost[distance >> 8]
                if end > longest or offset < least:
                    # Avoid quadratic work on very long constant runs.
                    # Always include the full match in the candidates.
                    for size in (*range(4, min(end, 256)), end):
                        tail = best[i+size] + offset + extended(size-19)
                        val = tail + cost[min(15, size-4)]
                        if i not in matches or val < matches[i][0]:
                            matches[i] = val, tail, distance, size
                    longest, least = max(longest, end), min(least, offset)
                if j not in previous or i+end == n-5:
                    break
                j = previous[j]
            heads.append(i)
        best[i] = prefix[n] - prefix[i] + extended(n-i-15) + cost[min(n-i, 15)<<4]
        for j in reversed(heads[-24:]):
            _, tail, distance, size = matches[j]
            length = j-i
            token = (min(length,15)<<4) | min(size-4,15)
            total = prefix[j] - prefix[i] + extended(length-15) + cost[token] + tail
            if total < best[i]:
                best[i] = total
                choice[i] = j, token, distance, size
    out = bytearray()
    i = 0
    while i < n:
        j, token, distance, size = choice.get(i, (n, min(n-i,15)<<4, 0, 0))
        out.append(token)
        if j-i >= 15:
            out.extend(lz4blk._len_bytes(j-i-15))
        out.extend(src[i:j])
        if distance:
            out.extend(pack("<H", distance))
            if size >= 19:
                out.extend(lz4blk._len_bytes(size-19))
        i = j + size
    return bytes(out)


def pack_payload(code, data):
    # Price offsets and literals using the actual shared prefix tree.
    # Keep the greedy encoding if it wins, and verify each pass.
    blocks = [lz4blk.compress(section, thorough=True) for section in (code, data)]
    best, cost = _encode(blocks, code, data)
    for _ in range(2):
        blocks = [_parse(section, cost) for section in (code, data)]
        result, cost = _encode(blocks, code, data)
        best = min(best, result, key=len)
    return best


def _encode(blocks, code, data):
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
            + pack(f"<{depth}H", *histogram) + bytes(order) + encoded), [lengths.get(b, 14) for b in range(256)]
