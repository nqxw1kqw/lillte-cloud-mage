"""Tổng hợp tiếng nhảy/nhảy đôi/đáp mây bằng Python chuẩn; không dùng API."""
import array
import hashlib
import json
import math
from pathlib import Path
import random
import re
import sys
import wave

ROOT=Path(__file__).resolve().parents[1]
OUTPUT=ROOT/'assets/sounds/gameplay'
RATE=44100
DURATIONS=(.22,.28,.20)
PEAKS=(.32,.29,.36)
NAMES=('jump.wav','double-jump.wav','cloud-land.wav')

def synthesize(kind):
    rng=random.Random(90231+kind)
    duration=DURATIONS[kind]
    count=round(duration*RATE)
    channels=[array.array('f'),array.array('f')]
    phase=0.0
    smooth=[0.0,0.0]
    for i in range(count):
        t=i/RATE
        progress=t/duration
        if kind==0:
            frequency=270+370*math.sin(progress*math.pi*.5)
            envelope=(1-math.exp(-t*190))*math.exp(-t*14)*(1-progress)**1.4
            noiseAmount=.30
        elif kind==1:
            frequency=620+500*progress
            first=(1-math.exp(-t*240))*math.exp(-t*26)
            second=(1-math.exp(-max(0,t-.065)*180))*math.exp(-max(0,t-.065)*18) if t>.065 else 0
            envelope=(first*.65+second*.55)*(1-progress)**1.6
            noiseAmount=.12
        else:
            frequency=80+90*math.exp(-t*30)
            envelope=(1-math.exp(-t*350))*math.exp(-t*23)*(1-progress)**1.4
            noiseAmount=.55
        phase+=math.tau*frequency/RATE
        body=math.sin(phase)+(.10 if kind==2 else .15)*math.sin(phase*1.5)
        for c in range(2):
            smooth[c]+=.055*(rng.uniform(-1,1)-smooth[c])
            width=(.94 if c==0 else 1.0) if kind!=2 else 1.0
            channels[c].append(envelope*(body*.70+smooth[c]*noiseAmount*2)*width)
    return channels

def write_clip(name,channels,peak):
    maximum=max(abs(value) for channel in channels for value in channel)
    scale=peak/maximum
    samples=array.array('h')
    energy=0.0
    for i in range(len(channels[0])):
        for channel in channels:
            value=0 if i in (0,len(channel)-1) else round(channel[i]*scale*32767)
            samples.append(value)
            energy+=(value/32767)**2
    if sys.byteorder!='little':samples.byteswap()
    path=OUTPUT/name
    with wave.open(str(path),'wb') as wav:
        wav.setparams((2,2,RATE,0,'NONE','not compressed'))
        wav.writeframes(samples.tobytes())
    return {'file':name,'seconds':len(channels[0])/RATE,'sample_rate':RATE,'channels':2,'bits':16,
        'peak_dbfs':round(20*math.log10(peak),2),'rms_dbfs':round(20*math.log10(math.sqrt(energy/len(samples))),2),
        'first_last_sample':0,'bytes':path.stat().st_size,'sha256':hashlib.sha256(path.read_bytes()).hexdigest()}

def preview():
    section=(ROOT/'src/Config.h').read_text(encoding='utf-8-sig').split('namespace GameplaySound',1)[1].split('\n    }',1)[0]
    volumes=[float(n)/255 for n in re.search(r'VOLUMES\{\{([^}]+)',section).group(1).split(',')]
    mix=[array.array('f',[0])*int(RATE*3.4) for _ in range(2)]
    for kind,start in enumerate((.25,1.20,2.30)):
        with wave.open(str(OUTPUT/NAMES[kind]),'rb') as wav:
            data=array.array('h',wav.readframes(wav.getnframes()))
        if sys.byteorder!='little':data.byteswap()
        for i in range(len(data)//2):
            for c in range(2):mix[c][round(start*RATE)+i]+=data[i*2+c]/32767*volumes[kind]
    destination=ROOT/'docs/audio-preview/gameplay-cues.wav'
    destination.parent.mkdir(parents=True,exist_ok=True)
    pcm=array.array('h',(round(mix[c][i]*32767) for i in range(len(mix[0])) for c in range(2)))
    if sys.byteorder!='little':pcm.byteswap()
    with wave.open(str(destination),'wb') as wav:
        wav.setparams((2,2,RATE,0,'NONE','not compressed'))
        wav.writeframes(pcm.tobytes())

if __name__=='__main__':
    OUTPUT.mkdir(parents=True,exist_ok=True)
    report={'generator':'tools/generate-gameplay-audio.py','source':'Procedural synthesis; Python standard library only',
        'external_recordings':False,'api_calls':0,'files':[write_clip(NAMES[k],synthesize(k),PEAKS[k]) for k in range(3)]}
    (OUTPUT/'manifest.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    preview()
    print(json.dumps(report,indent=2))
