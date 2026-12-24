# SPDX-License-Identifier: AGPL-3.0-or-later
# Builds docs/LoRat-design-brief.pdf:  pip install reportlab && python docs/brief/make.py
import hmac,hashlib,random
from pathlib import Path
from reportlab.pdfgen import canvas
from reportlab.lib.colors import HexColor as C
from reportlab.platypus import Paragraph
from reportlab.lib.styles import ParagraphStyle
W,H=595,842; M=44; CW=W-2*M
INK,MUT,LINE,PALE=C('#1d2733'),C('#5a6673'),C('#d5dbe1'),C('#f4f6f8')
GO,BAD,GOL,BADL=C('#0f6e56'),C('#c2481f'),C('#dff3ec'),C('#fbe9e2')
KEY=b'lorat-example-key'; SLOT=1000
def mac(k,m,t): return b''.join(hmac.new(k,f'{m}|{t}|{n}'.encode(),hashlib.sha256).digest() for n in(0,1))
def pat(k,m,t): return [b%128 for b in mac(k,m,t)]
A=pat(KEY,'on',SLOT)
match=lambda p:sum(x==y for x,y in zip(p,A))
c=canvas.Canvas(str(Path(__file__).resolve().parents[1]/'LoRat-design-brief.pdf'),pagesize=(W,H)); c.setTitle('LoRat design brief'); c.setAuthor('')
def para(t,x,y,w,size=13,col=INK,font='Helvetica',lead=None):
    p=Paragraph(t,ParagraphStyle('a',fontName=font,fontSize=size,leading=lead or size*1.42,textColor=col)); _,h=p.wrap(w,900); p.drawOn(c,x,y-h); return y-h
pg=[0]; rh=23
# The pages, in order. Part 1 runs from 'air' to 'four'. pn('talk') gives a page's number, so nothing has to be renumbered by hand.
ORDER=['cover','one','air','made','decides','words','talk','two','replay','lora','four','baked','step','bytes','six','tools','range','score','numbers','rules','lr']
pn=lambda k:ORDER.index(k)+1
def page(title,sub):
    if pg[0]: c.showPage()
    pg[0]+=1
    c.setFillColor(MUT); c.setFont('Helvetica',10); c.drawString(M,26,'LoRat design brief, draft 12'); c.drawCentredString(W/2,26,'Part 1: the idea' if pn('air')<=pg[0]<pn('baked') else 'Part 2: the detail' if pg[0]>=pn('baked') else ''); c.drawRightString(W-M,26,f'{pg[0]} of {len(ORDER)}')
    y=para(title,M,H-40,CW,25,font='Helvetica-Bold',lead=30); return para(sub,M,y-6,CW,13.5,GO)
def grid(x,y,w,h,pips,col=GO,ph=4,rings=None,noise=(),axes=True):
    """y = bottom. tones: list of spot or None."""
    c.setFillColor(PALE); c.setStrokeColor(LINE); c.setLineWidth(.8); c.rect(x,y,w,h,fill=1,stroke=1)
    c.setLineWidth(.4)
    for i in range(1,8): c.line(x+w*i/8,y,x+w*i/8,y+h); c.line(x,y+h*i/8,x+w,y+h*i/8)
    cw=w/64; py=lambda s:y+(s+.5)/128*h
    c.setFillColor(C('#a9b3bd'))
    for i,s in noise: c.roundRect(x+i*cw+.6,py(s)-ph/2,cw-1.2,ph,1,fill=1,stroke=0)
    c.setFillColor(col)
    for i,s in enumerate(pips):
        if s is not None: c.roundRect(x+i*cw+.6,max(y,py(s)-ph/2),cw-1.2,ph,1,fill=1,stroke=0)
    if rings:
        c.setStrokeColor(INK); c.setLineWidth(.8)
        for i,s in enumerate(rings): c.roundRect(x+i*cw-.8,py(s)-ph/2-1.8,cw+1.6,ph+3.6,2,fill=0,stroke=1)
    if axes:
        c.setFillColor(MUT); c.setFont('Helvetica',10.5); c.drawString(x,y-14,'start'); c.drawRightString(x+w,y-14,'0.14 seconds'); c.drawCentredString(x+w/2-20,y-14,'time')
        c.saveState(); c.translate(x-8,y+h/2); c.rotate(90); c.drawCentredString(0,0,'128 frequency spots'); c.restoreState()
def box(x,y,w,h,head,body,fill=PALE,col=INK):
    c.setFillColor(fill); c.roundRect(x,y,w,h,7,fill=1,stroke=0)
    c.setFillColor(col); c.setFont('Helvetica-Bold',12.5); c.drawCentredString(x+w/2,y+h-20,head); c.setFillColor(INK); c.setFont('Courier-Bold',11.5); c.drawCentredString(x+w/2,y+13,body)
def arrow(x,y0,y1):
    c.setStrokeColor(MUT); c.setFillColor(MUT); c.setLineWidth(1.5); c.line(x,y0,x,y1+6); p=c.beginPath(); p.moveTo(x-5,y1+7); p.lineTo(x+5,y1+7); p.lineTo(x,y1); p.close(); c.drawPath(p,fill=1,stroke=0)

CO={'Agreed':(GOL,GO),'Starting':(C('#e3e8ee'),INK),'Open':(BADL,BAD)}
BLU,BLUL=C('#2b5fa8'),C('#e3ecf8')
def frame(x,y,w,h,fill=PALE):
    c.setFillColor(fill); c.setStrokeColor(LINE); c.setLineWidth(.8); c.roundRect(x,y,w,h,6,fill=1,stroke=1)
def txt(x,y,t,size=11,col=INK,b=False,al='l'):
    c.setFillColor(col); c.setFont('Helvetica-Bold' if b else 'Helvetica',size); {'l':c.drawString,'c':c.drawCentredString,'r':c.drawRightString}[al](x,y,t)
def arr(x0,y0,x1,y1,col=INK,w=1.6,dash=None):
    import math
    c.setStrokeColor(col); c.setFillColor(col); c.setLineWidth(w)
    if dash: c.setDash(*dash)
    a=math.atan2(y1-y0,x1-x0); c.line(x0,y0,x1-5*math.cos(a),y1-5*math.sin(a)); c.setDash()
    p=c.beginPath(); p.moveTo(x1,y1)
    for d in(2.65,-2.65): p.lineTo(x1+9*math.cos(a+d),y1+9*math.sin(a+d))
    p.close(); c.drawPath(p,fill=1,stroke=0)
def board(x,y,name,col=INK,on=False):
    """A board, with a light that's lit when it has acted."""
    c.setFillColor(GOL if on else PALE); c.setStrokeColor(col); c.setLineWidth(1.8); c.roundRect(x-20,y-17,40,34,5,fill=1,stroke=1); txt(x-3,y-4,name,12,col,True,'c')
    c.setFillColor(col if on else LINE); c.circle(x+13,y+10,3.2,fill=1,stroke=0)
rl=random.Random(3)
def chirps(x,y,w,h,n=10):
    c.setFillColor(PALE); c.setStrokeColor(LINE); c.setLineWidth(.8); c.rect(x,y,w,h,fill=1,stroke=1); c.setStrokeColor(BLU); c.setLineWidth(1.7); T=w/n
    for i in range(n):
        v=0 if i<4 else rl.uniform(.12,.88); a=x+i*T
        c.line(a,y+v*h,a+(1-v)*T,y+h)
        if v: c.line(a+(1-v)*T,y,a+T,y+v*h)
def tl(y,name,blocks,U,x0=M+62,h=34):
    """Blocks on a time line. blocks: (start ms, text, fill, colour). U = points per ms."""
    txt(M,y+h/2-4,name,11.5,INK,True)
    for at,t,f,k in blocks: c.setFillColor(f); c.roundRect(x0+at*U+1,y,140*U-2,h,4,fill=1,stroke=0); txt(x0+at*U+70*U,y+h/2-4,t,9.5 if len(t)>9 and U<.8 else 11.5,k,True,'c')
def ticks(y,ms,U,x0=M+62,top=0):
    c.setStrokeColor(LINE); c.setLineWidth(.8)
    for m_,l in ms: c.setDash(2,2); c.line(x0+m_*U,y+12,x0+m_*U,top); c.setDash(); txt(x0+m_*U,y,l,10,MUT,al='c')
GR=C('#e3e8ee')
def side(x,w,y,name,items,mid,out,f,k,pips,col):
    """One column: what goes in, the mixer, the pattern that comes out."""
    txt(x+w/2,y-13,name,14,k,True,'c'); y-=22
    for t,v,ok in items:
        c.setFillColor(BADL if not ok else GR if f==BADL else f); c.roundRect(x,y-24,w,24,5,fill=1,stroke=0); txt(x+9,y-16.5,t,11,INK,True); txt(x+w-9,y-16.5,v,11,BAD if not ok else INK if f==BADL else k,al='r'); y-=28
    arrow(x+w/2,y+2,y-14); y-=16; c.setFillColor(GR); c.roundRect(x,y-26,w,26,5,fill=1,stroke=0); txt(x+w/2,y-17.5,mid,11.5,INK,True,'c'); y-=28
    arrow(x+w/2,y,y-16); y-=18; grid(x,y-118,w,118,pips,col,2.8,axes=False); txt(x+w/2,y-133,out,11.5,k,True,'c'); return y-140
CO={'Agreed':(GOL,GO),'Starting':(C('#e3e8ee'),INK),'Open':(BADL,BAD)}
def table(y,rows,w1=128,w3=66):
    for a,b,st in rows:
        P=lambda t,w,f='Helvetica':Paragraph(t,ParagraphStyle('t',fontName=f,fontSize=12,leading=16,textColor=INK))
        p,q=P(a,0,'Helvetica-Bold'),P(b,0); w2=CW-w1-w3-20
        h=max(p.wrap(w1-8,900)[1],q.wrap(w2,900)[1])+12
        p.drawOn(c,M,y-6-p.height); q.drawOn(c,M+w1,y-6-q.height)
        f,k=CO[st]; c.setFillColor(f); c.roundRect(W-M-w3,y-23,w3,18,5,fill=1,stroke=0); c.setFillColor(k); c.setFont('Helvetica-Bold',10.5); c.drawCentredString(W-M-w3/2,y-17.5,st)
        y-=h; c.setStrokeColor(LINE); c.setLineWidth(.6); c.line(M,y,W-M,y)
    return y
def head(t,y): return para(f'<b>{t}</b>',M,y-16,CW,15)-6

def p_cover():
    pg[0]=1
    c.setFillColor(GO); c.rect(0,H-190,W,190,fill=1,stroke=0)
    WH=C('#ffffff'); c.setFillColor(C('#2f8a70'))
    for i,q in enumerate(A): c.roundRect(i*W/64+1,H-190+(q+.5)/128*190-2,W/64-2,4,1,fill=1,stroke=0)
    c.setFillColor(GO); c.rect(M-10,H-152,330,104,fill=1,stroke=0)
    c.setFillColor(WH); c.setFont('Helvetica-Bold',44); c.drawString(M,H-92,'LoRat'); c.setFont('Helvetica',15); c.drawString(M,H-116,'Low Rate Authenticated Tones'); c.setFont('Helvetica-Bold',13); c.drawString(M,H-140,'Design brief, draft 12. December 2026')
    c.setFillColor(MUT); c.setFont('Helvetica',10); c.drawString(M,26,'LoRat design brief, draft 12'); c.drawRightString(W-M,26,f'1 of {len(ORDER)}')
    y=H-206
    for t,b in [('What we\'re making','A new radio format for one job: sending short, secure commands like "on", and knowing they landed.'),
    ('Why','ESP-NOW is quick but doesn\'t go far through a house. LoRa goes far, but it\'s made to carry any data, so security and answers are extras. Neither was made just for commands.'),
    ('The idea','Most radios put the command inside a message. LoRat turns the command into a pattern of tones, and a secret key decides the pattern. Only a board with the same key can recognise it.')]:
        y=para(f'<b>{t}</b>',M,y-8,CW,15); y=para(b,M,y-2,CW,12.5)
    y=para('<b>It has to be better at</b>',M,y-10,CW,15)-6; bw=(CW-24)/4
    for i,(t,b) in enumerate([('Range','Further than ESP-NOW, then match LoRa'),('Reliability','Works with some tones lost'),('Security','No fakes, no replays'),('Confirmation','The RX answers "done"')]):
        x=M+i*(bw+8); c.setFillColor(GOL); c.roundRect(x,y-74,bw,74,6,fill=1,stroke=0); para(f'<b>{t}</b>',x+8,y-7,bw-14,12.5,GO); para(b,x+8,y-27,bw-14,11,lead=14)
    y-=80
    y=para('<b>Limits we\'ve set</b>',M,y-8,CW,15)
    y=para('Start with a plain ESP32-S3 board at each end, on the 2.4 GHz band. Look into another chip, the LR2021, at 915 MHz. Stay inside the licence-free bands. Not for files or updates.',M,y-2,CW,12.5)
    y=para('<b>Where it\'s up to</b>',M,y-8,CW,15)
    y=para('This brief is the design: what LoRat is, and why. It doesn\'t track testing. For that, see <link href="https://github.com/ngentil/LoRat#roadmap" color="#0f6e56"><u>the status and roadmap</u></link> and <link href="https://github.com/ngentil/LoRat/blob/main/docs/CHALLENGES.md" color="#0f6e56"><u>the challenges thus far</u></link>.',M,y-2,CW,12.5)
    y=para(f'<b>How to read this.</b> Short on time? Page {pn("one")} is the whole thing on one page. Part 1, pages {pn("air")} to {pn("four")}, is the idea, with pictures. Part 2, from page {pn("baked")}, is the detail, for when you want it.',M,y-10,CW,12.5,GO)
    y=para('<b>Disclaimer.</b> LoRa is a trademark of Semtech Corporation. LoRat isn\'t LoRa. It isn\'t made, approved or supported by Semtech or the LoRa Alliance, and has no connection with either. It doesn\'t use LoRa\'s modulation or chips, and can\'t talk to LoRa devices. LoRa is only mentioned here to compare the two. No confusion or infringement is meant.',M,y-9,CW,9.5,MUT); print('brief',y)

def p_one():
    y=page('LoRat on one page','A command becomes a pattern of tones that only the right board can recognise.')
    y-=16; dw=150; rh1=78; rn=random.Random(8)
    few=[(k*4.5,A[k*3]) for k in range(14)]; spare=[(rn.uniform(0,60),rn.randrange(6,122)) for _ in range(9)]
    def mini(x,y,ring):
        """A small pattern with only a few tones, so it can be read at this size."""
        c.setFillColor(PALE); c.setStrokeColor(LINE); c.setLineWidth(.8); c.rect(x,y-31,dw,62,fill=1,stroke=1)
        at=lambda i,q:(x+4+i/64*(dw-8),y-27+q/128*50)
        if ring:
            c.setFillColor(C('#a9b3bd'))
            for i,q in spare: c.roundRect(*at(i,q),8,3.6,1.2,fill=1,stroke=0)
        for i,q in few:
            a,b=at(i,q); c.setFillColor(GO); c.roundRect(a,b,8,3.6,1.2,fill=1,stroke=0)
            if ring: c.setStrokeColor(INK); c.setLineWidth(.9); c.roundRect(a-2,b-2,12,7.6,2.4,fill=0,stroke=1)
    def d1(x,y):
        board(x+28,y,'TX',GO); board(x+dw-28,y,'RX',GO); c.setFillColor(GOL); c.roundRect(x+53,y-11,dw-106,22,5,fill=1,stroke=0); txt(x+dw/2,y-4,'key',11.5,GO,True,'c')
    def d2(x,y):
        for i,t in enumerate(['key','time','on']): c.setFillColor(GOL); c.roundRect(x+i*51,y+4,48,22,4,fill=1,stroke=0); txt(x+i*51+24,y+11,t,11,GO,True,'c')
        c.setFillColor(C('#e3e8ee')); c.roundRect(x,y-26,dw,22,4,fill=1,stroke=0); txt(x+dw/2,y-19,'mixed together',11,INK,True,'c')
    def d3(x,y): mini(x,y,0)
    def d4(x,y): mini(x,y,1)
    def d5(x,y):
        board(x+28,y,'TX',GO,True); board(x+dw-28,y,'RX',GO,True); arr(x+dw-54,y-4,x+54,y-4,BLU); txt(x+dw/2,y+4,'done',11.5,BLU,True,'c')
    for i,(d,t,b_) in enumerate([
     (d1,'Pair two boards','They both get the same secret key. You do this once.'),
     (d2,'Press "on"','The <b>TX</b>, the board that sends, mixes the key, the time and "on" together.'),
     (d3,'Out comes a pattern','64 short tones, each on its own frequency. That pattern <i>is</i> the command.'),
     (d4,'The other board checks it','The <b>RX</b>, the board that receives, makes the same pattern itself. If what it hears fits, it\'s real.'),
     (d5,'It answers','The RX switches the output on and sends "done". All in under half a second.')]):
        mid=y-rh1/2+4; d(M+30,mid); c.setFillColor(GO); c.circle(M+11,mid,11,fill=1,stroke=0); txt(M+11,mid-4.5,str(i+1),12.5,C('#ffffff'),True,'c')
        x=M+30+dw+20; yy=para(f'<b>{t}</b>',x,mid+30,CW-dw-50,14); para(b_,x,yy-2,CW-dw-50,12.5); y-=rh1
    y=para('<b>What that gives you</b>',M,y-6,CW,14)-2
    for t in ['<b>Fakes don\'t work.</b> Without the key, nobody can make a pattern that fits.','<b>Recordings go stale.</b> The time is in the mix, so the pattern keeps changing.','<b>Weak signals can still work.</b> The RX doesn\'t need to hear every tone.','<b>You know it landed,</b> because the RX says so.']: y=para('&bull;&nbsp; '+t,M+6,y-3,CW-6,12.5)
    y=para('<b>What it costs.</b> It\'s slow, about 7 bytes a second. Fine for commands and readings, no good for files.',M,y-9,CW,12.5)
    y=para(f'<b>Left out here:</b> most of the 64 tones, so the pictures are clear, and the short "listen up" sent before each command: see page {pn("talk")}.',M,y-7,CW,11,MUT); print('one',y)

def p_air():
    y=page('What "on" looks like on air','A command is 64 short tones, one after another. Each green mark is one tone.')
    grid(M+8,y-350,CW-8,330,A); y=y-384
    y=para('<b>How to read it.</b> Time runs left to right. Higher up means a higher frequency. There are 128 frequencies to pick from, called spots, and the whole picture lasts about a seventh of a second.',M,y,CW)
    y=para('<b>The pattern is the message.</b> A normal radio sends a packet with "on" written inside it. LoRat has nothing written inside. Which tones play, and in what order, <i>is</i> the message.',M,y-10,CW)
    y=para('<b>Think of a secret knock.</b> Two people agree on it, and the door only opens for that knock. To anyone else it\'s just noise. LoRat\'s knock also changes every time, so copying it doesn\'t help.',M,y-10,CW)
    y=para('<b>Why it could reach further.</b> All the power goes into one thin tone at a time, and the RX knows exactly where to look for each one. That shuts out most of the noise.',M,y-10,CW)

def p_made():
    y=page('How the pattern is made','The key, the time and the command go into a mixer. The pattern comes out.')
    bw=(CW-24)/3; top=y-16-52
    for i,(h,b) in enumerate([('Secret key','never sent'),('Time slot','no. 1000'),('Command','on')]):
        box(M+i*(bw+12),top,bw,52,h,b,GOL,GO); arrow(M+i*(bw+12)+bw/2,top-3,top-24)
    box(M,top-24-50,CW,50,'HMAC mixes them','out come 64 numbers that look random',C('#e3e8ee'))
    arrow(W/2,top-77,top-98); y=top-104
    y=para('<b>HMAC is the mixer.</b> It\'s a standard, well-tested piece of maths. The same things in always give the same numbers out. Change anything and every number changes. Nobody can work backwards from the numbers to the key.',M,y,CW)
    y=para(f'<b>Each number picks a spot.</b> A number can be 0 to 255, but there are only 128 spots. If it\'s 128 or more, take 128 away. These are the first six tones in the picture on page {pn("air")}:',M,y-10,CW)
    raw=mac(KEY,'on',SLOT); y-=12; cols=[0,120,270,420]
    c.setFillColor(C('#e3e8ee')); c.rect(M,y-rh,CW,rh,fill=1,stroke=0); c.setFillColor(INK); c.setFont('Helvetica-Bold',12)
    for x,t in zip(cols,['Tone','HMAC gives','Sum','Spot']): c.drawString(M+10+x,y-16,t)
    for i in range(6):
        y-=rh; b=raw[i]; c.setStrokeColor(LINE); c.setLineWidth(.6); c.line(M,y-rh,W-M,y-rh); c.setFont('Helvetica',12.5); c.setFillColor(INK)
        c.drawString(M+10,y-16,str(i+1)); c.drawString(M+130,y-16,str(b)); c.drawString(M+280,y-16,f'{b} - 128' if b>127 else 'fits already'); c.setFont('Helvetica-Bold',12.5); c.setFillColor(GO); c.drawString(M+430,y-16,str(b%128))
    y=para('<b>You may already use this.</b> The six-digit codes in an authenticator app are made the same way, from a secret and the time. LoRat plays the answer as tones instead of showing digits.',M,y-rh-16,CW)
    y=para(f'<b>For the technical.</b> HMAC-SHA256 gives 32 bytes a go, so it\'s run twice, with a counter added, to get 64. In short: spot = HMAC(key, message, time slot, counter) mod 128. A real message has a few more things mixed in: see page {pn("six")}.',M,y-10,CW,12,MUT)

def p_decides():
    rnd=random.Random(7); keep=set(rnd.sample(range(64),40)); heard=[s if i in keep else None for i,s in enumerate(A)]
    noise=[(rnd.randrange(64),rnd.randrange(128)) for _ in range(45)]
    noise=[(i,s) for i,s in noise if abs(s-A[i])>4]
    y=page('How the RX decides','The RX makes the same pattern itself, then checks how well what it heard fits.')
    grid(M+8,y-268,CW-8,250,heard,rings=A,noise=noise); y-=296
    c.setFont('Helvetica',11)
    x=M+8
    for col,t in((GO,'tone heard where expected'),(C('#a9b3bd'),'noise, ignored')):
        c.setFillColor(col); c.roundRect(x,y-8,12,5,1,fill=1,stroke=0); c.setFillColor(INK); c.drawString(x+17,y-10,t); x+=165
    c.setStrokeColor(INK); c.setLineWidth(.8); c.roundRect(x,y-10,12,8,2,fill=0); c.drawString(x+17,y-10,'empty outline: tone lost')
    y=para('<b>It doesn\'t need every tone.</b> The outlines are where the RX expects tones. In this weak signal 24 were lost and 40 were found. Luck would only get about one, so it has to be real, and the RX acts on it.',M,y-22,CW)
    y-=10; rows=[('What arrives','Tones that fit','The RX'),('Right key, strong signal',f'{match(A)} of 64','Acts'),('Right key, weak signal',f'{sum(s is not None for s in heard)} of 64','Acts'),('Wrong key',f"{match(pat(b'some-other-key','on',SLOT))} of 64",'Ignores it'),('Old recording, one slot late',f"{match(pat(KEY,'on',SLOT-1))} of 64",'Ignores it')]
    for i,r in enumerate(rows):
        if i==0: c.setFillColor(C('#e3e8ee')); c.rect(M,y-rh,CW,rh,fill=1,stroke=0)
        c.setStrokeColor(LINE); c.setLineWidth(.6); c.line(M,y-rh,W-M,y-rh)
        for k,xx in enumerate((10,250,400)):
            c.setFillColor(INK if i==0 or k<2 else (GO if r[2]=='Acts' else BAD)); c.setFont('Helvetica-Bold' if i==0 or k==2 else 'Helvetica',12.5); c.drawString(M+xx,y-16,r[k])
        y-=rh
    y=para('<b>So a wrong pattern isn\'t close.</b> It\'s nowhere near. A random tone lands on the right spot 1 time in 128, so a wrong pattern gets about half a tone out of 64.',M,y-12,CW)
    y=para('<b>In between, it does nothing.</b> The pass mark is set so that luck would get through less than once in 100 years. If the RX isn\'t sure, it stays quiet and the TX tries again.',M,y-10,CW)
    y=para('This picture is worked out by computer, with made-up noise. The counting is simplified too: the real RX scores how strong each expected spot is against all the others.',M,y-12,CW,11,MUT)

def p_words():
    y=page('The words we use','Tones make a symbol. Symbols make a message. That\'s all there is.')
    y-=16; gw=128; rx_=M+gw+24; rw=CW-gw-24
    def word(y,h,t,body):
        p1=Paragraph(f'<b>{t}</b>',ParagraphStyle('w',fontName='Helvetica',fontSize=16,leading=20,textColor=GO)); p1.wrap(rw,50); p1.drawOn(c,rx_,y-20); para(body,rx_,y-26,rw,12.5); return y-h-16
    one=[None]*64
    c.setFillColor(PALE); c.setStrokeColor(LINE); c.setLineWidth(.8); c.rect(M,y-84,gw,84,fill=1,stroke=1); c.setFillColor(GO); c.roundRect(M+gw/2-22,y-46,44,8,2,fill=1,stroke=0)
    y=word(y,84,'Tone','One short burst on one frequency. It lasts about 2 thousandths of a second. On its own it means nothing.')
    grid(M,y-104,gw,104,A,GO,2.8,axes=False)
    y=word(y,104,'Symbol','64 tones in a row. Each symbol carries one <b>byte</b>: a number from 0 to 255. The arrangement of the 64 tones is its <b>pattern</b>. The key and the time decide it, so the same byte looks different each time.')
    for i,t in enumerate(['listen up','on']): c.setFillColor(GOL); c.roundRect(M+i*66,y-46,62,34,4,fill=1,stroke=0); txt(M+i*66+31,y-33,t,10.5,GO,True,'c')
    y=word(y,72,'Message','A "listen up" symbol, then 1 to 64 bytes. The RX sends its answer back the same way.')
    c.setFillColor(BLUL); c.roundRect(M,y-50,gw,42,6,fill=1,stroke=0); txt(M+gw/2,y-26,'on = 4',14,BLU,True,'c'); txt(M+gw/2,y-42,'0000 0100',11,INK,al='c')
    y=word(y,66,'Command','A byte with a name, so people don\'t have to remember numbers. "On" is byte 4.')
    y=para('<b>How fast is it?</b>',M,y-2,CW,14)
    y=para('About 7 symbols a second, so about 7 bytes a second. (Radio people would say 7 baud, or 57 bits a second.)',M,y-4,CW,12.5)
    y=para('That\'s slow. A photo would take days. But a command and its answer take less than half a second, and commands are what it\'s for.',M,y-7,CW,12.5); print('words',y)

def p_talk():
    y=page('A whole conversation','The TX says "listen up", then the command. The RX does it and says "done".')
    def lane(y,name,blocks,col,fill,n=9.2):
        txt(M,y+11,name,12.5,INK,True); u=(CW-34)/n
        for at,t in blocks: c.setFillColor(fill); c.roundRect(M+34+at*u+1.5,y,u-3,32,4,fill=1,stroke=0); txt(M+34+at*u+u/2,y+11.5,t,9.5 if len(t)>8 else 11.5,col,True,'c')
    y-=14; txt(M,y-12,'Sending a command',14,b=True); y-=58; lane(y,'TX',[(0,'listen up'),(1,'on')],GO,GOL); lane(y-40,'RX',[(2.1,'done')],BLU,BLUL); txt(W-M,y-29,'0.43 seconds, there and back',11.5,MUT,al='r')
    y-=66; txt(M,y-12,'Sending typed words',14,b=True); y-=58; lane(y,'TX',[(0,'listen up'),(1,'text')]+[(2+i,t) for i,t in enumerate(['h','e','l','l','o, end'])],GO,GOL); lane(y-40,'RX',[(7.1,'done')],BLU,BLUL); txt(M+34,y-29,'1.13 seconds, there and back',11.5,MUT)
    y-=58
    for t in ['<b>Why "listen up" comes first.</b> It\'s like saying someone\'s name before you talk to them. The RX only has to wait for that one thing. When it hears it, it knows exactly when and where the rest will come.',
     '<b>The answer is a pattern too.</b> Nobody without the key can fake a "done". The RX can also answer refused, busy or unknown.',
     '<b>No answer?</b> The TX tries again, up to five tries in all. The RX still only acts once, however many it hears.',
     '<b>It never says "failed".</b> The command may have worked and only the "done" got lost. So it says "No answer. It may have worked".',
     '<b>Longer messages are chained.</b> Each byte\'s pattern depends on every byte before it, so nobody can swap, drop or add one.']: y=para('&bull;&nbsp; '+t,M+6,y-6,CW-6,12)
    y=para('Each box is one symbol. The full rules are in docs/PROTOCOL.md.',M,y-14,CW,11,MUT)

def p_two():
    y=page('Two boards, one secret','Both boards have the same key, so they make the same pattern. A stranger can\'t.')
    y-=12; w3=(CW-36)/3
    its=lambda v,ok:[('Key',v,ok),('Time','slot 1000',1),('Command','on',1)]
    side(M,w3,y,'TX',its('the secret',1),'HMAC','sends this',GOL,GO,A,GO)
    side(M+w3+18,w3,y,'RX',its('the secret',1),'HMAC','expects this',GOL,GO,A,GO)
    y=side(M+2*(w3+18),w3,y,'A stranger',its('a guess',0),'HMAC','sends this',BADL,BAD,pat(b'some-other-key','on',1000),BAD)
    y=para('<b>The key is never sent.</b> Both boards get it once, when you pair them. After that each works out the pattern for itself, and the RX checks that they match. The stranger knows the time, the command and how LoRat works. Without the key that\'s no use.',M,y-6,CW,12.5)
    y=para('<b>The same signal, seen two ways</b>',M,y-12,CW,14)-8; hw=(CW-22)/2
    rs=random.Random(11); nz=[(i,q) for i,q in ((rs.randrange(64),rs.randrange(128)) for _ in range(26)) if abs(q-A[i])>5]
    grid(M,y-124,hw,124,A,GO,3,rings=A,noise=nz,axes=False); grid(M+hw+22,y-124,hw,124,A,C('#a9b3bd'),3,noise=nz,axes=False)
    txt(M+hw/2,y-139,'With the key: every tone is where it should be',10.5,GO,True,'c'); txt(M+hw+22+hw/2,y-139,'Without it: scattered tones',10.5,MUT,True,'c')
    y=para('A stranger can see that something was sent. They can\'t tell what it said, or work back from the tones to the key.',M,y-146,CW,12,MUT); print('two',y)

def p_replay():
    y=page('Stopping recordings','Someone could record a real command and play it back. The pattern keeps changing, so it doesn\'t work.')
    def tape(x,y):
        c.setFillColor(BAD); c.roundRect(x-16,y-11,32,22,4,fill=1,stroke=0); c.setFillColor(C('#ffffff')); c.circle(x-7,y,4,fill=1,stroke=0); c.circle(x+7,y,4,fill=1,stroke=0)
    y-=14
    for i,(t,a_,b_,body) in enumerate([
     ('Played back later','pattern for 5:00:00','RX wants 5:00:30','<b>The time has moved on.</b> Time is cut into 10-second slots, and every slot has new patterns. The RX also allows the slot before and after, so a recording is dead within about 30 seconds.'),
     ('Played back straight away','message 7','already done 7','<b>The RX remembers.</b> Every message has a number, and the RX keeps the last one it used. If the same number comes again, it says "done" again but nothing moves.'),
     ('Played back after a power cut','old random number','new random number','<b>A fresh start.</b> A power cut wipes the RX\'s memory. So when it wakes, it picks a new random number and sends it to the TX. From then on that number is mixed into every pattern. Old recordings were made with the old one, so they don\'t fit. The number isn\'t secret, because it\'s no use without the key.')]):
        hh=(118,118,148)[i]; frame(M,y-hh,CW,hh,C('#ffffff')); c.setFillColor(GO); c.circle(M+20,y-20,11,fill=1,stroke=0); txt(M+20,y-24,str(i+1),12.5,C('#ffffff'),True,'c'); txt(M+38,y-25,t,14,b=True)
        yy=y-64; tape(M+32,yy); arr(M+54,yy,M+178,yy,BAD); txt(M+113,yy+8,a_,10.5,BAD,True,'c'); c.setStrokeColor(BAD); c.setLineWidth(3); q=M+192; c.line(q-5,yy-5,q+5,yy+5); c.line(q-5,yy+5,q+5,yy-5); txt(M+113,yy-22,b_,10.5,GO,True,'c')
        para(body,M+214,y-34,CW-226,11.5,lead=15.5); y-=hh+10
    y=para('<b>Waking up.</b> After a power cut the RX does nothing until the TX has told it the time again. That takes about 1.3 seconds once both are listening, or a few seconds longer if the TX was asleep.',M,y-4,CW,12.5)
    y=para('<b>Still open</b>',M,y-11,CW,14)
    for t in ['<b>A recording the RX never heard.</b> Someone could block the RX, record the command, then play it back before its time slot runs out. It works unless a newer message got through first. Short slots limit it, but it isn\'t solved.',
     '<b>A second opinion.</b> The security needs checking by someone outside the project before it controls anything real.']: y=para('&bull;&nbsp; '+t,M+6,y-4,CW-6,12)
    print('replay',y)

def p_lora():
    y=page('LoRa and LoRat, side by side','LoRa carries a message. In LoRat, the signal is the message.')
    gw=(CW-22)/2; gh=190; y-=16
    txt(M,y-12,'LoRa',15,BLU,True); txt(M+gw+22,y-12,'LoRat',15,GO,True)
    yy=y-22-gh; chirps(M,yy,gw,gh); grid(M+gw+22,yy,gw,gh,A,GO,3.4,axes=False)
    for x in(M,M+gw+22): txt(x,yy-13,'time',10,MUT); arr(x+24,yy-10,x+56,yy-10,MUT,1)
    txt(M+gw,yy-13,'up = higher frequency',10,MUT,al='r'); txt(W-M,yy-13,'up = higher frequency',10,MUT,al='r')
    y=yy-28
    a=para('<b>A sliding whistle.</b> The tone sweeps up, over and over. Where each sweep starts carries the data.',M,y,gw,12.5); b=para('<b>A secret pattern.</b> Short single tones. The key and the time decide where each one lands.',M+gw+22,y,gw,12.5); y=min(a,b)-34
    txt(M,y,"What's inside",15,b=True); y-=60
    bx=lambda x,w,t,f,k:(c.setFillColor(f),c.rect(x,y,w,32,fill=1,stroke=0),txt(x+w/2,y+11.5,t,11,k,True,'c'))
    txt(M,y+38,'A LoRa packet carries data, and security is added as extra data on the end:',11,MUT)
    xs=M
    for w_,t,f,k in((96,'warm-up',BLUL,BLU),(84,'address',C('#cfdff3'),BLU),(150,'"on"',C('#b3cdec'),BLU),(CW-330-9,'security code',C('#cfdff3'),BLU)): bx(xs,w_,t,f,k); xs+=w_+3
    y-=62; txt(M,y+38,'LoRat has no parts. The message, the security and the address are all the one pattern:',11,MUT); bx(M,CW,'the pattern IS the message',GOL,GO); y-=18
    y=para('<b>What that buys.</b> With LoRa you can always see the sweep, so anyone can tell a packet was sent, record it, and see how long it was. With LoRat the tones look scattered unless you hold the key. It isn\'t invisible, but it\'s harder to pick out, and it can\'t be read without the key.',M,y,CW,12.5)
    y=para('<b>What it costs.</b> Both can carry any data, but LoRat is slow: about 7 bytes a second. It\'s made for commands, readings and short messages, not files.',M,y-8,CW,12.5)

def p_four():
    y=page('The four things to win on','It has to go far, get through, be safe and say it worked. All four matter.')
    ph=300; pw=(CW-18)/2; y-=14
    def panel(k,head_,body):
        x=M+(k%2)*(pw+18); yb=y-(k//2)*(ph+14)-ph; frame(x,yb,pw,ph,C('#ffffff')); c.setFillColor(GO); c.circle(x+22,yb+ph-22,11,fill=1,stroke=0); txt(x+22,yb+ph-26,str(k+1),12.5,C('#ffffff'),True,'c'); txt(x+40,yb+ph-27,head_,14.5,b=True)
        para(body,x+12,yb+ph-176,pw-24,11.5); return x,yb+ph-168
    x,b=panel(0,'Range','Say less, more slowly, and you can be heard from further away. The limit is that no two boards are tuned exactly alike, so the RX has to measure how far off the TX is and correct for it.')
    for i,(sp,col,lab) in enumerate(((6,MUT,'fast: short reach'),(13,BLU,'slower: further'),(27,GO,'slowest: furthest'))):
        yy=b+96-i*38; c.setFillColor(col); ln=(70,120,175)[i]
        for q in range(3): c.roundRect(x+30+q*(sp+4),yy,sp,8,2,fill=1,stroke=0)
        arr(x+30+3*(sp+4)+4,yy+4,x+38+ln+20,yy+4,col,1.4); txt(x+30,yy+13,lab,10.5,col)
    x,b=panel(1,'Reliability',f'Something noisy sits on a fifth of the frequencies. {sum(38<=q<=62 for q in A)} tones are wiped out, but {64-sum(38<=q<=62 for q in A)} of the 64 still get through. That\'s plenty, so the RX still gets it. LoRa handles interference well too, so this one is about matching it.')
    gx,gy,gw2,gh2=x+14,b+20,pw-28,100; wiped=[(38,62)]
    hit=[any(lo<=q<=hi for lo,hi in wiped) for q in A]
    grid(gx,gy,gw2,gh2,[None if z else q for z,q in zip(hit,A)],GO,3.4,axes=False)
    c.setFillColor(BADL); c.rect(gx,gy+38/128*gh2,gw2,25/128*gh2,fill=1,stroke=0); c.setFillColor(BAD)
    for i,(z,q) in enumerate(zip(hit,A)):
        if z: c.roundRect(gx+i*gw2/64+.5,gy+(q+.5)/128*gh2-1.7,gw2/64-1,3.4,1,fill=1,stroke=0)
    c.setFillColor(BADL); c.rect(gx,b+5,12,8,fill=1,stroke=0); txt(gx+17,b+5.5,'interference, and the tones it wipes out',10,BAD)
    x,b=panel(2,'Security','Someone records "on" and plays it back. The time slot has moved on, so the RX is listening for a different pattern and nothing happens. Without the key they can\'t make a new one either.')
    board(x+34,b+88,'TX',GO,True); board(x+pw-40,b+88,'RX',GO,True); arr(x+60,b+88,x+pw-66,b+88,GO); txt(x+pw/2-8,b+95,'slot 1000',11,GO,True,'c')
    c.setFillColor(BAD); c.roundRect(x+15,b+12,32,22,4,fill=1,stroke=0); c.setFillColor(C('#ffffff')); c.circle(x+24,b+23,4,fill=1,stroke=0); c.circle(x+38,b+23,4,fill=1,stroke=0)
    arr(x+30,b+66,x+30,b+38,BAD,1.2,(3,2)); txt(x+37,b+50,'recorded',10,BAD); arr(x+52,b+23,x+pw-92,b+23,BAD); txt(x+pw/2-10,b+30,'slot 1000',11,BAD,True,'c'); board(x+pw-40,b+23,'RX'); 
    c.setStrokeColor(BAD); c.setLineWidth(3); q=x+pw-82; c.line(q-5,b+18,q+5,b+28); c.line(q-5,b+28,q+5,b+18); txt(x+pw-44,b+50,'wants 1001',10,MUT,al='c')
    x,b=panel(3,'Confirmation','The RX answers with a pattern of its own that says "done". If there\'s no answer, the TX tries again, up to five tries, then tells you. No sending and hoping.')
    board(x+34,b+70,'TX',GO,True); board(x+pw-40,b+70,'RX',GO,True); arr(x+60,b+82,x+pw-66,b+82,GO); txt(x+pw/2-8,b+89,'on',11.5,GO,True,'c'); arr(x+pw-66,b+58,x+60,b+58,BLU); txt(x+pw/2-8,b+43,'done',11.5,BLU,True,'c')
    c.setFillColor(GOL); c.roundRect(x+14,b+8,pw-28,22,5,fill=1,stroke=0); txt(x+pw/2,b+15,'TX light goes green',11,GO,True,'c')

def p_baked():
    y=page('Baked in, not sitting on top','Other radios add the security to the message. In LoRat it\'s part of the signal itself.')
    y-=18; pw=(CW-26)/2; txt(M,y-12,'Most radios: layers',15,BLU,True); txt(M+pw+26,y-12,'LoRat: one thing',15,GO,True); y-=24; lh=42; top=y
    for i,(t,b_,f) in enumerate([('Command','"on"',C('#b3cdec')),('Security','code added on the end',C('#cfdff3')),('Protocol','addresses, numbers, "got it"',C('#cfdff3')),('Radio signal','carries whatever it\'s given',BLUL)]):
        yb=top-(i+1)*lh-i*5; c.setFillColor(f); c.roundRect(M,yb,pw,lh,5,fill=1,stroke=0); txt(M+pw/2,yb+24,t,12.5,BLU,True,'c'); txt(M+pw/2,yb+9,b_,11,INK,al='c')
    h=4*lh+15; x=M+pw+26; c.setFillColor(GOL); c.roundRect(x,top-h,pw,h,6,fill=1,stroke=0)
    c.setFillColor(C('#8fcdb8'))
    for i,q in enumerate(A): c.roundRect(x+6+i*(pw-12)/64,top-h+6+q/128*(h-14),(pw-12)/64-.6,3.4,1,fill=1,stroke=0)
    c.setFillColor(C('#ffffff')); c.roundRect(x+24,top-h/2-46,pw-48,92,6,fill=1,stroke=0)
    for i,t in enumerate(['who it\'s from and for','which message it is','the command','the proof it\'s real']): txt(x+pw/2,top-h/2+26-i*20,t,12.5,GO,True,'c')
    y=top-h-12
    y=para('<b>The usual way</b> is like a letter in an envelope. The address, the message and the signature are separate parts. The RX takes in the whole packet, opens it, then checks each part.',M,y,CW,12.5)
    y=para('<b>LoRat\'s way</b> has no envelope and no parts. Who sent it, which message it is and what it says are all mixed together with the key, and one pattern comes out. If the pattern fits, all of it is true at once. If anything is wrong, it doesn\'t fit.',M,y-9,CW,12.5)
    y=para('<b>Is it still a protocol?</b> Yes. It has rules for who talks, when, and what counts as an answer. Radio people call a signal and its rules together an <b>air interface</b>.',M,y-9,CW,12.5)
    y=para('<b>What\'s this kind of security called?</b> <b>Transmission security</b>, or TRANSEC: protecting the signal itself, not just the words in it. Military radios do it by letting a secret key choose their frequencies. LoRat also makes the pattern prove who sent it and what it says.',M,y-9,CW,12.5)
    y=para('<b>Is it brand new?</b> The parts aren\'t. HMAC and transmission security are both old and well tested. What LoRat adds is putting the whole conversation into the pattern, on a cheap chip. We haven\'t found another that does, but we haven\'t searched everywhere.',M,y-9,CW,12.5)
    y=para('<b>The price is speed.</b> The RX can only recognise a pattern it\'s expecting. So it takes one byte at a time, and works out the pattern for all 256 values that byte could be. That holds it to about 7 bytes a second.',M,y-9,CW,12.5); print('baked',y)

def p_step():
    y=page('A command, step by step','You press "on". Less than half a second later, you know it worked.')
    y-=16; U=.98; top=y
    ticks(top-152,[(0,'0'),(140,'0.14'),(280,'0.28'),(430,'0.43 s')],U,top=top)
    tl(top-38,'TX sends',[(0,'listen up',GOL,GO),(140,'on',GOL,GO)],U)
    tl(top-80,'RX checks',[(0,'3 patterns',GR,INK),(140,'10,240 patterns',GR,INK)],U)
    tl(top-122,'RX sends',[(290,'done',BLUL,BLU)],U)
    y=top-172
    def step(y,n,t,b_):
        c.setFillColor(GO); c.circle(M+11,y-12,11,fill=1,stroke=0); txt(M+11,y-16,str(n),12.5,C('#ffffff'),True,'c'); return min(para(f'<b>{t}</b> {b_}',M+32,y-3,CW-32,12.5),y-24)-7
    y=step(y,1,'Listen up.','The RX is always waiting for this, and only this. It checks 3 patterns: one for this time slot, and one either side in case the clocks are a bit out.')
    y=step(y,2,'The byte.','The RX makes the pattern for every byte it could be, then sees which one fits. Byte 4 fits, and byte 4 is "on".')
    y=step(y,3,'Act and answer.','The RX switches the output, then sends "done".')
    y=step(y,4,'The TX hears it.','The light goes green. If the TX hears nothing, it starts again from step 1.')
    y=para('<b>Patterns are made fresh.</b> The RX works them out again for each time slot. There\'s no fixed list for anyone to steal.',M,y-6,CW,12.5)
    y=para('<b>Why 10,240 patterns?</b> Every mix of these looks different: 256 bytes, last one or not (2), the next 4 message numbers, and 5 tries. 256 x 2 x 4 x 5 is 10,240.',M,y-8,CW,12.5)
    y=para('<b>After the first byte it gets easier.</b> The message number and the try are known by then, so each later byte is only 512 patterns.',M,y-8,CW,12.5)
    y=para('<b>Can the chip keep up?</b> This is the tightest part of the design, because the chip has to do it all while it keeps listening. The sums are in docs/S3-SPEED.md.',M,y-8,CW,12.5); print('step',y)

def p_bytes():
    y=page('Bytes underneath, names on top','LoRat only sends numbers. A command is a name for a number, so you can add your own.')
    y-=14; h=36
    for i,(t,b_,f,k) in enumerate([('Names','"on", "pump on", "temperature"',C('#ffffff'),INK),('Bytes','4, 128, 32',GR,INK),('Signal','64 tones for each byte, with the security baked in',GOL,GO)]):
        c.setFillColor(f); c.setStrokeColor(LINE); c.setLineWidth(.8); c.roundRect(M,y-h,CW,h,5,fill=1,stroke=1); txt(M+14,y-22.5,t,13,k,True); txt(M+100,y-22,b_,12,INK); y-=h+5
    y=para('The names live in the app and on the boards. Adding one never touches the radio or the security.',M,y-1,CW,12,MUT)
    y=para('<b>The first byte says what kind of message it is</b>',M,y-10,CW,14)-7
    for i,r in enumerate([('First byte','Name','What follows'),('0','Raw data: anything you like','Up to 63 bytes'),('1 to 5','open, close, stop, on, off','Nothing'),('32 to 34','temperature, humidity, vibration','2 bytes'),('64','text','Up to 63 bytes'),('128 to 239','Yours: 112 names you set in the app','Nothing, or up to 63 bytes'),('240 to 244','ping, signal, status, time, dummy',f'See page {pn("tools")}'),('The rest','Spare, for later','')]):
        if i==0: c.setFillColor(GR); c.rect(M,y-22,CW,22,fill=1,stroke=0)
        if i==5: c.setFillColor(GOL); c.rect(M,y-22,CW,22,fill=1,stroke=0)
        c.setStrokeColor(LINE); c.setLineWidth(.6); c.line(M,y-22,W-M,y-22)
        for k,xx in enumerate((10,95,330)): txt(M+xx,y-15.5,r[k],11.5,INK,i==0 or k==0)
        y-=22
    y-=12; U=.50
    for t,tx,end in [('Yours',['listen up','pump on'],'0.43 s'),('A reading of 21.5',['listen up','temp','0','215'],'0.71 s'),('Raw data',['listen up','raw','any','bytes'],'0.71 s')]:
        n=len(tx); txt(M,y-19,t,11.5,INK,True); x0=M+104
        for i,a_ in enumerate(tx): c.setFillColor(GOL); c.roundRect(x0+i*140*U+1,y-30,140*U-2,28,4,fill=1,stroke=0); txt(x0+(i+.5)*140*U,y-19.5,a_,10.5,GO,True,'c')
        c.setFillColor(BLUL); c.roundRect(x0+(n*140+10)*U+1,y-30,140*U-2,28,4,fill=1,stroke=0); txt(x0+(n*140+80)*U,y-19.5,'done',10.5,BLU,True,'c'); txt(x0+(n*140+160)*U,y-19.5,end,11,MUT) if n<5 else txt(W-M,y+3,end,11,MUT,al='r'); y-=38
    y=para('<b>How 21.5 becomes "0, 215".</b> It\'s sent in tenths, so 21.5 is 215. One byte stops at 255, so a reading uses two.',M,y-2,CW,12)
    y=para('<b>If a board doesn\'t know a byte,</b> it answers "unknown" and does nothing. So old boards cope when new names are added. The list is public. It\'s still a proposal.',M,y-6,CW,12); print('bytes',y)

def p_six():
    y=page('One wrong ingredient spoils it','Six things are mixed into every command. Get any one wrong and the RX ignores it.')
    y-=16; cols=['key','from, to','time','number','random','command']; lx=126; cw_=(CW-lx-70)/6
    for i,t in enumerate(cols): txt(M+lx+i*cw_+cw_/2,y-10,t,10.5,MUT,True,'c')
    y-=18
    for t,bad in [('Your real press',[]),('A guessed key',[0]),('Sent back at you',[1]),('A late recording',[2]),('A quick recording',[3]),('From before a power cut',[4]),('Changed to "off"',[5])]:
        c.setFillColor(C('#ffffff')); P=Paragraph(t,ParagraphStyle('r',fontName='Helvetica-Bold',fontSize=11.5,leading=13.5,textColor=INK)); P.wrap(lx-8,90); P.drawOn(c,M,y-16-P.height/2)
        for i in range(6):
            ok=i not in bad; xx=M+lx+i*cw_; c.setFillColor(GOL if ok else BADL); c.roundRect(xx+2,y-30,cw_-4,28,5,fill=1,stroke=0); mx,my=xx+cw_/2,y-16; c.setLineWidth(2.4)
            if ok: c.setStrokeColor(GO); c.line(mx-6,my,mx-1.5,my-5); c.line(mx-1.5,my-5,mx+7,my+6)
            else: c.setStrokeColor(BAD); c.line(mx-5,my-5,mx+5,my+5); c.line(mx-5,my+5,mx+5,my-5)
        txt(W-M,y-20,'works' if not bad else 'ignored',12,GO if not bad else BAD,True,'r'); y-=35
    y-=2
    for a_,b_ in [('Key.','The secret. Each pair of boards has its own, so losing one doesn\'t give away the rest.'),('From, to.','Which board sent it and which it\'s for, so a message can\'t be bounced back or sent to another board.'),('Time.','The 10-second slot. This is what makes recordings go stale.'),('Number.','Goes up with each message in a slot. The RX won\'t act on the same one twice.'),('Random.','Picked by the RX each time it powers up. It makes recordings from before a power cut useless.'),('Command.','What to do. "On" and "off" have nothing in common on air.')]:
        y=para(f'<b>{a_}</b> {b_}',M,y-5,CW,12)
    y=para('<b>It\'s one check, not six.</b> They\'re all mixed together before anything is sent, so the pattern either fits or it doesn\'t. An attacker never finds out which part was wrong.',M,y-11,CW,12.5)
    y=para('<b>It all rests on the key.</b> If someone gets the key out of a board, they can do anything that board can. So the boards need protecting as well as the radio.',M,y-8,CW,12.5); print('six',y)

def p_tools():
    y=page('Built-in tools','Every board can answer a few simple questions, but only from a board it\'s paired with.')
    y-=14
    for i,(t,ti,body) in enumerate([
     ('Ping','0.43 s','"Are you there?" "Yes." It shows how many tries it took.'),
     ('Signal','0.71 s','How well did you hear me? The RX sends back the strength (RSSI) and how far it stood out from the noise (SNR). The TX measures the answer too.'),
     ('Status','0.57 s','Battery, health, restarts, and if the output is on or off. Use it after "No answer. It may have worked".'),
     ('Time','0.71 s','Sets the clock of the board that asks. A late answer is ignored, so a recording can\'t put the clock wrong.'),
     ('Roll call','0.43 s a board','Asks each paired board in turn, and lists who answered and who\'s missing.'),
     ('Dummy','off to start with','A fake message, so nobody watching can tell when you really press. The other board answers but does nothing. You choose how often, from about every 5 seconds to once a day.')]):
        p=Paragraph(body,ParagraphStyle('b',fontName='Helvetica',fontSize=12,leading=17,textColor=INK)); h_=max(46,p.wrap(CW-160,900)[1]+18)
        c.setFillColor(GOL); c.roundRect(M,y-h_,132,h_,6,fill=1,stroke=0); txt(M+12,y-h_/2+3,t,14,GO,True); txt(M+12,y-h_/2-13,ti,11,INK); p.drawOn(c,M+148,y-h_/2-p.height/2); y-=h_+9
    y=para('<b>A roll call</b>',M,y-8,CW,14)-10
    bw=(CW-36)/4
    for i,(n_,s_,ok) in enumerate([('Shed','-61 dBm',1),('Pump','-88 dBm',1),('Tank','no answer',0),('Lights','-73 dBm',1)]):
        x=M+i*(bw+12); c.setFillColor(GOL if ok else BADL); c.roundRect(x,y-46,bw,46,6,fill=1,stroke=0); txt(x+bw/2,y-19,n_,13,GO if ok else BAD,True,'c'); txt(x+bw/2,y-36,s_,11,INK,al='c')
    y=para('An example with made-up numbers. A stranger can\'t fake an answer.',M,y-52,CW,10.5,MUT)
    y=para('<b>It only finds boards you\'ve paired.</b> It can\'t find strangers, and strangers can\'t use it to find you.',M,y-10,CW,12.5)
    y=para('<b>Signal is for comparing.</b> An S3 isn\'t a measuring instrument. Use it to compare one spot with another, not as an exact figure.',M,y-8,CW,12.5)
    y=para('<b>It isn\'t a network.</b> Nothing is passed along from board to board. Each one talks straight to the boards it\'s paired with.',M,y-8,CW,12.5); print('tools',y)

def p_range():
    y=page('Range, on paper','On paper, LoRat can hear signals as weak as LoRa can, because it says far less.')
    bars=[('LoRa fast','SF7, 0.05 s',0,0,BLU),('LoRa medium','SF9, 0.16 s',5,5,BLU),('LoRa slowest','SF12, 1.2 s',12.5,12.5,BLU),('LoRat, 1 ms tones','0.06 s',7.5,10.5,GO),('LoRat, 4 ms tones','0.26 s',13.5,16.5,GO),('LoRat, 16 ms tones','1.0 s',19.5,22.5,GO)]
    x0=M+138; sc=(CW-138-30)/24; y-=16; top=y
    for i,(n,t,lo,hi,col) in enumerate(bars):
        yy=y-34-i*44-(12 if i>2 else 0); txt(M,yy+15,n,12.5,b=True); txt(M,yy+1,t+' on air',11,MUT)
        if hi>lo: c.setFillColor(GOL); c.setStrokeColor(GO); c.setLineWidth(.8); c.setDash(3,2); c.rect(x0,yy,hi*sc,24,fill=1,stroke=1); c.setDash()
        c.setFillColor(col); c.rect(x0,yy,max(lo*sc,2),24,fill=1,stroke=0)
        lab='starting point' if i==0 else (f'{lo:g} dB better' if hi==lo else f'{lo:g} to {hi:g}'); txt(x0+hi*sc+6 if i<3 and i!=2 else x0+8,yy+8,lab,11,INK if i<2 else C('#ffffff'),True)
        y_=yy
    y=y_-14; c.setStrokeColor(LINE); c.setLineWidth(.8); c.line(x0,top-6,x0,y); txt(x0,y-12,'Longer = hears a weaker signal. Every 6 dB is about double the distance.',10,MUT)
    y=para('<b>How to read it.</b> Each bar shows how much weaker a signal can be and still be heard, compared with fast LoRa. All at the same power and frequency. Solid green allows for real-life losses. The pale part is a perfect world.',M,y-24,CW,12.5)
    y=para('<b>The good news.</b> On paper, 4 ms tones could just edge past the slowest LoRa and take about a fifth of the time. Going slower again buys more reach, at about a second per command.',M,y-7,CW,12.5)
    y=para('<b>It isn\'t magic.</b> The LoRa bars carry a 12 to 16 byte message. The LoRat bars are for a single symbol that picks one of about ten commands.',M,y-7,CW,12.5)
    y=para('<b>The catch.</b> This compares signals, not boards. A plain S3 is stuck at 2.4 GHz, which doesn\'t reach as far as 915 MHz (about 8 dB worse), and we don\'t know how strongly it can send this way. It could easily lose to a real LoRa board. The LR2021 at 915 MHz is the fair fight.',M,y-7,CW,12.5)
    y=para('The sums: 64 tones added up without phase, 99 in 100 heard, one false trigger per 100 years, searching 10 commands and 18 kHz of frequency offset. LoRa limits are the usual -7.5, -12.5 and -20 dB at 125 kHz. Not a radio test.',M,y-8,CW,10,MUT)
    print('range',y)

def p_score():
    y=page('Scoreboard, and what could sink it','LoRa is very good. LoRat should win on security and answers, if the tests agree.')
    y-=12; cx=[0,120,310]; rows=[('','LoRa','LoRat (the plan)',0),('Any kind of data','Yes, that\'s what it\'s for','Yes, but only about 7 bytes a second',1),('Proven','Millions of devices','Experimental',1),('Range','Kilometres in the open','Could match it at 915 MHz, less on a plain S3',0),('Interference','Handles it well','Handles it well: tones can be lost',0),('Security','Added on top (LoRaWAN has it, plain LoRa doesn\'t)','Built into the signal',2),('Hard to spot','No, the sweep is easy to see','Harder without the key',2),('Confirmation','Possible, but often skipped to save airtime','Every command gets an answer',2),('Time on air','0.05 to 1.2 seconds','0.06 to 1 second, each way',0)]
    for i,(a_,b_,d_,win) in enumerate(rows):
        P=lambda t,b=False,k=INK:Paragraph(t,ParagraphStyle('q',fontName='Helvetica-Bold' if b else 'Helvetica',fontSize=11.5,leading=15,textColor=k))
        p=[P(a_,True),P(b_,i==0,BLU if i==0 else INK),P(d_,i==0,GO if i==0 else INK)]; ws=(112,178,CW-318); h=max(q.wrap(w_,900)[1] for q,w_ in zip(p,ws))+11
        if win==1: c.setFillColor(BLUL); c.rect(M+cx[1]-6,y-h,186,h,fill=1,stroke=0)
        if win==2: c.setFillColor(GOL); c.rect(M+cx[2]-6,y-h,CW-304,h,fill=1,stroke=0)
        for q,xx in zip(p,cx): q.drawOn(c,M+xx,y-5.5-q.height)
        y-=h; c.setStrokeColor(LINE); c.setLineWidth(.6); c.line(M,y,W-M,y)
    txt(M,y-14,'Shaded = should win that row.',10,MUT); y-=22
    y=para('<b>Targets to earn "better than LoRa"</b>',M,y-10,CW,15)-4
    for t in ['<b>False triggers:</b> fewer than one in 100 years.','<b>Heard first time:</b> 99 in 100 at the edge of range, then retries.','<b>Press to "done":</b> under a second. It takes 0.43 seconds on paper.','<b>Side by side:</b> same boards, same power, same spot as LoRa.']: y=para('&bull;&nbsp; '+t,M+6,y-3,CW-6,12)
    y=para('<b>What could sink it</b>',M,y-13,CW,15)-4
    for t in ['<b>Flooding.</b> If someone blasts lots of frequencies at once, a simple RX finds a tone everywhere it looks and is fooled. The fix is to rank all 128 spots by strength, and see where the expected one comes. Without the key that\'s always pure luck.','<b>Jamming.</b> Enough noise blocks any radio, this one included. It should fail safe, and say so.',f'<b>Lost clocks.</b> Both boards need the same time to make the same pattern. Page {pn("replay")} has the way back. It needs checking by someone else.']: y=para('&bull;&nbsp; '+t,M+6,y-3,CW-6,12)
    print('score',y)

def p_numbers():
    y=page('The numbers so far','Every number the design uses, and how settled it is.')
    y=para('<b>Agreed</b> is decided. <b>Starting</b> is a first number, to be tuned. <b>Open</b> isn\'t worked out yet.',M,y-6,CW,12)+6
    y=head('The job',y)
    y=table(y,[('What it does','Beat LoRa at one job: short, secure commands that you know have landed. Not for updates or bulk data.','Agreed'),
    ('Hardware','A plain ESP32-S3 at each end. No extra radio chip. Another chip is on page '+str(pn('lr'))+'.','Agreed'),
    ('Where it fits','A clone of Ratcomms, app and firmware, with LoRat as its only link.','Agreed'),
    ('Speed','About 0.3 seconds from press to action, and 0.43 to the answer.','Starting'),
    ('Range','Beat ESP-NOW long range in the same spot. Measure that first, with a walk test outside.','Open')])
    y=head('The signal',y)
    y=table(y,[('Tones','64 make a symbol. Each lasts 2.2 ms on the S3, so a symbol takes 140 ms.','Starting'),
    ('Frequency spots','128 of them, about 458 Hz apart on the S3.','Starting'),
    ('Band','Everything stays inside 2400 to 2483.5 MHz. Which part of it is still to pick.','Agreed'),
    ('Pattern','Made by HMAC-SHA256. One symbol carries one byte.','Starting'),
    ('Transmit power','How strongly the S3 can send tones like these. It decides if this chip is up to it.','Open')])
    y=head('The receiver',y)
    y=table(y,[('Listening window','The RX measures the signal 250,000 times a second.','Starting'),
    ('Frequency offset','Two boards can be up to 48 kHz apart, so they have to find each other first. That\'s signal acquisition.','Starting'),
    ('On-board detection','The S3 does all of it by itself, with no PC.','Open')])
    print('p5',y)

def p_rules():
    y=page('Rules, limits and build order','What has to be true before LoRat goes anywhere near a real job.')
    y=head('Security rules',y+4)
    y=table(y,[('Keys','Every pair of boards has its own key. It\'s never sent.','Starting'),
    ('Replays','Each message number is used once, and old time slots are ignored. Fresh random number after a power cut.','Starting'),
    ('Commands','Say "on" or "off", never "swap". Then hearing it twice does no harm.','Starting'),
    ('Time slot length','10 seconds proposed. Short is safer, long is more forgiving.','Open'),
    ('Pass mark','How good a fit has to be. Set for one false trigger in 100 years.','Starting')])
    y=head('Known limits',y)
    for t in ["<b>One radio, one job.</b> While a board does LoRat it can't do Wi-Fi, Bluetooth or ESP-NOW.",'<b>It needs the time.</b> A board that has lost its clock can\'t work out the patterns.',"<b>It could hurt a board.</b> One of the projects this builds on warns it may change the radio for good. Use spares."]:
        y=para('&bull;&nbsp; '+t,M+6,y-4,CW-6,12)
    y=head('Build order, and what counts as a pass',y)
    for i,(a,b) in enumerate([('Walk test ESP-NOW outside, and measure the S3\'s tone','A distance to beat, and a strong enough tone.'),('Simulate it','False triggers low enough to trust.'),('One tone from an S3','It stays in the band, checked with an SDR that reaches 2.4 GHz.'),('Fixed pattern, S3 to S3','The second board finds the tones by itself.'),('The real protocol','Right key works. Wrong key and old recordings never do.'),('Range test','3 times ESP-NOW outside, twice indoors. If not, the LR2021 is next.')]):
        y=para(f'<b>{i+1}. {a}.</b> {b}',M,y-5,CW,12)
    y=head('Other radio chips looked at',y)
    for t in ['<b>SX1262</b> (in the Heltec boards), <b>SX1276, SX1278, nRF52840:</b> no raw access found.','<b>LR1121:</b> listens raw, and can play a changing tone, but how clean that tone is isn\'t settled.','<b>AT86RF215:</b> made for raw signals, but harder to build with.']:
        y=para('&bull;&nbsp; '+t,M+6,y-3,CW-6,12)
    y=para('Sources: github.com/SAMS0N1TE/lr2021-sdr, RadioFoundry/SoapyLR20xx, hardcoreerik/SX1262-SDR, naorunaoru/lr1121-sdr',M,y-7,CW,8)
    print('p6',y)

def p_lr():
    y=page('To investigate: the LR2021 at 915 MHz','Plan B if the plain ESP32-S3 falls short: the same patterns, on a different radio chip.')
    y=head('Why this chip',y+4)
    for t in ['<b>It can be driven directly.</b> An undocumented command lets you send and receive any signal you like. People have done it at 915 and 433 MHz.','<b>915 MHz should reach further.</b> Lower frequencies lose less over distance and usually get through walls better than 2.4 GHz.','<b>It comes with an ESP32-S3.</b> The Seeed Wio-LR2021 Dev Kit has both on one board, about 43 euros each in a European shop (December 2026).','<b>ESP-NOW could keep running.</b> LoRat gets its own radio, so the S3\'s is free. Not tried yet.']:
        y=para('&bull;&nbsp; '+t,M+6,y-4,CW-6,12)
    y=head('What changes from the plain S3',y)
    y=table(y,[('Band','Inside 915 to 928 MHz, the Australian part. The board must be the 915 version.','Starting'),
    ('Frequency offset','Two boards can be about 18 kHz apart, down from 48, so there\'s less to search.','Starting'),
    ('Listening','250,000 samples a second, non-stop. Already shown on this chip.','Starting'),
    ('Pattern width','It has only been shown sending signals about 20 kHz wide, and LoRat is 128 kHz wide. Either retune for each tone, or squeeze the pattern.','Open'),
    ('Chip version','Only internal version 1.24 has been tested. Check it on the first board before buying more.','Open'),
    ('Transmit power','Raw sending power not confirmed. Measure it.','Open')])
    y=head('What to find out, in order',y)
    for i,(p,q) in enumerate([('Buy one kit first','Check its chip version is 1.24 and raw listening works.'),('Send one tone','It stays inside 915 to 928 MHz, and we know its power.'),('Hop the tone','It can jump across all 128 spots, 1 ms each. If not, find a narrower pattern that works.'),('Buy a second and pair them','The other board finds the tones by itself.'),('Range test beside the plain S3','Same spot, same day. The better one becomes the LoRat board.')]):
        y=para(f'<b>{i+1}. {p}.</b> {q}',M,y-5,CW,12)
    print('p7',y)

for k in ORDER: globals()['p_'+k]()
c.save()
