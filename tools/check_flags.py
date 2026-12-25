#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (c) 2026 OE4JHW (EasyDV)
# The C-SKY compiler can keep a compare's flag (C) across a call and use it after: the call has changed it. In 0.14.2
# that made every row of the side menu unselected on the radio (ui_side.c draw_fields). This reads an image's code and
# fails on every instruction that uses C with a call between it and what set it, on some path.
#   python3 tools/check_flags.py IMAGE.elf [CROSS]
import os, re, subprocess, sys
cross = sys.argv[2] if len(sys.argv) > 2 else os.environ.get("CROSS", "csky-elf-")
lines = subprocess.run([cross + "objdump", "-d", sys.argv[1]], check=True, capture_output=True, text=True).stdout.split("\n")
ins=[]  # (addr, mnem, ops, fn)
fn=''
for l in lines:
    m=re.match(r'^([0-9a-f]+) <(.+)>:',l)
    if m: fn=m.group(2); continue
    m=re.match(r'^\s*([0-9a-f]+):\t(?:[0-9a-f]{4} ?[0-9a-f]{0,4}\s*)\t(\S+)\s*(.*)$',l)
    if m: ins.append((int(m.group(1),16),m.group(2),m.group(3),fn))
idx={a:i for i,(a,_,_,_) in enumerate(ins)}
preds={}
UNCOND={'br','jmp','rts','pop','jmpi','rte','bkpt','jmpix'}
BR={'br','bt','bf','bez','bnez','bhz','blsz','blz','bhsz','jbt','jbf','jbr'}
for i,(a,mn,op,f) in enumerate(ins):
    if mn in BR:
        m=re.search(r'0x([0-9a-f]+)',op)
        if m:
            t=int(m.group(1),16)
            if t in idx: preds.setdefault(idx[t],[]).append(i)
def fallpred(i):
    if i==0: return None
    p=ins[i-1]
    if p[3]!=ins[i][3]: return None
    if p[1] in UNCOND or p[1] in ('.short','.long'): return None
    return i-1
SETC=re.compile(r'^(cmp\w*|tst\w*|btsti\w*|setc|clrc|addc|subc|lsrc|lslc|xsr|tstnbz|dec\w+|inc\w+)$')
USEC={'mvc','mvcv','bt','bf','addc','subc','incf','inct','decf','dect','movt','movf','jbt','jbf'}
CALL={'bsr','jsr'}
bad=[]
for i,(a,mn,op,f) in enumerate(ins):
    if mn not in USEC: continue
    seen=set(); stack=[i]; found=False
    first=True
    while stack and not found:
        k=stack.pop()
        ps=[]
        fp=fallpred(k)
        if fp is not None: ps.append(fp)
        ps+=preds.get(k,[])
        for p in ps:
            if p in seen: continue
            seen.add(p)
            pm=ins[p][1]
            if SETC.match(pm): continue
            if pm in CALL: found=True; bad.append((f,hex(a),mn,hex(ins[p][0]))); break
            if pm in BR and pm!='br' and p!=k-1: pass
            stack.append(p)
for b in bad:
    print("flag across a call: %s at %s (%s), the call at %s" % b)
print("check_flags %s: %d of %d uses of the flag after a call" % (os.path.basename(sys.argv[1]), len(bad), sum(1 for x in ins if x[1] in USEC)))
sys.exit(1 if bad else 0)
