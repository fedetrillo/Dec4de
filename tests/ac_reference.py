# Independent small-signal AC reference built straight from the extracted LiveSPICE netlist.
import ast, numpy as np, math
lines=[l.split(' ',2) for l in open(__import__('os').path.join(__import__('os').path.dirname(__file__),'decade_netlist.txt'))]
el=[]
for t,name,rest in lines:
    i=rest.index('}')+1; pins=ast.literal_eval(rest[:i]); attrs=ast.literal_eval(rest[i:].strip()); el.append((t,name,pins,attrs))
def val(s):
    s=s.replace('Ω','').replace('F','').strip(); mult={'p':1e-12,'n':1e-9,'μ':1e-6,'m':1e-3,'k':1e3,'M':1e6}
    num,_,u=s.partition(' '); return float(num)*mult.get(u[:1],1) if u else float(num)
def wipe(x,log):
    x=min(max(x,1e-3),1-1e-3); return (math.exp(2*x)-1)/(math.exp(2)-1) if log else x
def gain(f,pre=.5,low=.5,mid=.5,high=.5,post=.5,sat=False):
    s=2j*math.pi*f; comps=[]  # (a,b,Y)
    vsrc=[]; opamps=[]
    for t,n,p,a in el:
        if t=='Resistor': comps.append((p['A'],p['K'],1/val(a['Resistance'])))
        elif t=='Capacitor': comps.append((p['A'],p['K'],s*val(a['Capacitance'])))
        elif t=='Potentiometer':
            R=val(a['Resistance']); kn={'PRE':pre,'L':low,'M':mid,'H':high,'POST':post}[n]
            P=wipe(kn,a['Sweep']=='Logarithmic'); comps.append((p['K'],p['W'],1/max(R*P,1e-3))); comps.append((p['A'],p['W'],1/max(R*(1-P),1e-3)))
        elif t in('IdealOpAmp','OpAmp'): opamps.append((p['+'],p['-'],p['O']))
        elif t=='DelayBuffer': opamps.append((p['A'],p['K'],p['K']))  # follower
        elif t=='Input': vsrc.append(p['A'])
        elif t=='BipolarJunctionTransistor': comps.append((p['C'],p['E'],1/5 if sat else 1e-7))
    # supply/bias rails = AC ground; switch ignored (only drives Q1)
    norm=lambda n: '0' if (n=='0' or n.startswith('VCC')) else n
    nodes=sorted({norm(x) for c in comps for x in c[:2]}|{norm(x) for o in opamps for x in o}|{norm(v) for v in vsrc}-{'0'})
    nodes=[n for n in nodes if n!='0']; idx={n:i for i,n in enumerate(nodes)}
    N=len(nodes); K=N+len(vsrc)+len(opamps); A=np.zeros((K,K),complex); b=np.zeros(K,complex)
    for a_,b_,Y in comps:
        a_,b_=norm(a_),norm(b_)
        for x,y,sg in((a_,a_,1),(b_,b_,1),(a_,b_,-1),(b_,a_,-1)):
            if x!='0' and y!='0': A[idx[x],idx[y]]+=sg*Y
    k=N
    for v in vsrc: A[idx[v],k]+=1; A[k,idx[v]]=1; b[k]=1; k+=1
    for pl,mi,o in opamps:
        A[idx[norm(o)],k]+=1   # output current unknown
        if norm(pl)!='0': A[k,idx[norm(pl)]]+=1
        if norm(mi)!='0': A[k,idx[norm(mi)]]-=1
        k+=1
    A+=np.eye(K)*1e-12
    x=np.linalg.solve(A,b); out=[p['W'] for t,n,p,a in el if n=='POST'][0]
    return 20*math.log10(abs(x[idx[out]]))
cases=[("default NOR",{}),("default SAT",{'sat':True}),("pre=1 NOR",{'pre':1}),("pre=0.2 NOR",{'pre':.2}),("low=1",{'low':1}),("mid=0",{'mid':0}),("high=1",{'high':1}),("post=1",{'post':1})]
for n,kw in cases: print(f"{n:12s}"+''.join(f" {gain(f,**kw):8.2f}" for f in (100,400,1000,3000)))
