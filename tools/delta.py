"""The changes between two firmwares. Our own format, nothing borrowed: a list of (copy this much of the old one from here, with these bytes
added to it; then this many new bytes), as four streams, each packed with deflate, which the chip's ROM can unpack."""
import sys,zlib,struct,hashlib
def pieces(o,n,K=8):
    at={}
    for i in range(0,len(o)-K+1): at.setdefault(o[i:i+K],[]).append(i)
    out=[]; i=lit=0; shift=0
    def run(i,j):                      # how far does the new one follow the old one, letting changed bytes (addresses) through?
        s=best=0; end=0; k=0
        while i+k<len(n) and j+k<len(o):
            s+=1 if n[i+k]==o[j+k] else -1; k+=1
            if s>best: best=s; end=k
            elif s<best-24: break
        return best,end
    while i<len(n):
        c=[]
        if 0<=i+shift<len(o): c.append(i+shift)
        c+=at.get(n[i:i+K],[])[:40]
        b=max(((*run(i,j),j) for j in c),default=(0,0,0))
        if b[0]>=12:
            _,ln,j=b; out.append((n[lit:i],j,ln)); i+=ln; lit=i; shift=j-(i-ln)
        else: i+=1
    out.append((n[lit:],0,0)); return out
def vi(x):
    x=x*2 if x>=0 else -x*2-1; b=bytearray()
    while x>127: b.append(x&127|128); x>>=7
    b.append(x); return bytes(b)
def vu(x):
    b=bytearray()
    while x>127: b.append(x&127|128); x>>=7
    b.append(x); return bytes(b)
def make(o,n):
    ctl=bytearray(); ext=bytearray(); where=bytearray(); val=bytearray(); i=exp=0; gap=0
    for lit,j,ln in pieces(o,n):
        ctl+=vi(len(lit))+vi(ln)+vi(j-exp if ln else 0); ext+=lit; i+=len(lit)
        for k in range(ln):
            d=(n[i+k]-o[j+k])&255
            if d: where+=vu(gap); val.append(d); gap=0
            else: gap+=1
        i+=ln; exp=j+ln
    z=lambda b:(lambda c:c.compress(bytes(b))+c.flush())(zlib.compressobj(9,zlib.DEFLATED,-15,9))
    s=[z(x) for x in(ctl,ext,where,val)]
    head=b'LRD1'+struct.pack('<6I',len(o),len(n),*map(len,(ctl,ext,where,val)))+struct.pack('<4I',*map(len,s))+hashlib.sha256(o).digest()+hashlib.sha256(n).digest()
    return head+b''.join(s),[len(x) for x in s]
def apply(o,p):
    v=struct.unpack('<10I',p[4:44]); at=108; S=[]
    assert v[0]==len(o) and hashlib.sha256(o).digest()==p[44:76],'made for another version'
    for l in v[6:]: S.append(zlib.decompress(p[at:at+l],-15)); at+=l
    def rd(b,signed=1):
        i=0
        while i<len(b):
            x=s=0
            while 1:
                c=b[i]; i+=1; x|=(c&127)<<s; s+=7
                if c<128: break
            yield x if not signed else x//2 if x%2==0 else -(x+1)//2
    c=rd(S[0]); w=rd(S[2],0); out=bytearray(); e=exp=q=0; g=next(w,None)
    while len(out)<v[1]:
        l,ln,dj=next(c),next(c),next(c); out+=S[1][e:e+l]; e+=l; j=exp+dj
        if ln:
            for k in range(ln):
                d=0
                if g==0: d=S[3][q]; q+=1; g=next(w,None)
                elif g is not None: g-=1
                out.append((o[j+k]+d)&255)
            exp=j+ln
    assert hashlib.sha256(out).digest()==p[76:108]; return bytes(out)
if __name__=='__main__':
    import time
    for a,b in(('a58.bin','a59.bin'),('a55.bin','a58.bin')):
        o,n=open(a,'rb').read(),open(b,'rb').read(); t=time.time(); p,s=make(o,n); assert apply(o,p)==n
        print(a,b,'whole',len(n),'changes',len(p),s,'rebuilt exactly, %.0f s'%(time.time()-t),flush=True); open(b[:-4]+'.lrd','wb').write(p)
