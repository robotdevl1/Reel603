#!/usr/bin/env python3
"""Reel603's Android launcher icon: our own pixel art (64 x 64 pixels) of a
bass leaping from the water, a fishing line from its mouth, splashes below,
on a lake-blue background with wave bands. Writes the adaptive icon's two
vector drawables, one square per pixel, so the icon is sharp at every size.

    tools/dev/make_icon.py                  # writes src/reel/android/res/drawable/ic_{background,fish}.xml
    tools/dev/make_icon.py --preview F.ppm  # also the icon as a launcher shows it (104 x 104, one unit a pixel)

The picture (64 px) sits at 20..84 of a 104-unit viewport (108 dp), inside
the adaptive icon's 66 dp safe circle, so no launcher mask clips it. The
background fills the whole 108 dp. Our code (MIT).
"""
import math, os, sys
N=64
V=104; OFF=20            # viewport units; the picture's offset in it

def hx(s): s=s.lstrip('#'); return [int(s[i:i+2],16) for i in (0,2,4)]
def mix(a,b,t): return [round(a[i]+(b[i]-a[i])*t) for i in range(3)]

BACK=hx('#2F4A22'); SIDE=hx('#6E9440'); BELLY=hx('#E6DFB0'); STRIPE=hx('#25361A')
EDGE=hx('#141C0C'); FIN=hx('#4F6E2E'); WHITE=hx('#F4F8FA'); SPLASH=hx('#BFE3F2')
LINE=hx('#E8E8E0'); LURE=hx('#E0402C')

def fish():
    img=[[None]*N for _ in range(N)]
    cx,cy=33.0,30.0; L=25.5              # centre, half length (pixels)
    ang=math.radians(28)                 # head up and to the right
    ca,sa=math.cos(ang),math.sin(ang)
    def local(x,y):
        dx,dy=x+.5-cx,y+.5-cy
        return (dx*ca-dy*sa)/L, (dx*sa+dy*ca)/L   # u: tail -1 .. head +1; v: down +
    def body_h(u):
        if abs(u)>=1: return 0
        return 0.34*math.sqrt(1-u*u)*(1-0.25*u*u*u)*(0.8+0.2*(1-abs(u)))
    def inside(u,v):
        if -1<u<1 and abs(v)<body_h(u)*(1.0 if v<0 else 0.95):
            # the big mouth: a notch at the head, a little below the middle
            if u>0.84 and -0.02<v<0.07+(u-0.84)*0.4: return 'mouth'
            return 'body'
        # the tail: a fan from the narrow end of the body
        if -1.38<u<=-0.86:
            t=(-0.86-u)/0.52
            w=0.07+0.30*t
            # forked: a V cut into the end
            if abs(v)<w and not (u<-1.2 and abs(v)<(-1.2-u)*1.6): return 'tail'
        # the dorsal fin on the back, the belly fins below
        if 0.0<u<0.55 and -body_h(u)-0.13*math.sin(math.pi*u/0.55)<v<0: return 'fin'
        if -0.55<u<-0.15 and -body_h(u)-0.09*math.sin(math.pi*(u+0.55)/0.4)<v<0: return 'fin'
        if -0.5<u<-0.18 and 0<v<body_h(u)+0.08*math.sin(math.pi*(u+0.5)/0.32): return 'fin'
        return None
    part=[[inside(*local(x,y)) for x in range(N)] for y in range(N)]
    for y in range(N):
        for x in range(N):
            p=part[y][x]
            if p is None: continue
            u,v=local(x,y)
            if p in ('tail','fin'): c=FIN
            elif p=='mouth': c=hx('#5A1E14')
            else:
                h=body_h(u) or 1e-6; t=(v/h+1)/2          # 0 back .. 1 belly
                c=mix(BACK,SIDE,min(1,t/0.45)) if t<0.45 else mix(SIDE,BELLY,min(1,(t-0.45)/0.3))
                # the dark blotchy stripe along the side
                if abs(v-0.02)<0.045 and -0.85<u<0.75 and (int((u+1)*9)%3)!=2: c=STRIPE
                # the gill cover's line
                if abs(u-0.6)<0.035 and v>-0.6*h: c=mix(c,EDGE,0.6)
            img[y][x]=c
    # a dark outline round everything
    out=[r[:] for r in img]
    for y in range(N):
        for x in range(N):
            if img[y][x] is None and any(0<=x+i<N and 0<=y+j<N and img[y+j][x+i] is not None
                                         for i,j in ((1,0),(-1,0),(0,1),(0,-1))):
                out[y][x]=EDGE
    img=out
    # the eye
    ex,ey=cx+L*0.74*ca+L*(-0.1)*sa, cy-L*0.74*sa+L*(-0.1)*ca
    for y in range(N):
        for x in range(N):
            d=math.hypot(x+.5-ex,y+.5-ey)
            if d<2.6: img[y][x]=hx('#E8C040') if d>1.3 else EDGE
    # the line from the mouth up to the top right, with a red lure in the mouth
    mx,my=cx+L*0.97*ca+L*0.04*sa, cy-L*0.97*sa+L*0.04*ca
    for i in range(200):
        t=i/199; x=mx+(62-mx)*t; y=my+(1-my)*t-4*math.sin(math.pi*t)
        xi,yi=int(x),int(y)
        if 0<=xi<N and 0<=yi<N and part[yi][xi] is None: img[yi][xi]=LINE
    for j in (-1,0,1):
        for i in (-1,0,1):
            xi,yi=int(mx)+i,int(my)+j
            if abs(i)+abs(j)<2: img[yi][xi]=LURE
    # splashes below: drops and a crown of water
    for x0,y0,r in ((12,56,2.2),(20,59,1.6),(44,58,2.0),(51,54,1.4),(8,49,1.3),(30,60,1.2),(56,60,1.0)):
        for y in range(N):
            for x in range(N):
                if math.hypot(x+.5-x0,y+.5-y0)<r: img[y][x]=SPLASH if (x+y)%3 else WHITE
    return img

def water():
    """The background: lake blue, lighter towards the top, wave bands in the lower half."""
    out=[]
    for y in range(V):
        row=[]
        for x in range(V):
            t=y/(V-1)
            c=mix(hx('#3A87B8'),hx('#0D2F52'),t)
            w=y+3*math.sin(x*0.19+y*0.05)
            if y>V*0.55 and int(w)%9 in (0,1): c=mix(c,hx('#6FB6DA'),0.35)
            d=min(1,math.hypot(x+.5-V/2,y+.5-V*0.35)/(V*0.75))
            c=[round(v*(1-0.3*round(d*4)/4)) for v in c]
            row.append(c)
        out.append(row)
    return out

def vector(px,ox,comment):
    """A vector drawable: one path per colour, a rectangle per run of pixels."""
    runs={}
    for y,row in enumerate(px):
        x=0
        while x<len(row):
            c=row[x]
            if c is None: x+=1; continue
            x0=x
            while x<len(row) and row[x]==c: x+=1
            runs.setdefault('#%02X%02X%02X'%tuple(c),[]).append('M%d,%dh%dv1h-%dz'%(x0+ox,y+ox,x-x0,x-x0))
    out=['<?xml version="1.0" encoding="utf-8"?>','<!-- %s (made by tools/dev/make_icon.py: edit that, not this) -->'%comment,
         '<vector xmlns:android="http://schemas.android.com/apk/res/android"',
         '    android:width="108dp" android:height="108dp" android:viewportWidth="%d" android:viewportHeight="%d">'%(V,V)]
    for col in sorted(runs):
        out.append('    <path android:fillColor="%s" android:pathData="%s" />'%(col,''.join(runs[col])))
    out.append('</vector>')
    return '\n'.join(out)+'\n'

def main():
    root=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..')
    res=os.path.join(root,'src','reel','android','res','drawable')
    os.makedirs(res,exist_ok=True)
    fg,bg=fish(),water()
    open(os.path.join(res,'ic_fish.xml'),'w').write(vector(fg,OFF,'our own icon: a leaping bass'))
    open(os.path.join(res,'ic_background.xml'),'w').write(vector(bg,0,'the icon background: lake water'))
    if '--preview' in sys.argv:
        pic=[r[:] for r in bg]
        for y in range(N):
            for x in range(N):
                if fg[y][x] is not None: pic[y+OFF][x+OFF]=fg[y][x]
        with open(sys.argv[sys.argv.index('--preview')+1],'wb') as f:
            f.write(b'P6 %d %d 255\n'%(V,V)); f.write(bytes(v for row in pic for p in row for v in p))

if __name__=='__main__':
    main()
