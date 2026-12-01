"""Chuẩn hóa file ElevenLabs đã có, không gọi API hoặc dùng thêm credit."""
import argparse
import hashlib
import json
import math
from pathlib import Path
import wave

import numpy as np
import soundfile as sf

ROOT=Path(__file__).resolve().parents[1]

def prepare(source,output):
    audio,rate=sf.read(source,dtype='float64',always_2d=True)
    if rate!=44100 or audio.shape!=(441000,2):
        raise ValueError('Can dung ban stereo 10 giay, 44.1 kHz da duoc chon.')
    audio-=audio.mean(axis=0,keepdims=True)
    # Làm trơn mối nối PCM; giữ nguyên độ dài và ảnh stereo của bản đã chọn.
    count=rate//200
    blend=(.5+.5*np.cos(np.linspace(0,math.pi,count)))[:,None]
    first,last=audio[0].copy(),audio[-1].copy()
    midpoint=(first+last)*.5
    audio[:count]+=(midpoint-first)*blend
    audio[-count:]+=(midpoint-last)*blend[::-1]
    rms=float(np.sqrt(np.mean(audio**2)))
    peak=float(np.max(np.abs(audio)))
    gain=min(.08/rms,.65/peak)
    pcm=np.rint(audio*gain*32767).astype('<i2')
    output.parent.mkdir(parents=True,exist_ok=True)
    with wave.open(str(output),'wb') as wav:
        wav.setparams((2,2,rate,0,'NONE','not compressed'))
        wav.writeframes(pcm.tobytes())
    normalized=pcm.astype('float64')/32767
    seam=int(np.max(np.abs(pcm[0].astype('int32')-pcm[-1].astype('int32'))))
    assert seam<=1 and np.max(np.abs(normalized))<.66
    result={'file':output.name,'seconds':10.0,'sample_rate':rate,'channels':2,'bits':16,
        'peak_dbfs':round(20*math.log10(float(np.max(np.abs(normalized)))),2),
        'rms_dbfs':round(20*math.log10(float(np.sqrt(np.mean(normalized**2)))),2),
        'loop_seam_step':seam,'bytes':output.stat().st_size,'sha256':hashlib.sha256(output.read_bytes()).hexdigest(),
        'source_sha256':hashlib.sha256(source.read_bytes()).hexdigest(),'gain_db':round(20*math.log10(gain),2),
        'source_provider':'ElevenLabs','model':'eleven_text_to_sound_v2','original_generation_credits':100,'processing_api_calls':0}
    manifest_path=output.with_name('manifest.json')
    previous=json.loads(manifest_path.read_text(encoding='utf-8'))
    wind=next(item for item in previous['files'] if item['file']=='meadow-wind.wav')
    manifest={'processor':'tools/prepare-butterfly-audio.py','source':'Existing ElevenLabs preview plus procedural wind',
        'processing_api_calls':0,'runtime_online_calls':0,'files':[wind,result],
        'attribution':'Butterfly ambience generated with ElevenLabs (https://elevenlabs.io). Loop processing by 4Crown Studio.'}
    manifest_path.write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(result,indent=2))

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--input',type=Path,required=True)
    parser.add_argument('--output',type=Path,default=ROOT/'assets/sounds/butterfly/fairy-garden-elevenlabs.wav')
    args=parser.parse_args()
    prepare(args.input,args.output)
