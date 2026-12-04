"""Compile the independently synthesized PRIS study into pitched oscillator controls.

Usage: python tools/gen_pris_study.py '/absolute/path/to/Held Notes'
The input is a statistical fit and the study's synthesis code. No recording is read.
"""
import argparse
import json
import sys
from pathlib import Path

import numpy as np
from scipy import ndimage, signal

KEY_HZ = 440 * 2 ** ((60 - 69) / 12)
FS = 44100
Q32 = 2**32
TAU = 2*np.pi


def row(values):
    return '{' + ','.join(str(int(v)) for v in values) + '}'


def pack_motion(rows):
    """Four-frame seek points, followed by lossless nibble deltas, LSB first."""
    offsets, stream = [], bytearray()
    for start in range(0, len(rows), 4):
        rows4 = rows[start:start + 4].tolist()
        offsets.append(len(stream))
        stream.extend(rows4[0][i] | (rows4[0][i+1] << 4) for i in range(0, 16, 2))
        bits, count = 0, 0
        for before, after in zip(rows4, rows4[1:]):
            for old, new in zip(before, after):
                delta = new - old
                if delta == 0:
                    code, width = 0, 1
                elif abs(delta) == 1:
                    code, width = (1 if delta > 0 else 5), 3
                else:
                    code, width = 3 | (new << 2), 6
                bits |= code << count
                count += width
                while count >= 8:
                    stream.append(bits & 255)
                    bits >>= 8
                    count -= 8
        if count:
            stream.append(bits)
    stream.append(0)  # Decoder can peek one byte past a partial byte.
    return offsets, stream


def compile_model(study, model):
    rate = study.RATE
    shimmer, room, rt, _, detune = study.SPACE['PRIS']
    impulse = np.zeros((round(rate*rt), 2))
    impulse[0] = 1
    ir = study.diffuse(impulse, rt, 5907+201)
    fft_n = 2**20
    transfer = np.fft.rfft(ir, n=fft_n, axis=0)
    def room_at(hz):
        i = hz*fft_n/rate
        idx = int(i)
        return transfer[idx] + (i-idx)*(transfer[idx+1]-transfer[idx])

    rng = np.random.default_rng(5907)
    t = np.arange(-1, study.DURATION+1, 1/study.MOD_RATE)
    lanes = np.stack([study.contour(p,model['mod_hz'],q,rng,len(t))
                      for p,q in zip(model['mod_psd'],model['quantiles'])])
    logs = np.asarray(model['axes']) @ lanes
    gestures = []
    for _ in range(12):
        env = np.zeros_like(t)
        start = -2+rng.uniform(-1,1)
        while start < t[-1]:
            age = np.maximum(0,t-start)
            rise, decay = rng.uniform(.12,.65), rng.uniform(.60,2.15)
            env += rng.uniform(.65,1.2)*(-np.expm1(-age/rise))*np.exp(-age/decay)
            start += rng.uniform(1.8,5.3)
        gestures.append(env/(np.sqrt(np.mean(env**2))+.0001))

    energies=[]
    modes, curves, thresholds = [], [], []
    # Sixteen controls per second, two keyframes per byte. Interpolate after decoding.
    times = np.arange(481)/16
    hp = signal.butter(2,180,fs=rate,btype='highpass',output='sos')
    for k,(hz,(left,right,coh,lag)) in enumerate(zip(model['frequency'],model['stereo'])):
        register = np.clip(np.log2(max(hz,75)/75)/3,0,1)
        smooth = ndimage.gaussian_filter1d(logs[k], 1.3+2.2*(1-register))
        amp = np.exp(np.clip((.47+(.86-.47)*register)*smooth,-3.5,1.55))
        pitch = round(69+12*np.log2(hz/440))%12
        amp *= 1+.58*register*(gestures[pitch]-1)
        amp /= np.sqrt(np.mean(amp**2))
        phase = rng.uniform(0,TAU)
        speed = rng.uniform(.035,.19)
        delta = detune*np.clip(.25+hz*.00060,.29,3.2)*rng.uniform(.63,1.25)
        beat = rng.uniform(0,TAU)
        coh = np.clip(coh+(1-coh)*.78*(1-register),0,1)
        lag *= .4+.6*register
        satellite = .034+.19*register
        stereo = np.array([[left,right*coh*np.exp(1j*lag)],
                           [left*satellite,right*satellite*np.exp(1j*(.67+lag))],
                           [0,right*np.sqrt(1-coh**2)*np.exp(1j*phase)]])
        coeff=[]
        for dry,offset in zip(stereo,(0,delta,-delta)):
            coeff.append(dry+room*room_at(hz+offset)*(.45*dry+.55*dry.mean()))
        # The two read heads of the study shift a sine to discrete sidebands.
        # Retain the strongest two stereo images with their actual phase and IR gain.
        q=np.arange(512)/512
        response=np.zeros((512,2),complex)
        for ch in range(2):
            for off in (0,.5):
                p=(q+off+.127*ch)%1
                response[:,ch]+=np.sin(np.pi*p)**2*np.exp(-1j*TAU*hz*(.008+.109*(1-p)))
        bins=np.fft.fft(response,axis=0)/len(q)
        near=2*round(hz*.109/2)
        images=[]
        for b in range(max(0,near-4),near+5,2):
            freq=hz+b/.109
            wet=stereo[0]*bins[b%len(q)]*signal.sosfreqz(hp,worN=[hz],fs=rate)[1][0]
            wet=shimmer*room_at(freq)*(.45*wet+.55*wet.mean())
            images.append((np.linalg.norm(wet),freq,wet))
        images.sort(key=lambda v:-v[0])
        for _,_,wet in images[:2]:
            coeff.append(wet)
        # All packed gains use mid/side quadrature, matching the native mixer.
        amps=np.interp(times,t,amp)
        top=amps.max()
        curves.append(np.sqrt(amps/top))
        weights=[]
        for c in coeff:
            mid,side=(c[0]+c[1])*.5,(c[0]-c[1])*.5
            weights.extend(np.rint(np.array([mid.real,mid.imag,side.real,side.imag])*28000*top).astype(int))
        if np.max(np.abs(weights))>32767: raise ValueError('coefficient outside Q15')
        energies.append(sum(float(w)**2 for w in weights))
        image_peaks=[max(abs(g) for g in weights[i:i+4]) for i in (12,16)]
        silent_env=[224//peak if peak else 255 for peak in image_peaks]
        attack=round(4096/(FS*np.clip(.24+85/(hz+90),.20,.87))*65536)
        vibrato=round(speed/FS*Q32)
        assert 0 <= attack <= 65535 and 0 <= vibrato <= 65535
        assert all(-256 <= v <= 255 for v in weights[12:])
        wet=[weights[i:i+4] for i in (12,16)]
        # Fold the two satellite gains offline. The original integer arithmetic
        # added and subtracted these same constants for every voice block.
        gains=list(weights[:4])
        for j in (0,2):
            a,b,c,d=weights[4+j],weights[5+j],weights[8+j],weights[9+j]
            gains.extend([a+c,d-b,b+d,a-c])
        assert max(abs(v) for v in gains)<32768
        # Five outliers use the other sign extension of their low byte.
        wide=[sum((v < -128 or v > 127)<<i for i,v in enumerate(image)) for image in wet]
        ratios=[round(f/KEY_HZ*2**20) for f in (hz,images[0][1],images[1][1])]
        spacing=ratios[2]-ratios[1]
        assert abs(spacing) in (73539,73540) and wide[1]==0
        delta_q = round(delta/FS*Q32)
        sideband = (abs(spacing)-73539) + 2*(spacing<0)
        assert delta_q < (1<<24) and wide[0] < 16
        metadata = delta_q | (wide[0]<<24) | (sideband<<28)
        thresholds.append(row(silent_env))
        modes.append('{'+','.join([
            row(ratios[:2]),
            str(round(phase/TAU*Q32))+'u',str(round(beat/TAU*Q32))+'u',
            str(metadata)+'u',str(vibrato),str(attack),
            row(gains),'{'+','.join(row([((v+128)%256)-128 for v in image]) for image in wet)+'}'])+'}')
    header='/* Generated from independent PRIS synthesis controls by tools/gen_pris_study.py. */\n'
    header+='static const struct { uint32_t ratio[2], phase, beat, delta_flags; uint16_t vib, attack; int16_t gain[12]; int8_t wet[2][4]; } pris_modes[]={\n'
    header+=',\n'.join(modes)+'\n};\n'
    # Strongest time-averaged modal energies for supporting chord notes.
    power=[float(np.mean(curve**4))*energy for curve,energy in zip(curves,energies)]
    header+='static const uint8_t pris_chord_modes[]='+row(sorted(np.argsort(power)[-20:]))+';\n'
    header+='static const uint8_t pris_silent[][2]={\n'+',\n'.join(thresholds)+'\n};\n'
    # Shared coordinates describe the 64 synthesized envelopes. Independent
    # weights retain their different depths and motion in each register.
    curves=np.asarray(curves)
    means=curves.mean(axis=1)
    u,sv,v=np.linalg.svd(curves-means[:,None],full_matrices=False)
    count=16
    peak=np.max(abs(v[:count]),axis=1)
    coords=np.rint(7*v[:count]/peak[:,None]).astype(int).T
    offsets, packed = pack_motion(coords + 7)
    weights=u[:,:count]*sv[:count]*peak[None,:count]/7
    header+='static const uint16_t pris_keyframes[]='+row(offsets)+';\n'
    header+='static const uint8_t pris_motion_data[]={\n'+',\n'.join(','.join(map(str,packed[i:i+24])) for i in range(0,len(packed),24))+'\n};\n'
    # Integer square root of amplitude in Q10. Factors have different ranges.
    header+='static const int8_t pris_weights[][16]={\n'
    factor=np.maximum(np.max(abs(weights),axis=0)/126,1e-7)
    header+=',\n'.join(row(v) for v in np.rint(weights/factor))+'\n};\n'
    assert np.max(np.rint(factor*65536)) <= 255
    header+='static const uint8_t pris_factors[]='+row(np.rint(factor*65536))+';\n'
    return header+'static const uint16_t pris_means[]='+row(np.rint(means*1024))+';\n'



if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('study',type=Path)
    args=parser.parse_args()
    sys.path.insert(0,str(args.study/'Study'))
    import held
    model=json.loads((args.study/'Evidence'/'PRIS model.json').read_text())
    dest=Path(__file__).resolve().parents[1]/'firmware/src/amb_pris_study.h'
    dest.write_text(compile_model(held,model))
