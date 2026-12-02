import sys, math, xml.etree.ElementTree as ET
f=sys.argv[1]; root=ET.parse(f).getroot()
def C(r): return [1,0,-1,0][r%4]
def S(r): return [0,1,0,-1][r%4]
LAY={'Resistor':{'A':(0,20),'K':(0,-20)},'Capacitor':{'A':(0,20),'K':(0,-20)},'Input':{'A':(0,20),'K':(0,-20)},
 'Speaker':{'A':(0,20),'K':(0,-20)},'DelayBuffer':{'A':(0,20),'K':(0,-20)},'Diode':{'A':(0,20),'K':(0,-20)},
 'Potentiometer':{'A':(-10,20),'K':(-10,-20),'W':(10,0)},
 'IdealOpAmp':{'+':(-20,-10),'-':(-20,10),'O':(20,0)},
 'OpAmp':{'+':(-20,-10),'-':(-20,10),'O':(20,0),'Vee':(0,-20),'Vcc':(0,20)},
 'Ground':{'G':(0,0)},'Rail':{'T':(0,0)},'SPDT':{'COM':(0,-20),'T0':(-10,20),'T1':(10,20)}}
parts=[];wires=[]
for el in root:
    t=el.get('Type').split(',')[0].split('.')[-1]
    if t=='Wire':
        a=tuple(map(int,el.get('A').split(',')));b=tuple(map(int,el.get('B').split(',')));wires.append((a,b));continue
    comp=el[0];ct=comp.get('_Type').split(',')[0].split('.')[-1]
    px,py=map(int,el.get('Position').split(','));r=int(el.get('Rotation'));fl=el.get('Flip')=='true'
    lay=LAY.get(ct)
    if ct=='BipolarJunctionTransistor':
        lay={'B':(-20,0),'C':(10,20),'E':(10,-20)} if comp.get('Type')=='NPN' else {'B':(-20,0),'E':(10,20),'C':(10,-20)}
    pins={}
    for k,(x,y) in lay.items():
        y= y if fl else -y
        pins[k]=(x*C(r)+y*S(r)+px, y*C(r)-x*S(r)+py)
    attrs={k:v for k,v in comp.attrib.items() if k not in('_Type','Description')}
    parts.append((ct,attrs,pins))
# union find over points
P={}
def find(p):
    P.setdefault(p,p)
    while P[p]!=p: P[p]=P[P[p]]; p=P[p]
    return p
def uni(a,b): P[find(a)]=find(b)
pts=set(p for _,_,pins in parts for p in pins.values())|set(p for w in wires for p in w)
def on(p,w):
    (ax,ay),(bx,by)=w
    return (ax==bx==p[0] and min(ay,by)<=p[1]<=max(ay,by)) or (ay==by==p[1] and min(ax,bx)<=p[0]<=max(ax,bx))
for w in wires:
    uni(w[0],w[1])
    for p in pts:
        if on(p,w): uni(p,w[0])
for ct,a,pins in parts:
    if ct=='Ground': uni(pins['G'],('GND',))
    if ct=='Rail': uni(pins['T'],('RAIL',a['Voltage']))
names={};
def nn(p):
    r=find(p)
    if r not in names: names[r]='GND' if find(('GND',)) == r else ('V'+a2 if False else None)
    return r
lab={}
for k in [('GND',)]+[('RAIL',v) for v in set(a['Voltage'] for ct,a,_ in parts if ct=='Rail')]:
    find(k); lab[find(k)]='0' if k==('GND',) else 'VCC_'+k[1].replace(' ','')
cnt=[1]
def N(p):
    r=find(p)
    if r not in lab: lab[r]='n%d'%cnt[0]; cnt[0]+=1
    return lab[r]
for ct,a,pins in parts:
    if ct in('Ground','Rail'): continue
    print(ct, a.get('Name'), {k:N(v) for k,v in pins.items()}, {k:v for k,v in a.items() if k!='Name'})
