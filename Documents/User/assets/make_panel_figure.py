"""Rebuild a labelled panel figure of the manual on a new base render.

usage: python make_panel_figure.py OLD_FIG.png NEW_BASE.png OUT.png [x0,y0,x1,y1 ...]

The new render (a plain Fusion render of the panel on white) is matched into the old figure by
multi-scale template matching (one scale, one offset). Inside the panel outline the figure takes the
new render; outside it, and wherever the old figure has its blue callout strokes (boxes, leaders,
balloons), the old figure is kept, so the callout text and lines are unchanged. The output has the
old figure's pixel size, so it drops into the manual in place of the old image.
First used for Figure 3-3 (Panel A2, A/P legend ENAB), 2026-12-28. Needs opencv-python and numpy."""
import sys, cv2, numpy as np
old=cv2.imread(sys.argv[1],cv2.IMREAD_UNCHANGED); base=cv2.imread(sys.argv[2],cv2.IMREAD_UNCHANGED)
o3=old[:,:,:3]; b3=base[:,:,:3]
og=cv2.cvtColor(o3,cv2.COLOR_BGR2GRAY); bg=cv2.cvtColor(b3,cv2.COLOR_BGR2GRAY)
# 1. align: multi-scale template match of base regions into the old figure, then least-squares scale + offset
H,W=bg.shape; pts=[]
for fx,fy in [(.3,.2),(.5,.3),(.7,.25),(.25,.7),(.5,.75),(.75,.75),(.85,.45)]:
    x0,y0=int(W*fx-120),int(H*fy-120)
    if x0<0 or y0<0 or x0+240>W or y0+240>H: continue
    t=bg[y0:y0+240,x0:x0+240]; best=None
    for s in np.arange(0.5,2.5,0.005):
        ts=cv2.resize(t,None,fx=s,fy=s,interpolation=cv2.INTER_AREA)
        if ts.shape[0]>og.shape[0] or ts.shape[1]>og.shape[1]: break
        r=cv2.matchTemplate(og,ts,cv2.TM_CCOEFF_NORMED); _,mx,_,loc=cv2.minMaxLoc(r)
        if best is None or mx>best[0]: best=(mx,s,loc)
    if best[0]>0.7: pts.append((best[1],x0,y0,best[2][0],best[2][1]))
s=float(np.median([p[0] for p in pts]))
tx=float(np.median([p[3]-s*p[1] for p in pts])); ty=float(np.median([p[4]-s*p[2] for p in pts]))
print('matches',len(pts),'scale',round(s,4),'offset',round(tx,1),round(ty,1))
w=cv2.warpAffine(b3,np.float32([[s,0,tx],[0,s,ty]]),(old.shape[1],old.shape[0]),flags=cv2.INTER_AREA,borderValue=(255,255,255))
cover=cv2.warpAffine(np.full(bg.shape,255,np.uint8),np.float32([[s,0,tx],[0,s,ty]]),(old.shape[1],old.shape[0]))
# 2. panel area: the gray panel of the base (its largest non-white blob), mapped into the figure
nb=(bg<235).astype(np.uint8)
n,lab,st,_=cv2.connectedComponentsWithStats(nb)
k=1+int(np.argmax(st[1:,cv2.CC_STAT_AREA])); bx,by,bw,bh=st[k][:4]
pm=np.zeros(bg.shape,np.uint8); pm[by:by+bh,bx:bx+bw]=255
pm=cv2.erode(pm,np.ones((3,3),np.uint8))
panel=cv2.warpAffine(pm,np.float32([[s,0,tx],[0,s,ty]]),(old.shape[1],old.shape[0]))>127
print('base panel',bx,by,bw,bh)
# 3. callout layer: blue strokes (soft mask from blueness) anywhere
o=o3.astype(np.float32); blu=np.clip(((o[:,:,0]-np.maximum(o[:,:,1],o[:,:,2]))-20)/50,0,1)
blu=cv2.dilate(blu,np.ones((2,2),np.uint8))
out=o3.astype(np.float32).copy()
inside=panel&(cover>0)
out[inside]=w[inside]
a=blu[...,None]; out=out*(1-a)+o*a   # blue callouts back on top
# optional KEEP boxes (x0,y0,x1,y1 in figure pixels): black callout text of the old figure that overlaps the panel
# is laid over the new render there (Figure 3-11: the A of "Auxiliary" at the panel's right edge)
for box in sys.argv[4:]:
    x0,y0,x1,y1=[int(v) for v in box.split(',')]
    # black text on the old panel gray: coverage a = 1 - old/background, then the same coverage over the new render
    g=og[y0:y1,x0:x1].astype(np.float32); bgv=float(np.percentile(g,90))
    cov=np.clip(1-g/bgv,0,1)[...,None]
    out[y0:y1,x0:x1]=out[y0:y1,x0:x1]*(1-cov)
    print('text kept from the old figure in',box)
out=np.clip(out,0,255).astype(np.uint8)
if old.shape[2]==4: out=np.dstack([out,old[:,:,3]])
cv2.imwrite(sys.argv[3],out)
