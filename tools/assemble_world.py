import os
here=os.path.dirname(os.path.abspath(__file__))+'/'; src=here+'../src/'
w=open(src+'world.c').read().split('\n')
def upto(s): return next(i for i,l in enumerate(w) if l.startswith(s))
head=w[:upto('/* ---- tile queries')]
# drop legacy terrain includes
out=[]; skip=False
for l in head:
    if l.startswith('#ifdef FRESH_MAP_CANDIDATE'): skip=True; continue
    if skip:
        if l.startswith('#endif'): skip=False
        continue
    out.append(l.replace('void world_init(void){','static void make_textures(void){'))
sky=w[upto('static uint32_t lerpc'):upto('/* ---- buckets')]
tail=w[upto('/* ---- 2D helpers'):]
body=open(here+'world_vec.body.inc').read()
open(src+'world_vec.c','w').write('/* Vector world: real footprints and streets. Textures, sky and 2D helpers come from world.c. */\n'+'\n'.join(out+sky)+'\n'+body+'\n'+'\n'.join(tail))
