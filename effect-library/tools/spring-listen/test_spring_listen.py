"""End-to-end offline smoke test. Synthetic signals, not a spring sound test."""
import argparse
import json
from pathlib import Path
import subprocess
import tempfile
import numpy as np
from scipy.io import wavfile
from spring_listen import DEFAULTS, render_batch, locate_renderer


def main():
    p=argparse.ArgumentParser();p.add_argument("--renderer");a=p.parse_args()
    renderer=Path(a.renderer or locate_renderer()).resolve()
    with tempfile.TemporaryDirectory() as td:
        d=Path(td);fs=44100;t=np.arange(fs//2)/fs
        x=(.3*np.sin(2*np.pi*110*t)+.07*np.sin(2*np.pi*660*t))*np.exp(-5*t)
        wavfile.write(d/"input.wav",fs,np.asarray(x*32767,np.int16))
        h=np.zeros((48000,2),np.float32);h[1600,:]=.25;h[2400,:]=-.13;h[4000,:]=.07
        wavfile.write(d/"synthetic.wav",96000,h)
        settings=dict(DEFAULTS,tail_seconds=1.)
        for path,match,blind,expected in [(d/"synthetic.wav",True,True,4),(None,False,False,2)]:
            outputs=render_batch([d/"input.wav"],path,d/"out",settings,renderer,match,blind)
            m=json.loads((outputs[0].parent/"manifest.json").read_text(encoding="utf-8"))
            assert len(m["results"])==expected and len(outputs)==1+2*expected
            for k in m["results"]:
                for suffix in ("wet_f32","mix_f32","wet_listen","mix_listen"):
                    fs,y=wavfile.read(outputs[0].parent/f"{k}_{suffix}.wav")
                    assert fs==48000 and y.shape==(m["output_frames"],2) and np.isfinite(y).all()
                    if "listen" in suffix:assert np.abs(y.astype(np.int32)).max()<=32113
        # Real module SRC check with unity FIR and no algorithmic tail.
        np.array([1.],dtype="<f4").tofile(d/"unity.f32");rms=[]
        for f in (3000,16000):
            x=np.zeros((48000,2),dtype="<f4");t=np.arange(48000-256)/48000.
            x[256:,0]=.25*np.sin(2*np.pi*f*t);x.tofile(d/"input.f32")
            subprocess.run([str(renderer),"hybrid","input.f32","output.f32","unity.f32","75","64","127","127","0","60","55"],cwd=d,check=True)
            y=np.fromfile(d/"output.f32",dtype="<f4").reshape(-1,2)[24000:,0]
            rms.append(np.sqrt(np.mean(y*y)))
        assert rms[1]/rms[0]<.001
        print("SRC ratio dB:",20*np.log10(rms[1]/rms[0]))
    print("Spring listening batch smoke PASS")

if __name__=="__main__":main()
