"""Offline Windows/Tk listening workbench. C renderer is the actual DSP source.
No device audio or production framework. WAV input / float reference / PCM playback.
"""
from __future__ import annotations
import argparse
import hashlib
import json
import math
from pathlib import Path
import queue
import random
import subprocess
import tempfile
import threading
import time
import numpy as np
from scipy.io import wavfile
from scipy.signal import fftconvolve, resample_poly

FS = 48000
HERE = Path(__file__).resolve().parent
DEFAULTS = dict(decay=75, dwell=64, tone=100, drip=127, tail_level=127,
                legacy_time=60, legacy_size=55, mix=30, ir_taps=1536,
                trim_ms=0., fade_ms=10., ir_gain_db=0., tail_seconds=6.)


def load_wav(path, rate, impulse=False):
    fs, x = wavfile.read(path)
    if x.ndim == 1:
        x = x[:, None]
    if x.ndim != 2 or x.shape[1] not in (1, 2) or not len(x) or fs <= 0:
        raise ValueError(f"Expected a nonempty mono/stereo WAV: {path}")
    if x.dtype == np.uint8:
        x = (x.astype(np.float64) - 128.) / 128.
    elif np.issubdtype(x.dtype, np.signedinteger):
        x = x.astype(np.float64) / (2 ** (8*x.dtype.itemsize-1))
    else:
        x = x.astype(np.float64)
    if not np.all(np.isfinite(x)):
        raise ValueError(f"Non-finite WAV samples: {path}")
    if fs != rate:
        g = math.gcd(fs, rate)
        x = resample_poly(x, rate//g, fs//g, axis=0)
        if impulse:
            x *= fs/rate
    return x.astype(np.float32)


def prepare_ir(path, taps, trim_ms, fade_ms, gain_db):
    full = load_wav(path, FS, impulse=True)[:, 0]  # explicitly select L; no downmix
    trim = round(trim_ms * FS / 1000.)
    if trim >= len(full):
        raise ValueError("IR trim removes the entire recording")
    full = full[trim:].copy() * np.float32(10.**(gain_db/20.))
    # IR rate conversion preserves continuous convolution gain (Fs_in/Fs_out).
    # resample_poly alone changes the discrete coefficient sum by ~0.5.
    half = (2.*resample_poly(full, 1, 2)).astype(np.float32)
    early = half[:taps].copy()
    if len(early) < taps:
        early = np.pad(early, (0, taps-len(early)))
    fade = min(round(fade_ms*24000/1000.), taps//2)
    if fade > 1:
        early[-fade:] *= .5*(1+np.cos(np.linspace(0, np.pi, fade)))
    if not np.any(early) or not np.all(np.isfinite(early)):
        raise ValueError("Selected early IR is silent or invalid; inspect onset/trim")
    return full, early.astype(np.float32)


def locate_renderer():
    for folder in ("build-win/Release", "build-win", "build/Release", "build"):
        for name in ("spring_render.exe", "spring_render"):
            p = HERE/folder/name
            if p.is_file():
                return p
    raise FileNotFoundError("Build the native renderer first (build_windows.bat or CMake).")


def rms(x):
    return float(np.sqrt(np.mean(np.square(x, dtype=np.float64))))


def peak(x):
    return float(np.max(np.abs(x)))


def pcm(path, x, gain):
    wavfile.write(path, FS, np.rint(np.clip(x*gain, -1., 1.)*32767.).astype(np.int16))


def validate(settings):
    for k in ("decay", "dwell", "tone", "drip", "tail_level", "legacy_time", "legacy_size"):
        if not isinstance(settings[k], int) or not 0 <= settings[k] <= 127:
            raise ValueError(f"{k}: expected integer 0..127")
    if not 0 <= settings["mix"] <= 100 or not 1 <= settings["ir_taps"] <= 2048:
        raise ValueError("Mix: 0..100; IR taps: 1..2048")
    for k, lo, hi in (("trim_ms",0,10000),("fade_ms",0,100),("ir_gain_db",-30,30),("tail_seconds",1,20)):
        if not lo <= settings[k] <= hi:
            raise ValueError(f"{k}: {lo}..{hi}")


def render_batch(inputs, ir_path, output, settings, renderer, match=True, blind=False, log=print):
    validate(settings)
    renderer = Path(renderer).resolve(strict=True)
    output = Path(output).resolve()
    output.mkdir(parents=True, exist_ok=True)
    full = early = None
    if ir_path:
        full, early = prepare_ir(ir_path, settings["ir_taps"], settings["trim_ms"], settings["fade_ms"], settings["ir_gain_db"])
    else:
        log("No IR selected: rendering LegacySpring and Parametric only.")
    modes = ["legacy", "parametric"] + (["hybrid"] if early is not None else [])
    outputs = []
    for index, input_path in enumerate(inputs, 1):
        log(f"Input: {Path(input_path).name}")
        source = load_wav(input_path, FS)
        if source.shape[1] == 1:
            source = np.repeat(source, 2, axis=1)
        dry = np.pad(source, ((0,round(settings["tail_seconds"]*FS)),(0,0)))
        # Silence preroll removes enable fade from wet-only comparisons.
        padded = np.pad(dry, ((256,0),(0,0)))
        dest = output/f"{index:02d}_{Path(input_path).stem}_{time.time_ns()}"
        dest.mkdir()
        wet = {}
        timings = {}
        with tempfile.TemporaryDirectory() as td:
            tmp = Path(td)
            padded.astype("<f4").tofile(tmp/"input.f32")
            if early is not None:
                early.astype("<f4").tofile(tmp/"ir.f32")
            args = [str(settings[k]) for k in ("decay","dwell","tone","drip","tail_level","legacy_time","legacy_size")]
            for mode in modes:
                start = time.perf_counter()
                subprocess.run([str(renderer),mode,"input.f32","wet.f32","ir.f32" if mode=="hybrid" else "-",*args],cwd=td,check=True,capture_output=True)
                timings[mode] = time.perf_counter()-start
                y = np.fromfile(tmp/"wet.f32",dtype="<f4")
                if y.size != padded.size or not np.all(np.isfinite(y)):
                    raise RuntimeError(f"Invalid native output: {mode}")
                wet[mode] = y.reshape(-1,2)[256:].copy()
                log(f"  {mode}: {timings[mode]:.2f}s (host offline)")
        if full is not None:
            # Linear full tank reference; no synthesized decay, tone or dwell.
            # All wet levels can optionally be matched below, preserving shape.
            y = fftconvolve(dry[:,0],full,mode="full")[:len(dry)].astype(np.float32)
            wet["full_ir"] = np.repeat(y[:,None],2,axis=1)
            wavfile.write(dest/"prepared_early_24k.wav",24000,early)
        ref = "full_ir" if full is not None else "parametric"
        target = rms(wet[ref])
        gains = {k: (float(np.clip(target/rms(v),10**(-18/20),10**(18/20))) if match and target>1.e-12 and rms(v)>1.e-12 else 1.) for k,v in wet.items()}
        m = settings["mix"]/100.
        matched = {k:v*gains[k] for k,v in wet.items()}
        mixes = {k:dry*(1.-m)+v*m for k,v in matched.items()}
        max_peak = max([peak(dry)] + [peak(v) for v in matched.values()] + [peak(v) for v in mixes.values()])
        headroom = min(1.,.98/max(max_peak,1.e-12))
        keys = list(wet)
        if blind:
            random.SystemRandom().shuffle(keys)
        labels = {k:chr(65+i) if blind else k for i,k in enumerate(keys)}
        manifest = dict(input=str(Path(input_path).resolve()),ir=str(Path(ir_path).resolve()) if ir_path else None,
                        ir_sha256=hashlib.sha256(Path(ir_path).read_bytes()).hexdigest() if ir_path else None,
                        settings=settings,source_frames=len(source),output_frames=len(dry),sample_rate=FS,
                        wet_rms_matched=match,reference=ref,common_pcm_gain=headroom,results={})
        pcm(dest/"dry_listen.wav",dry,headroom)
        outputs.append(dest/"dry_listen.wav")
        for k in keys:
            name=labels[k]
            wavfile.write(dest/f"{name}_wet_f32.wav",FS,wet[k])
            wavfile.write(dest/f"{name}_mix_f32.wav",FS,dry*(1.-m)+wet[k]*m)
            pcm(dest/f"{name}_wet_listen.wav",matched[k],headroom)
            pcm(dest/f"{name}_mix_listen.wav",mixes[k],headroom)
            outputs.extend([dest/f"{name}_wet_listen.wav",dest/f"{name}_mix_listen.wav"])
            manifest["results"][name]=dict(algorithm=k,raw_wet_rms=rms(wet[k]),raw_wet_peak=peak(wet[k]),wet_match_gain=gains[k],host_seconds=timings.get(k))
        (dest/"manifest.json").write_text(json.dumps(manifest,indent=2,ensure_ascii=False),encoding="utf-8")
        log(f"Saved: {dest}")
    return outputs


def gui():
    import tkinter as tk
    from tkinter import filedialog, messagebox, ttk
    root=tk.Tk();root.title("CP100FX Spring Listening Lab");root.geometry("920x740")
    panel=ttk.Frame(root,padding=12);panel.pack(fill="both",expand=True)
    panel.columnconfigure(1,weight=1)
    inputs=[];files=[];events=queue.Queue();input_label=tk.StringVar(value="No WAV files")
    ir=tk.StringVar();out=tk.StringVar(value=str(HERE/"listening-output"));match=tk.BooleanVar(value=True);blind=tk.BooleanVar(value=False)
    def choose_inputs():
        paths=filedialog.askopenfilenames(filetypes=[("WAV files","*.wav")]);
        if paths:inputs[:]=paths;input_label.set(f"{len(paths)} files: "+", ".join(Path(x).name for x in paths))
    def pick_ir():
        p=filedialog.askopenfilename(filetypes=[("WAV files","*.wav")]);
        if p:ir.set(p)
    def pick_out():
        p=filedialog.askdirectory();
        if p:out.set(p)
    ttk.Button(panel,text="Choose dry WAV files",command=choose_inputs).grid(row=0,column=0,sticky="w")
    ttk.Label(panel,textvariable=input_label,wraplength=620).grid(row=0,column=1,sticky="w",padx=8)
    ttk.Button(panel,text="Choose full Spring IR",command=pick_ir).grid(row=1,column=0,sticky="w")
    ttk.Entry(panel,textvariable=ir).grid(row=1,column=1,sticky="ew",padx=8)
    ttk.Button(panel,text="Output folder",command=pick_out).grid(row=2,column=0,sticky="w")
    ttk.Entry(panel,textvariable=out).grid(row=2,column=1,sticky="ew",padx=8)
    controls=ttk.LabelFrame(panel,text="Render settings",padding=8);controls.grid(row=3,column=0,columnspan=2,sticky="ew",pady=8)
    variables={}
    for i,(k,v) in enumerate(DEFAULTS.items()):
        var=tk.StringVar(value=str(v));variables[k]=var
        ttk.Label(controls,text=k.replace("_"," ")).grid(row=i//3,column=(i%3)*2,sticky="w",padx=3)
        ttk.Entry(controls,textvariable=var,width=9).grid(row=i//3,column=(i%3)*2+1,sticky="w",padx=3,pady=2)
    ttk.Checkbutton(panel,text="Match wet RMS (max +/-18 dB)",variable=match).grid(row=4,column=0,sticky="w")
    ttk.Checkbutton(panel,text="Blind labels (manifest reveals)",variable=blind).grid(row=4,column=1,sticky="w")
    logbox=tk.Text(panel,height=7,state="disabled",wrap="word");logbox.grid(row=6,column=0,columnspan=2,sticky="ew",pady=5)
    listing=tk.Listbox(panel,height=12,exportselection=False);listing.grid(row=7,column=0,columnspan=2,sticky="nsew");panel.rowconfigure(7,weight=1)
    def addlog(text):
        logbox.configure(state="normal");logbox.insert("end",text+"\n");logbox.see("end");logbox.configure(state="disabled")
    def launch():
        if not inputs:messagebox.showerror("Input","Select dry WAV files first.");return
        try:
            settings={k:type(v)(variables[k].get()) for k,v in DEFAULTS.items()};validate(settings);renderer=locate_renderer()
            args=(list(inputs),ir.get() or None,out.get(),settings,renderer,match.get(),blind.get())
        except Exception as e:messagebox.showerror("Settings",str(e));return
        run.configure(state="disabled");listing.delete(0,"end");files.clear()
        def worker():
            try:events.put(("done",render_batch(*args,log=lambda s:events.put(("log",s)))))
            except Exception as e:events.put(("error",str(e)))
        threading.Thread(target=worker,daemon=True).start()
    def pump():
        try:
            while True:
                kind,data=events.get_nowait()
                if kind=="log":addlog(data)
                elif kind=="error":addlog(data);run.configure(state="normal");messagebox.showerror("Render failed",data)
                else:
                    files.extend(data)
                    for p in files:listing.insert("end",f"{p.parent.name} / {p.name}")
                    run.configure(state="normal");addlog("Done. Select a listening WAV and Play.")
        except queue.Empty:pass
        root.after(100,pump)
    def play():
        sel=listing.curselection()
        if not sel:return
        try:
            import winsound
            winsound.PlaySound(str(files[sel[0]]),winsound.SND_FILENAME|winsound.SND_ASYNC)
        except Exception as e:messagebox.showerror("Playback",str(e))
    def stop():
        try:
            import winsound
            winsound.PlaySound(None,0)
        except ImportError:pass
    run=ttk.Button(panel,text="Render comparison",command=launch);run.grid(row=5,column=0,sticky="w",pady=4)
    row=ttk.Frame(panel);row.grid(row=8,column=0,columnspan=2,sticky="w",pady=8)
    ttk.Button(row,text="Play selected",command=play).pack(side="left",padx=4);ttk.Button(row,text="Stop",command=stop).pack(side="left",padx=4)
    listing.bind("<Double-Button-1>",lambda event:play())
    root.after(100,pump);root.mainloop()


def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--input",nargs="+");p.add_argument("--ir");p.add_argument("--output",default=str(HERE/"listening-output"));p.add_argument("--renderer");p.add_argument("--no-match",action="store_true");p.add_argument("--blind",action="store_true")
    for k,v in DEFAULTS.items():p.add_argument("--"+k.replace("_","-"),type=type(v),default=v)
    args=p.parse_args()
    if not args.input:gui();return
    settings={k:getattr(args,k) for k in DEFAULTS}
    render_batch(args.input,args.ir,args.output,settings,args.renderer or locate_renderer(),not args.no_match,args.blind)

if __name__=="__main__":main()
