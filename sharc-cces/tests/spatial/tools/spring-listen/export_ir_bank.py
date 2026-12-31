"""Export one selected, redistribution-cleared raw IR to an immutable C bank.
Does not install/select a firmware bank; audition and approve it first.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
from spring_listen import prepare_ir


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("raw",type=Path);p.add_argument("output",type=Path)
    p.add_argument("--name",required=True);p.add_argument("--source-url",required=True)
    p.add_argument("--author",required=True);p.add_argument("--license",required=True)
    p.add_argument("--taps",type=int,default=1536);p.add_argument("--trim-ms",type=float,default=0.)
    p.add_argument("--fade-ms",type=float,default=10.);p.add_argument("--gain-db",type=float,default=0.)
    a=p.parse_args()
    if not re.fullmatch(r"[A-Za-z][A-Za-z0-9_]*",a.name) or not 1<=a.taps<=2048:
        p.error("name must be a C identifier starting with a letter; taps 1..2048")
    if not (0<=a.trim_ms<=10000 and 0<=a.fade_ms<=100 and -30<=a.gain_db<=30):
        p.error("invalid trim/fade/gain")
    if a.output.suffix.lower()!=".h":p.error("output must be a .h file")
    _,early=prepare_ir(a.raw,a.taps,a.trim_ms,a.fade_ms,a.gain_db)
    guard="CP100FX_SPRING_IR_"+a.name.upper()+"_H"
    lines=[f"#ifndef {guard}",f"#define {guard}","/* Generated immutable 24 kHz causal IR; see sibling JSON provenance. */",
           f"#define {a.name.upper()}_IR_TAPS {a.taps}u",f"static const float {a.name}_ir[{a.taps}]={{"]
    for i in range(0,len(early),8):lines.append("    "+", ".join(f"{v:.9e}f" for v in early[i:i+8])+",")
    lines += ["};","#endif",""]
    a.output.parent.mkdir(parents=True,exist_ok=True)
    a.output.write_text("\n".join(lines),encoding="ascii")
    meta=dict(source_url=a.source_url,author=a.author,license=a.license,raw_name=a.raw.name,
              raw_sha256=hashlib.sha256(a.raw.read_bytes()).hexdigest(),sample_rate=24000,
              taps=a.taps,channel="L",trim_ms=a.trim_ms,fade_ms=a.fade_ms,gain_db=a.gain_db,
              header_sha256=hashlib.sha256(a.output.read_bytes()).hexdigest(),
              note="Verify redistribution rights and listening approval before committing or binding in firmware.")
    a.output.with_suffix(".json").write_text(json.dumps(meta,indent=2,ensure_ascii=False),encoding="utf-8")

if __name__=="__main__":main()
