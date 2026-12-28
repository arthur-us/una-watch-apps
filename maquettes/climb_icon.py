import base64, math, os, sys, png
B=(0,85,170); O=(255,85,0); W=(255,255,255); Y=(255,255,0); ROCK=(85,85,85)
def seg(x,y,a,b):
    dx,dy=b[0]-a[0],b[1]-a[1]; t=max(0,min(1,((x-a[0])*dx+(y-a[1])*dy)/(dx*dx+dy*dy)))
    return math.hypot(x-a[0]-t*dx,y-a[1]-t*dy)
# 60x60 grid. Profile view: one hand on the wall, one hanging free, one leg on the wall.
WALL=((47,0),(40,60))
HEAD=(23,19,6.5)
LIMBS=[[(27,26),(27,38)],                  # body
       [(27,27),(35,20),(43,13)],          # arm holding on
       [(26,28),(18,34),(15,45)],          # free arm
       [(27,38),(39,39),(41,51)]]          # leg, one bend at the knee
HOLDS=[(44,12,4),(42,51,4)]
def sample(bg,x,y):
    if math.hypot(x-30,y-30)>30: return None
    (ax,ay),(bx,by)=WALL
    col=ROCK if x>ax+(bx-ax)*(y-ay)/(by-ay) else bg
    if any(math.hypot(x-hx,y-hy)<=r for hx,hy,r in HOLDS): col=Y
    hx,hy,r=HEAD
    if math.hypot(x-hx,y-hy)<=r: col=W
    if any(seg(x,y,a,b)<=3 for l in LIMBS for a,b in zip(l,l[1:])): col=W
    return col
def render(bg,n,S=4):
    rows=[]
    for j in range(n):
        row=[]
        for i in range(n):
            hit=[sample(bg,(i+(a+.5)/S)*60/n,(j+(b+.5)/S)*60/n) for a in range(S) for b in range(S)]
            ins=[h for h in hit if h]
            if len(ins)<S*S/2: row+=[0,0,0,0]; continue
            row+=[min((0,85,170,255),key=lambda q:abs(q-sum(h[k] for h in ins)/len(ins))) for k in range(3)]+[255]
        rows.append(row)
    return rows
def data(p): return "data:image/png;base64,"+base64.b64encode(open(p,"rb").read()).decode()
out=sys.argv[1]
svg=['<svg xmlns="http://www.w3.org/2000/svg" width="640" height="640"><rect width="640" height="300" fill="#000"/><rect y="300" width="640" height="340" fill="#fff"/>']
for i,(k,bg) in enumerate((("blue",B),("orange",O))):
    for n in (60,30): png.from_array(render(bg,n),"RGBA;8").save(f"{out}/{k}-{n}.png")
    png.from_array(render(bg,240),"RGBA;8").save(f"{out}/{k}-240.png")
    for y in (30,320):
        x=40+i*320
        svg.append(f'<image x="{x}" y="{y}" width="200" height="200" href="{data(f"{out}/{k}-240.png")}"/><image x="{x+220}" y="{y+85}" width="30" height="30" href="{data(f"{out}/{k}-30.png")}"/>')
    svg.append(f'<text x="{140+i*320}" y="268" fill="#fff" font-family="Helvetica" font-size="26" font-weight="bold" text-anchor="middle">{"B1" if i==0 else "B2"}</text>')
open(f"{out}/sheet.svg","w").write("".join(svg)+"</svg>")
