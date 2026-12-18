"""Plot a Planetor drain-v2 network. Optional offline diagnostic with NumPy and Pillow."""
from pathlib import Path
import math
import sys
import numpy as np
from PIL import Image, ImageDraw

path = Path(sys.argv[1])
cells = np.fromfile(path, offset=40, dtype=[('height','<f4'),('spill','<f4'),('area','<f4'),('parent','<i4')])
n = 256
assert len(cells) == 6*n*n
idx = np.arange(len(cells))
face = idx // (n*n)
x = (idx % n+.5)*2/n - 1
y = ((idx//n) % n+.5)*2/n - 1
major = 1 - (face % 2)*2
ax = face//2
xyz = np.array([np.choose(ax, seq) for seq in [(major,y,x),(x,major,y),(y,x,major)]])
xyz /= np.linalg.norm(xyz,axis=0)
w,h = 4096,2048
px = (np.arctan2(xyz[0],-xyz[2])/(2*math.pi)+.5)*w
py = (.5-np.arcsin(xyz[1])/math.pi)*h
rgb = np.empty((h,w,3), dtype=np.uint8)
longitude = (np.arange(w)+.5)*2*math.pi/w - math.pi
for row in range(h):
    lat = math.pi*(.5-(row+.5)/h)
    d = np.array([np.sin(longitude)*math.cos(lat),np.full(w,math.sin(lat)),-np.cos(longitude)*math.cos(lat)])
    a = np.argmax(abs(d),axis=0)
    axis = d[a,np.arange(w)]
    f = 2*a+(axis<0)
    u,v = [np.clip((d[(a+k)%3,np.arange(w)]/abs(axis)+1)*128-.5,0,254.99999) for k in (1,2)]
    i = f*n*n + u.astype(int) + v.astype(int)*n
    s,t = u%1,v%1
    z = cells['height']
    y0 = z[i]*(1-s)+z[i+1]*s
    y1 = z[i+n]*(1-s)+z[i+n+1]*s
    height = y0*(1-t)+y1*t
    levels = [-5000,-1500,-1,0,800,2300,4200,9100]
    palette = [(6,16,30),(10,32,49),(21,66,79),(32,64,59),(58,81,69),(129,114,86),(211,193,157),(235,239,235)]
    rgb[row] = np.stack([np.interp(height,levels,c) for c in zip(*palette)],axis=1)
image = Image.fromarray(rgb)
draw = ImageDraw.Draw(image)
# Widths are exaggerated so a catchment is legible on a planet-scale map.
for i in np.flatnonzero((cells['parent']>=0)&(cells['area']>=8500)):
    j = cells['parent'][i]
    dx = (px[j]-px[i]+w/2)%w-w/2
    width = max(1,min(6,int(math.sqrt(cells['area'][i])/85)))
    for k in (0,-w,w):
        draw.line((px[i]+k,py[i],px[i]+k+dx,py[j]),fill=(76,207,231),width=width)
for i in np.flatnonzero((cells['height']>0)&(cells['spill']-cells['height']>=24)):
    r = min(3,.8+math.sqrt(cells['spill'][i]-cells['height'][i])*.065)
    draw.ellipse((px[i]-r,py[i]-r,px[i]+r,py[i]+r),fill=(83,153,232))
image.resize((3072,1536), Image.Resampling.LANCZOS).save(sys.argv[2])
