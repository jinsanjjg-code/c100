import struct,random,re
PC={'C':0,'D':2,'E':4,'F':5,'G':7,'A':9,'B':11}
def pc(n): return (PC[n[0]]+n[1:].count('#')-n[1:].count('b'))%12
def note(s):
    m=re.match(r'([A-G][#b]*)(-?\d)',s);n=m[1]
    return (int(m[2])+1)*12+PC[n[0]]+n.count('#')-n.count('b')
Q={'':(0,4,7),'m':(0,3,7),'7':(0,4,7,10),'m7':(0,3,7,10),'M7':(0,4,7,11),'sus4':(0,5,7),'sus2':(0,2,7),'dim':(0,3,6),'5':(0,7,12),'add9':(0,4,7,14),'m9':(0,3,7,14),'aug':(0,4,8)}
def chord(s):
    b=None
    if '/' in s:s,b=s.split('/')
    m=re.match(r'([A-G][#b]?)(.*)',s)
    r=pc(m[1]);return r,[(r+i)%12 for i in Q[m[2]]],pc(b) if b else r
def near(p,c): # pitch of class p nearest to c
    return c+((p-c+6)%12)-6
class Song:
    def __init__(s,title,bpm,meter,seed):
        s.title,s.bpm,s.meter=title,bpm,meter
        s.bl=meter[0]*4/meter[1];s.t=0.0;s.ev={};s.inst={};s.rng=random.Random(seed);s.tempo=[(0,bpm)];s.marks=[];s.expr={};s.bend={}
    def part(s,name,prog,vol,pan=64,rev=60,drum=False):
        ch=9 if drum else [c for c in range(16) if c!=9][len([1 for v in s.inst.values() if v[0]!=9])]
        s.inst[name]=(ch,prog,vol,pan,rev);s.ev[name]=[]
    def add(s,part,t,d,p,v,jit=True):
        j=s.rng.uniform(-.008,.012) if jit else 0
        v=max(1,min(127,int(v+s.rng.randint(-4,4))))
        s.ev[part].append((max(0,t+j),max(.05,d),p,v))
    # ---- melody: "D5:1 E5:.5 r:.5 | ..." one bar per | segment
    def mel(s,part,t0,text,v=90,oct=0,leg=.95,harm=None,chords=None):
        bars=[b for b in text.split('|') if b.strip()]
        for i,b in enumerate(bars):
            t=t0+i*s.bl;tot=0
            for tok in b.split():
                n,d=tok.split(':');d=float(d)
                if n!='r':
                    p=note(n)+12*oct
                    acc=6 if tot==0 else 0
                    arc=8*(1-abs((i%4+tot/s.bl)/4-.6)*1.6)
                    s.add(part,t+tot,d*leg,p,v+acc+arc)
                    if harm and chords: 
                        ch=chords[i].split()
                        _,tones,_=chord(ch[min(len(ch)-1,int(tot/s.bl*len(ch)))])
                        q=p-3
                        while q%12 not in tones or p-q<3:q-=1
                        s.add(harm,t+tot,d*leg,q,v-14+arc)
                tot+=d
            assert abs(tot-s.bl)<1e-6,(s.title,part,i,b,tot)
        return len(bars)
    def spans(s,t0,chords):
        for i,bar in enumerate(chords):
            cs=bar.split();d=s.bl/len(cs)
            for j,c in enumerate(cs):yield i,t0+i*s.bl+j*d,d,chord(c)
    def pad(s,part,t0,chords,v=60,center=60,n=3):
        prev=None
        for i,t,d,(r,tones,b) in s.spans(t0,chords):
            use=tones[:n] if len(tones)>n else tones
            voic=sorted(near(p,prev[k] if prev and k<len(prev) else center) for k,p in enumerate(use))
            if sum(voic)/len(voic)>center+5:voic[-1]-=12
            if sum(voic)/len(voic)<center-5:voic[0]+=12
            voic=sorted(set(voic));prev=voic
            for p in voic:s.add(part,t,d*.98,p,v,False)
    def bass(s,part,t0,chords,pat,v=85,low=36):
        # pat: list of (beat, dur, degree) ; degree 'R','5','8','3'
        for i,t,d,(r,tones,b) in s.spans(t0,chords):
            base=low+((b-low)%12)
            for off,du,deg in pat:
                if off>=d-1e-6:continue
                p={'R':base,'8':base+12,'5':base+((r+7-base)%12),'3':base+((tones[1]-base)%12)}[deg]
                s.add(part,t+off,min(du,d-off)*.92,p,v+(8 if off==0 else -4))
    def arp(s,part,t0,chords,order,step,v=65,low=55,gate=.9):
        k=0
        for i,t,d,(r,tones,b) in s.spans(t0,chords):
            base=low+((r-low)%12)
            lad=sorted(base+((p-r)%12)+12*o for o in range(3) for p in tones[:3])
            for j in range(int(round(d/step))):
                s.add(part,t+j*step,step*gate,lad[order[j%len(order)]],v+(9 if j==0 else 0))
    def stabs(s,part,t0,chords,hits,v=80,center=62):
        for i,t,d,(r,tones,b) in s.spans(t0,chords):
            for off,du in hits:
                if off>=d-1e-6:continue
                for p in tones[:3]:s.add(part,t+off,du,near(p,center),v)
    def drums(s,part,t0,nbars,pat,v=80,fill=None):
        for i in range(nbars):
            p=fill if fill and i==nbars-1 else pat
            for key,hits in p.items():
                for h in hits:
                    off,vv=h if isinstance(h,tuple) else (h,v)
                    s.add(part,t0+i*s.bl+off,.2,key,vv+(6 if off==0 else 0))
    def roll(s,part,t0,dur,p,v0,v1,step=.125):
        n=int(dur/step)
        for j in range(n):s.add(part,t0+j*step,step,p,v0+(v1-v0)*j/n)
    def swell(s,part,t0,dur,a,b,n=16):
        s.expr.setdefault(part,[]).extend((t0+dur*j/n,int(a+(b-a)*j/n)) for j in range(n+1))
    def write(s,path):
        D=480
        def vl(v):
            o=[v&127];v>>=7
            while v:o.insert(0,v&127|128);v>>=7
            return bytes(o)
        def track(evs):
            evs.sort(key=lambda e:(e[0],e[1]));out=b'';last=0
            for t,_,m in evs:out+=vl(t-last)+m;last=t
            return b'MTrk'+struct.pack('>I',len(out)+4)+out+b'\x00\xff\x2f\x00'
        def meta(ty,x):return bytes([255,ty])+vl(len(x))+x
        nn,dd=s.meter
        cond=[(0,0,meta(3,s.title.encode())),(0,0,meta(0x58,bytes([nn,{2:1,4:2,8:3}[dd],24 if dd==4 else 36,8])))]
        cond+=[(int(t*D),2,meta(0x51,int(60e6/b).to_bytes(3,'big'))) for t,b in s.tempo]
        cond+=[(int(s.t*D),3,meta(6,b'loopEnd'))]
        tr=[track(cond)]
        for name,(ch,prog,vol,pan,rev) in s.inst.items():
            if not s.ev[name]:continue
            e=[(0,0,meta(3,name.encode()))]
            e+=[(0,1,bytes([0xb0|ch,c,v])) for c,v in((7,vol),(10,pan),(91,rev),(11,110))]
            e.append((0,2,bytes([0xc0|ch,prog])))
            for t,v in s.expr.get(name,[]):e.append((int(t*D),3,bytes([0xb0|ch,11,v])))
            notes=sorted((int(t*D),int((t+d)*D),p,v) for t,d,p,v in s.ev[name])
            lastof={};fix=[]
            for a,b,p,v in notes:
                if p in lastof:
                    x=fix[lastof[p]]
                    if x[0]>=a-12:continue
                    x[1]=min(x[1],a-1)
                lastof[p]=len(fix);fix.append([a,b,p,v])
            for a,b,p,v in fix:
                assert 0<=p<128
                e+=[(a,5,bytes([0x90|ch,p,v])),(b,4,bytes([0x80|ch,p,0]))]
            if name in s.bend:
                e+=[(0,2,bytes([0xb0|ch,c,v])) for c,v in((101,0),(100,0),(6,2),(38,0),(101,127),(100,127))]
                for t,x in s.bend[name]:
                    n=max(0,min(16383,8192+int(x/2*8191)));e.append((int(t*D),3,bytes([0xe0|ch,n&127,n>>7])))
            tr.append(track(e))
        open(path,'wb').write(b'MThd'+struct.pack('>IHHH',6,1,len(tr),D)+b''.join(tr))

def sag(s,part,t,dur,depth=-1.0,hold=.35,n=24):
    L=s.bend.setdefault(part,[])
    for j in range(n+1):
        x=hold+(1-hold)*j/n;L.append((t+dur*x,depth*(j/n)**1.6))
    L.append((t+dur+.01,0.0))
Song.sag=sag
