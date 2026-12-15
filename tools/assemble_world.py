# src/world_vec.c = head (textures, sky) + body (the vector world) + tail (2D helpers). Edit the .inc files, then run this.
import os
here=os.path.dirname(os.path.abspath(__file__))+'/'
r=lambda n:open(here+n).read()
open(here+'../src/world_vec.c','w').write(r('world_vec.head.inc')+r('world_vec.body.inc')+r('world_vec.tail.inc'))
