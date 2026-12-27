import math
exec(open("gen.py").read().split("def slope")[0])
L="#0055AA"; DC="#0000AA"
def rect(x,y,w,h,c,rx=0): return f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{rx}" fill="{c}"/>'
def circ(x,y,r,c): return f'<circle cx="{x}" cy="{y}" r="{r}" fill="{c}"/>'
def btn(a,c): return arc(a-9,a+9,c,116,7)   # repère de bouton
def sheet(path,screens):
    out='<svg xmlns="http://www.w3.org/2000/svg" width="1080" height="1080" viewBox="0 0 540 540">'+rect(0,0,540,540,"#DDDDDD")
    for i,(name,body) in enumerate(screens):
        x,y=20+(i%2)*260,10+(i//2)*265
        out+=f'<clipPath id="c{i}"><circle cx="120" cy="120" r="120"/></clipPath><g transform="translate({x},{y})"><g clip-path="url(#c{i})">{body}</g>'+t(120,257,name,13,K,500)+'</g>'
    open(path,"w").write(out+"</svg>")
# PADEL
def court():
    s=rect(0,0,240,240,L)+rect(120,62,80,57,Y)                    # carré visé
    for a in [(38,60,164,3),(38,177,164,3),(38,62,3,116),(199,62,3,116),(119,62,2,116)]: s+=rect(*a,W)
    s+=rect(0,117,240,6,W)
    s+=t(120,52,"30",50,W,900)+t(120,226,"40",50,Y,900)
    s+=circ(80,154,13,Y)+circ(80,154,5,K)+circ(160,88,6,K)
    s+=t(216,108,"3",26,W)+t(216,149,"4",26,Y)+t(24,108,"0",26,W)+t(24,149,"1",26,Y)
    s+=t(216,88,"JEUX",9,W)+t(24,88,"SETS",9,W)
    return s+btn(60,W)+btn(120,Y)
def golden():
    s=rect(0,0,240,240,Y)+t(120,52,"40 - 40",30,K,900)+circ(120,110,36,K)
    s+=f'<path d="M97 87q30 23 0 46M143 87q-30 23 0 46" fill="none" stroke="{Y}" stroke-width="5"/>'+t(120,184,"PUNTO",30,K,900)+t(120,213,"DE ORO",30,K,900)
    return s
def swap():
    s=rect(0,0,240,240,K)+t(120,52,"CHANGEZ",28,C,900)+t(120,80,"DE CÔTÉ",28,C,900)
    s+=f'<path d="M84 102l-24 30h15v34h18v-34h15z" fill="{W}"/><path d="M156 166l-24-30h15v-34h18v34h15z" fill="{Y}"/>'
    s+=t(120,207,"5 - 4",28,W)
    return s
def end():
    s=rect(0,0,240,240,W)+t(120,38,"VICTOIRE",24,K,900)
    for i,(a,b) in enumerate([(6,4),(3,6),(7,5)]):
        x=62+i*58
        s+=rect(x-24,52,48,74,DG if a<b else K,6)+t(x,86,a,32,Y if a>b else W,900)+t(x,117,b,24,W)
    s+=t(120,152,"1 h 24",24,K)
    for i,h in enumerate([8,12,18,15,22,26,20,28,24,30,27,19]):
        s+=rect(54+i*11,194-h,9,h,R if h>25 else O if h>18 else G)
    return s+t(120,213,"142 bpm moy.",14,DG)
sheet("padel.svg",[("Le terrain : qui sert, d'où, vers où",court()),("Point décisif",golden()),("Jeux impairs",swap()),("Fin de match",end())])
# BLOC
def picker():
    s=rect(0,0,240,240,K)
    cols=[G,G,C,B,Y,O,R]
    for i,c in enumerate(cols):
        a=-48+i*14; s+=arc(a,a+12,c,108,24 if i==3 else 10)
    s+=t(120,72,"COTATION",12,GR)+t(120,149,"6A",76,W,900)+t(120,178,"bloc n° 8",16,C)+t(120,210,"▲ ▼ puis OK",13,GR)
    return s+btn(240,GR)+btn(300,GR)+btn(60,W)
def result():
    s=rect(0,0,240,120,G)+rect(0,120,240,120,DG)
    s+=f'<path d="M95 58l18 18 34-36" fill="none" stroke="{K}" stroke-width="13"/>'+t(120,108,"ENCHAÎNÉ",22,K,900)
    s+=t(120,149,"ÉCHEC",22,W,900)+f'<path d="M103 166l34 34M137 166l-34 34" stroke="{W}" stroke-width="11"/>'
    return s+btn(60,K)+btn(120,W)
def rest():
    s=rect(0,0,240,240,W)+arc(0,359.9,GR,111,16)+arc(0,235,B,111,16)
    s+=t(120,67,"REPOS",16,DG)+t(120,135,"1:54",66,K,900)+t(120,165,"sur 3:00",15,DG)
    s+=circ(92,192,9,R)+t(143,198,"151 bpm",17,K)
    return s
def pyramid():
    s=rect(0,0,240,240,K)+t(120,34,"SÉANCE",14,GR)
    for i,(g,n,f,c) in enumerate([("6B",0,2,O),("6A+",1,1,Y),("6A",3,1,B),("5C",4,0,C),("5B",5,0,G)]):
        y=50+i*27; w=(n+f)*22; x=136-w/2
        s+=t(44,y+17,g,15,W)
        for k in range(n+f):
            s+=rect(x+k*22,y,20,22,c) if k<n else f'<rect x="{x+k*22+1.5}" y="{y+1.5}" width="17" height="19" fill="none" stroke="{c}" stroke-width="3"/>'
    return s+t(120,206,"13 blocs",22,W,900)+t(120,224,"max 6A+",13,Y)
sheet("bloc.svg",[("Choisir la cotation",picker()),("Réussi ou non, un bouton",result()),("Repos entre deux essais",rest()),("La pyramide de la séance",pyramid())])
