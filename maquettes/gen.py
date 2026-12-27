import math
W,K,Y,O,R,G,C,GR,DG,B="#FFFFFF","#000000","#FFFF00","#FF5500","#FF0000","#00AA00","#00FFFF","#AAAAAA","#555555","#0055FF"
def t(x,y,s,size,c,w=700,a="middle"):
    return f'<text x="{x}" y="{y}" font-family="Helvetica Neue,Arial" font-size="{size}" font-weight="{w}" fill="{c}" text-anchor="{a}">{s}</text>'
def pt(r,a): a=math.radians(a-90); return 120+r*math.cos(a),120+r*math.sin(a)
def arc(a0,a1,c,r=112,w=12):
    (x0,y0),(x1,y1)=pt(r,a0),pt(r,a1)
    return f'<path d="M{x0:.1f} {y0:.1f}A{r} {r} 0 {int(a1-a0>180)} 1 {x1:.1f} {y1:.1f}" fill="none" stroke="{c}" stroke-width="{w}"/>'
def slope(bg,fg,sub):
    s=f'<rect width="240" height="240" fill="{bg}"/>'
    s+=t(120,34,"PENTE",14,sub)+t(112,98,"9",74,fg)+t(146,96,"%",30,fg,700,"start")
    hs=[10,12,15,14,19,24,27,30,36,44,50,54,60,66]
    cols=[G,G,G,G,Y,Y,Y,Y,O,O,O,R,O,O]
    for i,(h,c) in enumerate(zip(hs,cols)):
        s+=f'<rect x="{29+i*13}" y="{180-h}" width="12" height="{h}" fill="{c}"/>'
    s+=f'<path d="M205 110l-6 -9h12z" fill="{fg}"/><rect x="24" y="180" width="192" height="2" fill="{fg}"/>'
    s+=t(82,204,"+312 m",19,fg)+t(160,204,"842 m",19,sub)+t(120,224,"D+ · ALT",11,sub)
    return s
def back():
    s=f'<rect width="240" height="240" fill="{K}"/>'
    s+=arc(0,359.9,DG)+arc(0,118,C)+arc(150,154,Y,112,22)
    x,y=pt(112,118); s+=f'<circle cx="{x:.0f}" cy="{y:.0f}" r="9" fill="{W}"/>'
    s+=t(120,58,"DEMI-TOUR DANS",13,GR)+t(120,130,"18:42",66,W)
    s+=t(120,158,"3,6 km parcourus",15,C)+f'<rect x="60" y="171" width="120" height="2" fill="{DG}"/>'
    s+=t(120,193,"nuit à 17:04",17,Y)
    return s
def alert():
    s=f'<rect width="240" height="240" fill="{Y}"/>'
    s+=f'<path d="M150 112V82a30 30 0 0 0-60 0v24" fill="none" stroke="{K}" stroke-width="18"/><path d="M62 100h56l-28 36z" fill="{K}"/>'
    s+=t(120,174,"DEMI-TOUR",33,K,900)+t(120,200,"retour ≈ 41 min",17,K)
    return s
screens=[("Pente · plein soleil",slope(W,K,DG)),("Pente · fond noir",slope(K,W,GR)),("Demi-tour · en route",back()),("Demi-tour · alerte",alert())]
out='<svg xmlns="http://www.w3.org/2000/svg" width="1080" height="1080" viewBox="0 0 540 540"><rect width="540" height="540" fill="#DDDDDD"/>'
for i,(name,body) in enumerate(screens):
    x,y=20+(i%2)*260,10+(i//2)*265
    out+=f'<clipPath id="c{i}"><circle cx="120" cy="120" r="120"/></clipPath><g transform="translate({x},{y})"><g clip-path="url(#c{i})">{body}</g>'+t(120,257,name,13,K,500)+'</g>'
open("maquettes.svg","w").write(out+"</svg>")
