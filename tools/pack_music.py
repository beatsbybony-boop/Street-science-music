#!/usr/bin/env python3
# Packs assets/music/trackNN.mp3 into assets/music.bin (embedded in EBOOT.PBP as DATA.PSAR).
import glob,os,re,struct
files={int(re.search(r'track(\d+)',f).group(1)):f for f in glob.glob('assets/music/track*.mp3')}
N=32; data=b''; hdr_len=8+N*8; ents=[]
for t in range(N):
    if t in files:
        d=open(files[t],'rb').read(); ents.append((hdr_len+len(data),len(d))); data+=d
    else: ents.append((0,0))
open('assets/music.bin','wb').write(b'SSMU'+struct.pack('<I',N)+b''.join(struct.pack('<II',o,s) for o,s in ents)+data)
print(len(data),'bytes of music')
