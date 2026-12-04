# SPDX-License-Identifier: GPL-3.0-only
"""Gemini-assisted offline voicing for trial B. Controls weight relative partial
power, stereo angle, partial movement and high-band noise respectively."""

import numpy as np


PATCH_CONTROLS = {
    "ZERO": [0.5, 0.5, 0.5, 0.2],
    "PLNT": [0.6, 0.8, 0.4, 0.1],
    "PRIS": [0.7, 0.6, 0.5, 0.3],
    "RAIN": [0.4, 0.7, 0.6, 0.2],
    "DEEP": [0.5, 0.5, 0.5, 0.2],
    "LAMP": [0.6, 0.4, 0.5, 0.1],
    "DAWN": [0.8, 0.7, 0.6, 0.1],
    "EASE": [0.5, 0.6, 0.4, 0.3],
    "MOON": [0.7, 0.5, 0.6, 0.2],
    "KODA": [0.4, 0.6, 0.5, 0.2],
    "WAVE": [0.6, 0.7, 0.5, 0.1],
    "LEFT": [0.5, 0.8, 0.6, 0.2],
    "SURV": [0.7, 0.6, 0.5, 0.1],
    "A432": [0.8, 0.7, 0.4, 0.3],
    "H174": [0.6, 0.8, 0.5, 0.2],
    "H639": [0.5, 0.6, 0.4, 0.1],
    "H741": [0.7, 0.5, 0.6, 0.2],
    "H963": [0.6, 0.7, 0.5, 0.1],
    "OMNS": [0.5, 0.5, 0.6, 0.2],
    "VIDE": [0.7, 0.6, 0.5, 0.1],
    "JAHO": [0.6, 0.5, 0.4, 0.2],
    "KAZE": [0.5, 0.6, 0.7, 0.1],
    "A.DUB": [0.6, 0.7, 0.5, 0.2],
}


def refine(model, obs, params):
    p_level, p_stereo, p_dyn, p_noise = params

    # Adjust level
    new_modes = []
    for i, (ratio, amp, depth, angle) in enumerate(model['modes']):
        # blend with observed R level if available
        if i < len(obs['R']['level']) and i < len(obs['A']['level']):
            r_level = obs['R']['level'][i]
            a_level = obs['A']['level'][i]
            ratio_val = np.clip((r_level + 0.015) / (a_level + 0.015), 0.4, 2.5)
            target_amp = amp * ratio_val
            amp = int(np.clip(amp * (1 - p_level) + target_amp * p_level, 1, 255))

        # Adjust stereo
        if i < len(obs['R']['real_coherence']):
            coh = obs['R']['real_coherence'][i]
            target_angle_mag = np.arccos(np.clip(coh, -1, 1)) * 8 / np.pi
            sign = np.sign(angle) if angle != 0 else (1 if i % 2 == 0 else -1)
            target_angle = sign * target_angle_mag
            angle = int(np.rint(np.clip(angle * (1 - p_stereo) + target_angle * p_stereo, -8, 7)))

        # Adjust dynamics
        if i < len(obs['R']['motion']) and i < len(obs['A']['motion']):
            r_motion = obs['R']['motion'][i]
            a_motion = obs['A']['motion'][i]
            ratio_val = np.clip((r_motion + 0.01) / (a_motion + 0.01), 0.5, 2.0)
            target_depth = depth * ratio_val
            depth = int(np.clip(depth * (1 - p_dyn) + target_depth * p_dyn, 0, 15))

        new_modes.append((ratio, amp, depth, angle))

    # Normalize gains
    mass = np.array([m[1] for m in new_modes])
    if mass.sum() > 0:
        gain = np.rint(mass / mass.sum() * 224).astype(int)
        gain = np.clip(gain, 1, 255)
        new_modes = [(m[0], int(g), m[2], m[3]) for m, g in zip(new_modes, gain)]

    model['modes'] = new_modes

    # Adjust noise based on high frequency bands
    r_high = sum(obs['R']['bands'][3:])
    a_high = sum(obs['A']['bands'][3:])
    noise_ratio = np.clip((r_high + 0.01) / (a_high + 0.01), 0.5, 2.0)
    target_noise = model['noise'] * noise_ratio
    model['noise'] = int(np.clip(model['noise'] * (1 - p_noise) + target_noise * p_noise, 0, 127))

    return model


# Post-listening EQ, width, motion and existing chorus / reverb sends.
FINISH_CONTROLS = {
    "SURV": [0, 0, 0, 0, 0, 0, 0],
    "RAIN": [0.0, 0.0, 1.5, 0.2, 0.0, 0, 2],
    "LAMP": [1.5, 0.0, 1.5, 0.2, 0.0, 0, 0],
    "DAWN": [0.0, 1.5, 0.0, 0.0, 0.0, 5, 0],
    "PRIS": [0, 0, 0, 0, 0, 0, 0],
    "H639": [0, 0, 0, 0, 0, 0, 0],
    "MOON": [0.0, 1.5, 0.0, 0.0, 0.0, 3, 3],
    "KAZE": [2.0, 0.0, -1.5, 0.0, 0.0, 0, 0],
    "LEFT": [1.75, 0.0, -1.5, 0.0, 0.0, 3, 0],
    "H741": [1.75, 0.0, -2.5, 0.0, 0.0, 0, 0],
    "EASE": [0, 0, 0, 0, 0, 0, 0],
    "A432": [0.0, 0.0, 1.5, 0.0, 0.0, 0, 0],
    "VIDE": [0.0, 0.0, 1.0, 0.0, 0.2, 0, 0],
    "ZERO": [1.5, 0.0, 1.5, 0.2, 0.0, 4, 0],
    "PLNT": [0.0, 0.0, -2.0, 0.0, 0.0, 3, 0],
    "KODA": [0, 0, 0, 0, 0, 0, 0],
    "DEEP": [0, 0, 0, 0, 0, 0, 0],
    "JAHO": [0.0, 0.0, 1.75, 0.0, 0.0, 0, 0],
    "WAVE": [0.0, 0.0, 0.0, 0.0, 0.2, 0, 5],
    "H963": [1.5, 0.0, 0.0, 0.0, 0.0, 3, 0],
    "OMNS": [0, 0, 0, 0, 0, 0, 0],
    "H174": [1.5, 0.0, -1.0, 0.0, 0.0, 0, 0],
    "A.DUB": [0.0, 0.0, 2.0, 0.0, 0.2, 4, 0],
}


def finish(patch, obs, candidates, knobs):

    if all(k == 0 for k in knobs):
        return patch

    low_db, body_db, air_db, width, breathe, _, _ = knobs
    model = [list(m) for m in patch["modes"]]

    # These gains are evaluated once at the reference note. The resulting
    # partial ratios transpose with the player on the FM-1.
    for i, mode in enumerate(model):
        hz = obs['notes_hz'][i]
        gain = mode[1]

        # Low shelf (<180 Hz)
        if hz < 180 and low_db != 0:
            factor = 10 ** (low_db / 20.0)
            model[i][1] = int(round(gain * factor))

        # Body (~200-550 Hz)
        elif 200 <= hz <= 550 and body_db != 0:
            factor = 10 ** (body_db / 20.0)
            model[i][1] = int(round(gain * factor))

        # Air (>1.5 kHz)
        elif hz > 1500 and air_db != 0:
            factor = 10 ** (air_db / 20.0)
            model[i][1] = int(round(gain * factor))

    # Handle missing air overtone if air_db > 0 and candidates available
    if air_db > 0 and candidates:
        air_cands = [c for c in candidates if c['hz'] > 1400]
        if air_cands:
            best_cand = max(air_cands, key=lambda c: c['normalized_amplitude'])

            # Find weakest non-fundamental mode to replace
            replaceable = [i for i, m in enumerate(model) if obs["notes_hz"][i] > 200 and m[1] <= 12 and i > 0]
            if replaceable:
                weakest_idx = min(replaceable, key=lambda i: model[i][1])
                model[weakest_idx][0] = best_cand['ratio']
                model[weakest_idx][1] = max(1, min(10, int(round(best_cand['normalized_amplitude'] * 175))))
                model[weakest_idx][2] = best_cand['depth']
                model[weakest_idx][3] = int(best_cand['angle'])

    # Apply width and breathe
    for i, mode in enumerate(model):
        stereo_code = mode[3]

        if width != 0:
            # Increase absolute magnitude for width
            if stereo_code == 0 and width > 0:
                model[i][3] = 1 if i % 2 == 0 else -1
            else:
                sign = 1 if stereo_code > 0 else -1
                new_code = max(0, abs(stereo_code) + int(round(width * 8)))
                model[i][3] = max(-8, min(7, sign * new_code))

        if breathe != 0:
            # Vary modulation depth
            depth = mode[2]
            new_depth = depth + int(round(breathe * 15))
            model[i][2] = max(0, min(15, new_depth))

    # Ensure constraints
    total_gain = sum(m[1] for m in model)
    if total_gain > 0:
        scale = 224.0 / total_gain
        for i in range(len(model)):
            model[i][1] = max(1, int(round(model[i][1] * scale)))

    patch["modes"] = model
    patch["swell"] = int(np.clip(round(patch["swell"] * (1 + breathe)), 0, 104))
    return patch
