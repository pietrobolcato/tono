# SPDX-License-Identifier: GPL-3.0-only
"""Train small, seekable residual codes for the five factory acoustic recordings."""
from collections import Counter, defaultdict
from heapq import heapify, heappop, heappush
from random import Random

from amb_pcm_pack import write_array


def encode_residuals(samples, mode, widths, period):
    lag = period + ((mode - 2) >> 3) - 2 if mode >= 2 else period - 1
    fraction = ((mode - 2) >> 1) & 3
    error = 0
    for i, sample in enumerate(samples):
        prev = samples[i-1] if i else 128
        prev2 = samples[i-2] if i >= 2 else 128
        pred = prev
        if mode == 1 and i >= 2:
            pred += prev - prev2
        if mode >= 2 and i > lag:
            ref = samples[i-lag]
            ref += ((samples[i-lag-1] - ref) * fraction + 2) >> 2
            pred = ref + (error if mode & 1 else 0)
            error = sample - ref
        group = int(i > lag) if i < 64 else i >> 5
        width = (widths >> (4 * group)) & 15
        slope = prev - prev2
        context = (32 * width + 8 * min(3, abs(prev-128) >> 5)
                   + 2 * min(3, abs(slope) >> 3) + int(i <= lag))
        delta = sample - pred
        if i >= 2 and slope < 0:
            delta = -delta
        delta = ((delta + 128) & 255) - 128
        value = 2 * delta if delta >= 0 else -2 * delta - 1
        extra = max(0, value.bit_length() - 2)
        yield context, 2 * extra + (value >> extra), extra, value & ((1 << extra) - 1)


def lengths(counts):
    heap = [(n, [symbol]) for symbol, n in counts.items()]
    heapify(heap)
    result = Counter()
    while len(heap) > 1:
        n, left = heappop(heap)
        m, right = heappop(heap)
        result.update(left + right)
        heappush(heap, (m + n, left + right))
    return result


def codebook(length):
    code = previous = 0
    codes = {}
    for symbol, depth in sorted(length.items(), key=lambda pair: (pair[1], pair[0])):
        code <<= depth - previous
        codes[f'{code:0{depth}b}'] = symbol
        code += 1
        previous = depth
    return codes


class ResidualCodes:
    def __init__(self, banks):
        counts = defaultdict(Counter)
        for blocks in banks.values():
            for _, _, tokens in blocks:
                for context, symbol, _, _ in tokens:
                    counts[context][symbol] += 1
        costs = [lengths(counts[key]+Counter(range(16)))
                 for key in Random(1).sample(sorted(counts), 20)]
        for _ in range(32):
            totals = [Counter(range(16)) for _ in costs]
            self.selection = [0] * (9 * 32)
            for key, freq in counts.items():
                best = min(range(len(costs)), key=lambda j: sum(n*costs[j][s] for s,n in freq.items()))
                self.selection[key] = best
                totals[best].update(freq)
            updated = [lengths(total) for total in totals]
            if updated == costs:
                break
            costs = updated
        self.prefixes = [codebook(cost) for cost in costs]
        # Four bytes of input lookahead provide at least 25 valid bits at any offset.
        assert all(len(bits) + max(0, (s >> 1)-1) <= 25
                   for book in self.prefixes for bits,s in book.items())
        self.words = [{s: (int(bits[::-1], 2), len(bits)) for bits,s in book.items()}
                      for book in self.prefixes]

    def encode(self, tokens):
        stream = pos = 0
        for context, symbol, extra, tail in tokens:
            bits, length = self.words[self.selection[context]][symbol]
            stream |= ((tail << length) | bits) << pos
            pos += length + extra
        return stream.to_bytes((pos+7)//8, 'little')

    def write_tables(self, out):
        # Four lookahead bits settle most symbols. Share identical two-bit
        # subtables between all twenty models. Every table entry fits a byte.
        tails = {}
        def lookup(codes, width):
            row = []
            for i in range(1 << width):
                prefix = f'{i:0{width}b}'[::-1]
                used = next((n for n in range(1,width+1) if prefix[:n] in codes), 0)
                if used:
                    row.append(128 | ((used-1)<<4) | codes[prefix[:used]])
                else:
                    subtree = lookup({k[width:]: s for k,s in codes.items()
                                      if k.startswith(prefix)}, 2)
                    row.append(tails.setdefault(subtree, len(tails)))
            return tuple(row)
        roots = [lookup(codes, 4) for codes in self.prefixes]
        assert len(tails) < 128
        write_array(out, 'uint8_t', 'amb_pcm_context', self.selection)
        write_array(out, 'uint8_t', 'amb_pcm_root', [b for row in roots for b in row])
        write_array(out, 'uint8_t', 'amb_pcm_suffix', [b for row in tails for b in row])
