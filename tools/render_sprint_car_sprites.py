#!/usr/bin/env python3
"""Render the sprint-car OBJ as transparent PNG sprites using a small CPU rasterizer.

Run: python3 tools/render_sprint_car_sprites.py
Requires only Pillow and numpy. No Blender, GPU, or network access.
"""
from pathlib import Path
import math
import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
MODEL = ROOT / "assets/vehicles/sprint-cars/model/sprint-car.obj"
MTL = ROOT / "assets/vehicles/sprint-cars/model/sprint-car.mtl"
OUT = ROOT / "assets/vehicles/sprint-cars/sprites"
SIZE = 640
CARS = [
    ("mello-42", "42"), ("larson-57", "57"), ("macri-39m", "39M"),
    ("dietrich-48", "48"), ("deitz-23", "23"), ("day-14", "14"), ("slade-13", "13"),
    ("abreu-24", "24"), ("gravel-2", "2"),
]

def load_materials(path):
    mats, current = {}, None
    for raw in path.read_text().splitlines():
        p = raw.split()
        if not p: continue
        if p[0] == "newmtl":
            current = p[1]; mats[current] = {"color": (190,190,190), "texture": None}
        elif current and p[0] == "Kd":
            mats[current]["color"] = tuple(int(max(0,min(1,float(v)))*255) for v in p[1:4])
        elif current and p[0] == "map_Kd":
            tex = (path.parent / " ".join(p[1:])).resolve()
            mats[current]["texture"] = tex
    return mats

def load_obj(path):
    vertices, uvs, tris = [], [], []
    mats = load_materials(MTL)
    active = None
    for raw in path.read_text().splitlines():
        p = raw.split()
        if not p: continue
        if p[0] == "v": vertices.append(tuple(map(float,p[1:4])))
        elif p[0] == "vt": uvs.append(tuple(map(float,p[1:3])))
        elif p[0] == "usemtl": active = p[1]
        elif p[0] == "f":
            face=[]
            for token in p[1:]:
                bits=token.split("/")
                vi=int(bits[0]); vi=vi-1 if vi>0 else len(vertices)+vi
                ti=None
                if len(bits)>1 and bits[1]:
                    ti=int(bits[1]); ti=ti-1 if ti>0 else len(uvs)+ti
                face.append((vi,ti))
            for j in range(1,len(face)-1):
                tris.append((face[0],face[j],face[j+1],active))
    return np.asarray(vertices,dtype=np.float32), uvs, tris, mats

def unit(v):
    n=np.linalg.norm(v)
    return v/n if n else v

def render(vertices, uvs, tris, mats, livery, number):
    # Front-right three-quarter view; the car's nose is +Z and its right side is -X.
    target=np.array([0.0,0.95,0.0],dtype=np.float32)
    camera=np.array([-4.8,3.1,5.2],dtype=np.float32)
    forward=unit(target-camera)
    right=unit(np.cross(forward,np.array([0.0,1.0,0.0],dtype=np.float32)))
    up=unit(np.cross(right,forward))
    rel=vertices-camera
    px=rel@right; py=rel@up; depth=rel@forward
    span=max(float(px.max()-px.min()),float(py.max()-py.min()))
    scale=(SIZE*0.84)/max(span,0.001)
    sx=(px-(px.max()+px.min())/2)*scale+SIZE/2
    sy=SIZE/2-(py-(py.max()+py.min())/2)*scale
    zbuf=np.full((SIZE,SIZE),np.inf,dtype=np.float32)
    rgb=np.zeros((SIZE,SIZE,3),dtype=np.uint8)
    alpha=np.zeros((SIZE,SIZE),dtype=np.uint8)
    light=unit(np.array([-0.35,0.82,0.45],dtype=np.float32))
    tex_cache={}
    for face in tris:
        (ia,ta),(ib,tb),(ic,tc),matname=face
        ids=[ia,ib,ic]
        pts=np.array([[sx[i],sy[i]] for i in ids],dtype=np.float32)
        z=np.array([depth[i] for i in ids],dtype=np.float32)
        area=(pts[1,0]-pts[0,0])*(pts[2,1]-pts[0,1])-(pts[1,1]-pts[0,1])*(pts[2,0]-pts[0,0])
        if abs(area)<0.01: continue
        xmin=max(0,int(math.floor(pts[:,0].min())))
        xmax=min(SIZE-1,int(math.ceil(pts[:,0].max())))
        ymin=max(0,int(math.floor(pts[:,1].min())))
        ymax=min(SIZE-1,int(math.ceil(pts[:,1].max())))
        if xmax<xmin or ymax<ymin: continue
        yy,xx=np.mgrid[ymin:ymax+1,xmin:xmax+1]
        x=xx.astype(np.float32)+0.5; y=yy.astype(np.float32)+0.5
        w0=((pts[1,0]-x)*(pts[2,1]-y)-(pts[1,1]-y)*(pts[2,0]-x))/area
        w1=((pts[2,0]-x)*(pts[0,1]-y)-(pts[2,1]-y)*(pts[0,0]-x))/area
        w2=1.0-w0-w1
        inside=(w0>=-1e-5)&(w1>=-1e-5)&(w2>=-1e-5)
        zz=w0*z[0]+w1*z[1]+w2*z[2]
        old=zbuf[ymin:ymax+1,xmin:xmax+1]
        mask=inside&(zz<old)
        if not mask.any(): continue
        material=mats.get(matname,{"color":(180,180,180),"texture":None})
        base=np.empty((yy.shape[0],xx.shape[1],3),dtype=np.float32)
        base[:]=material["color"]
        uv_indices=[ta,tb,tc]
        tex_path=livery if matname=="livery" else material.get("texture")
        if all(t is not None and 0<=t<len(uvs) for t in uv_indices) and tex_path and Path(tex_path).is_file():
            key=str(tex_path)
            if key not in tex_cache: tex_cache[key]=np.asarray(Image.open(tex_path).convert("RGB"))
            tex=tex_cache[key]
            uv=np.asarray([uvs[t] for t in uv_indices],dtype=np.float32)
            uu=w0*uv[0,0]+w1*uv[1,0]+w2*uv[2,0]
            vv=w0*uv[0,1]+w1*uv[1,1]+w2*uv[2,1]
            tx=np.clip((uu*(tex.shape[1]-1)).astype(np.int32),0,tex.shape[1]-1)
            ty=np.clip(((1-vv)*(tex.shape[0]-1)).astype(np.int32),0,tex.shape[0]-1)
            base=tex[ty,tx].astype(np.float32)
        a,b,c=[vertices[i] for i in ids]
        normal=unit(np.cross(b-a,c-a))
        shade=0.60+0.38*abs(float(np.dot(normal,light)))
        # Small specular lift keeps the flat-shaded model readable without fake outlines.
        base=np.clip(base*shade+8,0,255).astype(np.uint8)
        region=rgb[ymin:ymax+1,xmin:xmax+1]
        region[mask]=base[mask]
        old[mask]=zz[mask]
        alpha[ymin:ymax+1,xmin:xmax+1][mask]=255
    image=Image.fromarray(np.dstack([rgb,alpha]),"RGBA")
    # Trim transparent bounds and center consistently on a square transparent canvas.
    bbox=image.getbbox()
    if bbox:
        crop=image.crop(bbox)
        fitted=Image.new("RGBA",(SIZE,SIZE),(0,0,0,0))
        crop.thumbnail((SIZE-24,SIZE-24),Image.Resampling.LANCZOS)
        fitted.alpha_composite(crop,((SIZE-crop.width)//2,(SIZE-crop.height)//2))
        image=fitted
    return image

def main():
    if not MODEL.is_file(): raise SystemExit("Missing sprint-car OBJ: "+str(MODEL))
    vertices,uvs,tris,mats=load_obj(MODEL)
    OUT.mkdir(parents=True,exist_ok=True)
    for stem,num in CARS:
        atlas=ROOT/"assets/vehicles/sprint-cars"/("livery-"+stem+".png")
        if not atlas.is_file():
            raise SystemExit("Missing livery atlas. Run tools/gen_sprint_tex.py first: "+str(atlas))
        image=render(vertices,uvs,tris,mats,atlas,num)
        image.save(OUT/("sprint-"+stem+".png"),optimize=True)
        print("Rendered",num,"->",OUT/("sprint-"+stem+".png"))
    print("Rendered all eight transparent sprint-car sprites.")

if __name__=="__main__": main()
