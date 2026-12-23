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
KEY=b'gate-example-key'; SLOT=1000
def mac(k,m,t): return b''.join(hmac.new(k,f'{m}|{t}|{n}'.encode(),hashlib.sha256).digest() for n in(0,1))
def pat(k,m,t): return [b%128 for b in mac(k,m,t)]
A=pat(KEY,'open gate',SLOT)
match=lambda p:sum(x==y for x,y in zip(p,A))
c=canvas.Canvas(str(Path(__file__).resolve().parents[1]/'LoRat-design-brief.pdf'),pagesize=(W,H)); c.setTitle('LoRat design brief'); c.setAuthor('')
def para(t,x,y,w,size=13,col=INK,font='Helvetica',lead=None):
    p=Paragraph(t,ParagraphStyle('a',fontName=font,fontSize=size,leading=lead or size*1.42,textColor=col)); _,h=p.wrap(w,900); p.drawOn(c,x,y-h); return y-h
pg=[0]
def page(title,sub):
    if pg[0]: c.showPage()
    pg[0]+=1
    c.setFillColor(MUT); c.setFont('Helvetica',10); c.drawString(M,26,'LoRat design brief, draft 2'); c.drawRightString(W-M,26,f'{pg[0]} of 12')
    y=para(title,M,H-40,CW,25,font='Helvetica-Bold',lead=30); return para(sub,M,y-6,CW,13.5,MUT)
def grid(x,y,w,h,pips,col=GO,ph=4,rings=None,noise=(),axes=True):
    """y = bottom. pips: list of spot or None."""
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
        c.setFillColor(MUT); c.setFont('Helvetica',10.5); c.drawString(x,y-14,'start'); c.drawRightString(x+w,y-14,'64 thousandths of a second'); c.drawCentredString(x+w/2-20,y-14,'time')
        c.saveState(); c.translate(x-8,y+h/2); c.rotate(90); c.drawCentredString(0,0,'128 frequency spots'); c.restoreState()
def box(x,y,w,h,head,body,fill=PALE,col=INK):
    c.setFillColor(fill); c.roundRect(x,y,w,h,7,fill=1,stroke=0)
    c.setFillColor(col); c.setFont('Helvetica-Bold',12.5); c.drawCentredString(x+w/2,y+h-20,head); c.setFillColor(INK); c.setFont('Courier-Bold',11.5); c.drawCentredString(x+w/2,y+13,body)
def arrow(x,y0,y1):
    c.setStrokeColor(MUT); c.setFillColor(MUT); c.setLineWidth(1.5); c.line(x,y0,x,y1+6); p=c.beginPath(); p.moveTo(x-5,y1+7); p.lineTo(x+5,y1+7); p.lineTo(x,y1); p.close(); c.drawPath(p,fill=1,stroke=0)

# brief
CO={'Agreed':(GOL,GO),'Starting':(C('#e3e8ee'),INK),'Open':(BADL,BAD)}
pg[0]=1
c.setFillColor(GO); c.rect(0,H-190,W,190,fill=1,stroke=0)
WH=C('#ffffff'); c.setFillColor(C('#2f8a70'))
for i,q in enumerate(A): c.roundRect(i*W/64+1,H-190+(q+.5)/128*190-2,W/64-2,4,1,fill=1,stroke=0)
c.setFillColor(GO); c.rect(M-10,H-152,330,104,fill=1,stroke=0)
c.setFillColor(WH); c.setFont('Helvetica-Bold',44); c.drawString(M,H-92,'LoRat'); c.setFont('Helvetica',15); c.drawString(M,H-116,'Low Rate Authenticated Tones'); c.setFont('Helvetica-Bold',13); c.drawString(M,H-140,'Design brief, draft 2. December 2026')
c.setFillColor(MUT); c.setFont('Helvetica',10); c.drawString(M,26,'LoRat design brief, draft 2'); c.drawRightString(W-M,26,'1 of 12')
y=H-206
for t,b in [('What we\'re making','A new radio format for one job: sending short, secure commands like "open gate", and knowing they landed.'),
('Why','ESP-NOW is quick but doesn\'t go far through a house. LoRa goes far, but it was built to carry any data, with security and answers added on top. Neither was made just for commands.'),
('The idea','Don\'t put the command inside a message. Make the pattern of tones the command. A secret key and the time decide the pattern, so only the right gate can recognise it.')]:
    y=para(f'<b>{t}</b>',M,y-8,CW,15); y=para(b,M,y-2,CW,12.5)
y=para('<b>It has to be better at</b>',M,y-10,CW,15)-6; bw=(CW-24)/4
for i,(t,b) in enumerate([('Range','Further than ESP-NOW, then match LoRa'),('Reliability','Works with some tones lost'),('Security','No fakes, no replays'),('Confirmation','The gate answers "done"')]):
    x=M+i*(bw+8); c.setFillColor(GOL); c.roundRect(x,y-74,bw,74,6,fill=1,stroke=0); para(f'<b>{t}</b>',x+8,y-7,bw-14,12.5,GO); para(b,x+8,y-27,bw-14,11,lead=14)
y-=80
y=para('<b>Limits we\'ve set</b>',M,y-8,CW,15)
y=para('Start with a plain ESP32-S3 at each end, on the 2.4 GHz band. Look into the LR2021 chip at 915 MHz alongside it. Stay inside the licence-free bands. Not for updates or big data.',M,y-2,CW,12.5)
y=para('<b>Where it\'s up to</b>',M,y-8,CW,15)
y=para('An idea with sums and a first simulation behind it. Nothing has been sent on air. Next job: measure how far ESP-NOW gets outside, so there\'s a real number to beat.',M,y-2,CW,12.5)
y=para('<b>Inside:</b> how it works, pages 2 to 5. Against LoRa, 6 to 9. The numbers, rules and build order, 10 and 11. The LR2021, 12.',M,y-10,CW,11.5,MUT); print('brief',y)
# 1
y=page('What "open gate" looks like on air','Each green dash is one short tone, called a pip. The remote plays 64 of them, one after another, each on its own frequency.')
grid(M+8,y-350,CW-8,330,A); y=y-384
y=para('<b>The trick: the message is the pattern.</b> A normal radio sends a packet with "open gate" written inside it. LoRat has nothing written inside. Which frequencies light up, and in what order, <i>is</i> the message.',M,y,CW)
y=para('<b>Think of a secret tune.</b> The remote and the gate both know how to work out the same tune. The gate only opens when it hears that tune. To anyone else it sounds like random beeps.',M,y-10,CW)
y=para('<b>Why it could reach further.</b> All the transmit power goes into one thin tone at a time, and the gate listens only where the next tone should be. That shuts out most of the noise.',M,y-10,CW)

# 2
y=page('How the tune is made','HMAC is a mixing machine. The same things in always give the same numbers out, and you can\'t work backwards to find the key.')
bw=(CW-24)/3; top=y-16-52
for i,(h,b) in enumerate([('Secret key','never sent'),('Time slot','no. 1000'),('Message','open gate')]):
    box(M+i*(bw+12),top,bw,52,h,b,GOL,GO); arrow(M+i*(bw+12)+bw/2,top-3,top-24)
box(M,top-24-50,CW,50,'HMAC mixes them','out come 64 numbers that look random',C('#e3e8ee'))
arrow(W/2,top-77,top-98); y=top-104
y=para('<b>Each number picks a frequency.</b> A number can be 0 to 255, but there are only 128 spots, so take away 128 if it\'s too big. These are the real first six for the picture on page 2:',M,y,CW)
raw=mac(KEY,'open gate',SLOT); y-=12; cols=[0,120,270,420]; rh=23
c.setFillColor(C('#e3e8ee')); c.rect(M,y-rh,CW,rh,fill=1,stroke=0); c.setFillColor(INK); c.setFont('Helvetica-Bold',12)
for x,t in zip(cols,['Pip','HMAC gives','Sum','Spot']): c.drawString(M+10+x,y-16,t)
for i in range(6):
    y-=rh; b=raw[i]; c.setStrokeColor(LINE); c.setLineWidth(.6); c.line(M,y-rh,W-M,y-rh); c.setFont('Helvetica',12.5); c.setFillColor(INK)
    c.drawString(M+10,y-16,str(i+1)); c.drawString(M+130,y-16,str(b)); c.drawString(M+280,y-16,f'{b} - 128' if b>127 else 'fits already'); c.setFont('Helvetica-Bold',12.5); c.setFillColor(GO); c.drawString(M+430,y-16,str(b%128))
y=para('<b>You already use this.</b> The six-digit codes in an authenticator app are made the same way: HMAC of a secret and the time. LoRat plays the answer as tones instead of showing digits.',M,y-rh-16,CW)
y=para('<b>Technical bit.</b> HMAC-SHA256 gives 32 numbers (bytes) a go, so it\'s run twice, with a counter added, to get 64. In short: spot = HMAC(key, message, time slot, counter) mod 128. This is one simple way to do it, not a final design.',M,y-10,CW,12,MUT)

# 3
y=page('Change one thing, change it all','Same machine, one thing changed each time. The dashes don\'t shift a little. They land somewhere completely different.')
gw=(CW-22)/2; gh=196; y-=14
items=[('Open gate, slot 1000','The one from page 2',A,GO),('Open gate, slot 1001','Same button, next time slot',pat(KEY,'open gate',1001),GO),('Close gate, slot 1000','Different message',pat(KEY,'close gate',1000),GO),('Open gate, wrong key',"A stranger's guess",pat(b'some-other-key','open gate',1000),BAD)]
for i,(t,s,p,col) in enumerate(items):
    x=M+(i%2)*(gw+22); yy=y-(i//2)*(gh+58)
    c.setFillColor(INK); c.setFont('Helvetica-Bold',13); c.drawString(x,yy-12,t); c.setFillColor(MUT); c.setFont('Helvetica',11.5); c.drawString(x,yy-27,s)
    grid(x,yy-34-gh,gw,gh,p,col,3.4,axes=False)
y=y-2*(gh+58)+2
y=para('<b>So an old recording is useless.</b> Someone could record your "open gate" and play it back later. By then the gate is listening for a new tune, and the old one doesn\'t fit. The gate would also need to take each slot only once, so a quick replay fails too.',M,y,CW)
para('<b>And it\'s why the clocks matter.</b> The remote and the gate must agree on the time slot, so boards that keep good time come first.',M,y-10,CW)

# 4
rnd=random.Random(7); keep=set(rnd.sample(range(64),40)); heard=[s if i in keep else None for i,s in enumerate(A)]
noise=[(rnd.randrange(64),rnd.randrange(128)) for _ in range(45)]
noise=[(i,s) for i,s in noise if abs(s-A[i])>4]
y=page('How the gate decides','The gate works out the tune itself, then checks those exact spots (the outlines). It counts how many have a pip in them.')
grid(M+8,y-268,CW-8,250,heard,rings=A,noise=noise); y-=296
c.setFont('Helvetica',11)
x=M+8
for col,t in((GO,'pip heard where expected'),(C('#a9b3bd'),'noise, ignored')):
    c.setFillColor(col); c.roundRect(x,y-8,12,5,1,fill=1,stroke=0); c.setFillColor(INK); c.drawString(x+17,y-10,t); x+=165
c.setStrokeColor(INK); c.setLineWidth(.8); c.roundRect(x,y-10,12,8,2,fill=0); c.drawString(x+17,y-10,'empty outline: pip lost')
y=para('<b>A weak signal here: 24 pips lost, 40 still found.</b> That\'s far more than luck, so the gate opens. It doesn\'t need every pip.',M,y-22,CW)
y-=10; rows=[('What arrives','Pips that fit','Gate'),('Right key, strong signal',f'{match(A)} of 64','Opens'),('Right key, weak signal',f'{sum(s is not None for s in heard)} of 64','Opens'),('Wrong key',f"{match(pat(b'some-other-key','open gate',SLOT))} of 64",'Stays shut'),('Old recording, one slot late',f"{match(pat(KEY,'open gate',SLOT-1))} of 64",'Stays shut')]
for i,r in enumerate(rows):
    if i==0: c.setFillColor(C('#e3e8ee')); c.rect(M,y-rh,CW,rh,fill=1,stroke=0)
    c.setStrokeColor(LINE); c.setLineWidth(.6); c.line(M,y-rh,W-M,y-rh)
    for k,xx in enumerate((10,250,400)):
        c.setFillColor(INK if i==0 or k<2 else (GO if r[2]=='Opens' else BAD)); c.setFont('Helvetica-Bold' if i==0 or k==2 else 'Helvetica',12.5); c.drawString(M+xx,y-16,r[k])
    y-=rh
y=para('A random pip has a 1 in 128 chance of landing right, so a wrong tune averages half a pip out of 64.',M,y-8,CW,12,MUT)
y=para('<b>Still to prove</b>',M,y-10,CW,13)
for t in ['Nothing has been sent on air yet. These patterns are worked out by computer, and the noise is made up.','The pass mark works in simulation, set for one false opening in 100 years. It needs proving on real radios.',"Two boards' crystals never match exactly, which shifts every tone. The gate has to find and correct that first.",'The real range on a plain ESP32-S3, inside the 2.4 GHz band.']:
    y=para('&bull;&nbsp; '+t,M+6,y-3,CW-6,12)

# 5-8: against LoRa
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
def remote(x,y,col=GO):
    c.setFillColor(INK); c.roundRect(x-10,y-17,20,34,5,fill=1,stroke=0); c.setFillColor(col); c.circle(x,y+6,5,fill=1,stroke=0); c.setFillColor(MUT); c.circle(x,y-7,3,fill=1,stroke=0)
def gate(x,y,col=INK,open_=False):
    c.setStrokeColor(col); c.setLineWidth(3); c.line(x-22,y-17,x-22,y+18); c.line(x+22,y-17,x+22,y+18); c.setLineWidth(1.6)
    if open_: c.line(x-22,y+10,x-12,y+15); c.line(x-22,y-12,x-12,y-7); c.line(x-12,y+15,x-12,y-7)
    else:
        for yy in(y+10,y-1,y-12): c.line(x-22,yy,x+22,yy)
        for xx in(x-11,x,x+11): c.line(xx,y-12,xx,y+10)
rl=random.Random(3)
def chirps(x,y,w,h,n=10):
    c.setFillColor(PALE); c.setStrokeColor(LINE); c.setLineWidth(.8); c.rect(x,y,w,h,fill=1,stroke=1); c.setStrokeColor(BLU); c.setLineWidth(1.7); T=w/n
    for i in range(n):
        v=0 if i<4 else rl.uniform(.12,.88); a=x+i*T
        c.line(a,y+v*h,a+(1-v)*T,y+h)
        if v: c.line(a+(1-v)*T,y,a+T,y+v*h)
y=page('LoRa and LoRat, side by side','Both are made to be heard when the signal is weak. They get there in very different ways.')
gw=(CW-22)/2; gh=190; y-=16
txt(M,y-12,'LoRa',15,BLU,True); txt(M+gw+22,y-12,'LoRat',15,GO,True)
yy=y-22-gh; chirps(M,yy,gw,gh); grid(M+gw+22,yy,gw,gh,A,GO,3.4,axes=False)
for x in(M,M+gw+22): txt(x,yy-13,'time',10,MUT); arr(x+24,yy-10,x+56,yy-10,MUT,1)
txt(M+gw,yy-13,'up = higher frequency',10,MUT,al='r'); txt(W-M,yy-13,'up = higher frequency',10,MUT,al='r')
y=yy-28
a=para('<b>A sliding whistle.</b> The tone sweeps up, over and over. Where each sweep starts carries the data.',M,y,gw,12.5); b=para('<b>A secret tune.</b> Short single tones. Where each one lands is worked out from the key and the time.',M+gw+22,y,gw,12.5); y=min(a,b)-34
txt(M,y,"What's inside",15,b=True); y-=60
bx=lambda x,w,t,f,k:(c.setFillColor(f),c.rect(x,y,w,32,fill=1,stroke=0),txt(x+w/2,y+11.5,t,11,k,True,'c'))
txt(M,y+38,'A LoRa packet carries data, and security is added as extra data on the end:',11,MUT)
xs=M
for w_,t,f,k in((96,'warm-up',BLUL,BLU),(84,'address',C('#cfdff3'),BLU),(150,'"open gate"',C('#b3cdec'),BLU),(CW-330-9,'security code',C('#cfdff3'),BLU)): bx(xs,w_,t,f,k); xs+=w_+3
y-=62; txt(M,y+38,'LoRat has no parts. The message, the security and the address are all the one pattern:',11,MUT); bx(M,CW,'the pattern IS the message',GOL,GO); y-=18
y=para('<b>What that buys.</b> With LoRa you can always see the sweep, so anyone can tell a packet was sent, record it, and see how long it was. With LoRat the tones look scattered unless you hold the key. It isn\'t invisible, just much harder to pick out and impossible to read.',M,y,CW,12.5)
y=para('<b>What it costs.</b> LoRa can carry any data for anyone. LoRat can only say things the gate already knows to listen for, like "open" or "close". That narrow job is the whole point.',M,y-8,CW,12.5)

y=page('The four things to win on','Range on its own isn\'t the goal. A better format for commands has to do all four.')
ph=300; pw=(CW-18)/2; y-=14
def panel(k,head_,body):
    x=M+(k%2)*(pw+18); yb=y-(k//2)*(ph+14)-ph; frame(x,yb,pw,ph,C('#ffffff')); c.setFillColor(GO); c.circle(x+22,yb+ph-22,11,fill=1,stroke=0); txt(x+22,yb+ph-26,str(k+1),12.5,C('#ffffff'),True,'c'); txt(x+40,yb+ph-27,head_,14.5,b=True)
    para(body,x+12,yb+ph-176,pw-24,11.5); return x,yb+ph-168
x,b=panel(0,'Range','Fewer words, said more slowly, can be heard from further away. The limit is the crystals: thin tones only work if both boards agree on the frequency, so the board has to measure the drift and correct it.')
for i,(sp,col,lab) in enumerate(((6,MUT,'fast: short reach'),(13,BLU,'slower: further'),(27,GO,'slowest: furthest'))):
    yy=b+96-i*38; c.setFillColor(col); ln=(70,120,175)[i]
    for q in range(3): c.roundRect(x+30+q*(sp+4),yy,sp,8,2,fill=1,stroke=0)
    arr(x+30+3*(sp+4)+4,yy+4,x+38+ln+20,yy+4,col,1.4); txt(x+30,yy+13,lab,10.5,col)
x,b=panel(1,'Reliability',f'Something noisy sits on a fifth of the frequencies. {sum(38<=q<=62 for q in A)} pips are wiped out, but {64-sum(38<=q<=62 for q in A)} of the 64 still get through. That\'s plenty, so the gate opens anyway. LoRa handles interference well too, so this one is about matching it.')
gx,gy,gw2,gh2=x+14,b+20,pw-28,100; wiped=[(38,62)]
hit=[any(lo<=q<=hi for lo,hi in wiped) for q in A]
grid(gx,gy,gw2,gh2,[None if z else q for z,q in zip(hit,A)],GO,3.4,axes=False)
c.setFillColor(BADL); c.rect(gx,gy+38/128*gh2,gw2,25/128*gh2,fill=1,stroke=0); c.setFillColor(BAD)
for i,(z,q) in enumerate(zip(hit,A)):
    if z: c.roundRect(gx+i*gw2/64+.5,gy+(q+.5)/128*gh2-1.7,gw2/64-1,3.4,1,fill=1,stroke=0)
c.setFillColor(BADL); c.rect(gx,b+5,12,8,fill=1,stroke=0); txt(gx+17,b+5.5,'interference, and the pips it wipes out',10,BAD)
lost=sum(hit)
x,b=panel(2,'Security','Someone records "open gate" and plays it back. The time slot has moved on, so the gate is listening for a different tune and nothing happens. Without the key they can\'t make a new one either.')
remote(x+30,b+88); gate(x+pw-44,b+88,GO,True); arr(x+48,b+88,x+pw-76,b+88,GO); txt(x+pw/2-8,b+95,'tune 1000',11,GO,True,'c')
c.setFillColor(BAD); c.roundRect(x+15,b+12,32,22,4,fill=1,stroke=0); c.setFillColor(C('#ffffff')); c.circle(x+24,b+23,4,fill=1,stroke=0); c.circle(x+38,b+23,4,fill=1,stroke=0)
arr(x+30,b+66,x+30,b+38,BAD,1.2,(3,2)); txt(x+37,b+50,'recorded',10,BAD); arr(x+52,b+23,x+pw-92,b+23,BAD); txt(x+pw/2-10,b+30,'tune 1000',11,BAD,True,'c'); gate(x+pw-44,b+23); 
c.setStrokeColor(BAD); c.setLineWidth(3); q=x+pw-82; c.line(q-5,b+18,q+5,b+28); c.line(q-5,b+28,q+5,b+18); txt(x+pw-44,b+50,'wants 1001',10,MUT,al='c')
x,b=panel(3,'Confirmation','The gate answers with a tune of its own that says "done, I\'m open". No answer, and the remote tries again in the next slot. You find out either way, instead of sending and hoping.')
remote(x+30,b+70); gate(x+pw-44,b+70,GO,True); arr(x+48,b+82,x+pw-74,b+82,GO); txt(x+pw/2-8,b+89,'open',11.5,GO,True,'c'); arr(x+pw-74,b+58,x+48,b+58,BLU); txt(x+pw/2-8,b+43,'done',11.5,BLU,True,'c')
c.setFillColor(GOL); c.roundRect(x+14,b+8,pw-28,22,5,fill=1,stroke=0); txt(x+pw/2,b+15,'remote light goes green',11,GO,True,'c')

y=page('Range, on paper','How much weaker a signal each one can still hear, compared with fast LoRa. Same power and same frequency for all of them.')
bars=[('LoRa fast','SF7, 0.05 s',0,0,BLU),('LoRa medium','SF9, 0.16 s',5,5,BLU),('LoRa slowest','SF12, 1.2 s',12.5,12.5,BLU),('LoRat, 1 ms pips','0.06 s',7.5,10.5,GO),('LoRat, 4 ms pips','0.26 s',13.5,16.5,GO),('LoRat, 16 ms pips','1.0 s',19.5,22.5,GO)]
x0=M+138; sc=(CW-138-30)/24; y-=16; top=y
for i,(n,t,lo,hi,col) in enumerate(bars):
    yy=y-34-i*44-(12 if i>2 else 0); txt(M,yy+15,n,12.5,b=True); txt(M,yy+1,t+' on air',11,MUT)
    if hi>lo: c.setFillColor(GOL); c.setStrokeColor(GO); c.setLineWidth(.8); c.setDash(3,2); c.rect(x0,yy,hi*sc,24,fill=1,stroke=1); c.setDash()
    c.setFillColor(col); c.rect(x0,yy,max(lo*sc,2),24,fill=1,stroke=0)
    lab='starting point' if i==0 else (f'{lo:g} dB better' if hi==lo else f'{lo:g} to {hi:g}'); txt(x0+hi*sc+6 if i<3 and i!=2 else x0+8,yy+8,lab,11,INK if i<2 else C('#ffffff'),True)
    y_=yy
y=y_-14; c.setStrokeColor(LINE); c.setLineWidth(.8); c.line(x0,top-6,x0,y); txt(x0,y-12,'Longer = hears a weaker signal. Every 6 dB is about double the distance.',10,MUT)
y=para('<b>How to read it.</b> The solid green allows 3 dB for real-life losses. The pale part is the perfect-world figure.',M,y-24,CW,12.5)
y=para('<b>The good news.</b> On paper, 4 ms pips could just edge past the slowest LoRa and take about a fifth of the time. Going slower again buys more reach, at about a second per command.',M,y-7,CW,12.5)
y=para('<b>Why it can.</b> Not magic: it says far less. The LoRa bars carry a 12 to 16 byte message. LoRat only picks one of about ten known commands.',M,y-7,CW,12.5)
y=para('<b>The catch.</b> This compares the signals, not the boards. A plain S3 is stuck at 2.4 GHz, which costs about 8 dB against 915, and its sending power this way is unknown. It could easily lose to a real LoRa board. The LR2021 at 915 MHz is the fair fight.',M,y-7,CW,12.5)
y=para('Sums: 64 tones added up without phase, 99 in 100 heard, one false opening per 100 years, searching 10 commands and 18 kHz of crystal error. LoRa limits are the usual -7.5, -12.5 and -20 dB at 125 kHz. A first simulation put 1 ms pips at 9 dB, inside the bar. Not a radio test.',M,y-8,CW,10,MUT)
print('range',y)

y=page('Scoreboard, and what could sink it','LoRa is very good. This is where each one should come out ahead, if the tests agree.')
y-=12; cx=[0,120,310]; rows=[('','LoRa','LoRat (the plan)',0),('Any kind of data','Yes, that\'s what it\'s for','No, only known commands',1),('Proven','Millions of devices','Nothing sent yet',1),('Range','Kilometres in the open','Could match it at 915 MHz, less on a plain S3',0),('Interference','Handles it well','Handles it well: tones can be lost',0),('Security','Added on top (LoRaWAN has it, plain LoRa doesn\'t)','Built into the signal',2),('Hard to spot','No, the sweep is easy to see','Harder without the key',2),('Confirmation','Possible, but often skipped to save airtime','Every command gets an answer',2),('Time on air','0.05 to 1.2 seconds','0.06 to 1 second, each way',0)]
for i,(a_,b_,d_,win) in enumerate(rows):
    P=lambda t,b=False,k=INK:Paragraph(t,ParagraphStyle('q',fontName='Helvetica-Bold' if b else 'Helvetica',fontSize=11.5,leading=15,textColor=k))
    p=[P(a_,True),P(b_,i==0,BLU if i==0 else INK),P(d_,i==0,GO if i==0 else INK)]; ws=(112,178,CW-318); h=max(q.wrap(w_,900)[1] for q,w_ in zip(p,ws))+11
    if win==1: c.setFillColor(BLUL); c.rect(M+cx[1]-6,y-h,186,h,fill=1,stroke=0)
    if win==2: c.setFillColor(GOL); c.rect(M+cx[2]-6,y-h,CW-304,h,fill=1,stroke=0)
    for q,xx in zip(p,cx): q.drawOn(c,M+xx,y-5.5-q.height)
    y-=h; c.setStrokeColor(LINE); c.setLineWidth(.6); c.line(M,y,W-M,y)
txt(M,y-14,'Shaded = should win that row.',10,MUT); y-=22
y=para('<b>Targets to earn "better than LoRa"</b>',M,y-10,CW,15)-4
for t in ['<b>False openings:</b> fewer than one in 100 years.','<b>Heard first time:</b> 99 in 100 at the edge of range, then retries.','<b>Press to "done":</b> under a second. The answer takes as long as the command, so even the fastest mode is about 0.13 seconds there and back.','<b>Side by side:</b> same boards, same power, same spot as LoRa.']: y=para('&bull;&nbsp; '+t,M+6,y-3,CW-6,12)
y=para('<b>What could sink it</b>',M,y-13,CW,15)-4
for t in ['<b>Flooding.</b> If someone blasts every frequency, or even a third of them, a simple gate opens. The fix: rank the 128 spots by loudness for each pip and see where the expected one comes. Without the key that\'s always pure luck. It held in simulation.','<b>Jamming.</b> Enough noise blocks any radio, this one included. It should fail shut, and say so.','<b>Lost clocks.</b> No time, no tune. Boards need a safe way to get back in step.']: y=para('&bull;&nbsp; '+t,M+6,y-3,CW-6,12)
print('score',y,'lost',lost)

# 9, 10: the spec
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
y=page('The numbers so far','Agreed = decided. Starting = a first number to tune. Open = not worked out yet.')
y=head('The job',y+4)
y=table(y,[('What it does','Beat LoRa at one job: short, secure commands that you know have landed. Not for updates or bulk data.','Agreed'),
('Hardware','A plain ESP32-S3 at each end. No extra radio chip. A second board, on page 12, is being looked into as well.','Agreed'),
('Where it fits','If it beats ESP-NOW, it becomes another link to pick in Ratcomms setup.','Agreed'),
('Speed','About 0.1 seconds from press to action.','Agreed'),
('Range','Beat ESP-NOW long range in the same spot. Measure that first, with a walk test outside.','Open')])
y=head('The signal',y)
y=table(y,[('Pips','64 per command, one at a time, 1 ms each. That makes 64 ms on air.','Starting'),
('Frequency spots','128, spaced 1 kHz apart, so about 128 kHz wide.','Starting'),
('Band','Everything stays inside 2400 to 2483.5 MHz. Which part of it is still to pick.','Agreed'),
('Pattern','HMAC-SHA256 of key, message and time slot. Each number, mod 128, gives a spot.','Starting'),
('Transmit power','The S3 can make its own waveforms, but how much power that gives is unknown. It may be tiny.','Open')])
y=head('The receiver',y)
y=table(y,[('Listening window','250,000 samples a second. Shown working on ESP32s, but sent to a PC to be worked out.','Starting'),
('Crystal error','Up to about 48 kHz between two boards (10 parts per million each). The receiver must search for it.','Starting'),
('On-board detection','Finding the pips on the S3 itself, in real time.','Open')])
print('p5',y)
y=page('Rules, limits and build order','What has to be true before this goes anywhere near a real gate.')
y=head('Security rules',y+4)
y=table(y,[('Keys','Every device gets its own key. The key is never sent.','Starting'),
('Replays','Each time slot is taken once, then it\'s dead.','Starting'),
('Commands','Say what state to be in ("open"), never "swap". Hearing it twice then does no harm.','Starting'),
('Time slot length','Must be longer than the worst clock difference between boards. Short is safer, long is more forgiving.','Open'),
('Pass mark','Rank each expected spot by loudness, add up 64 scores. Set for one false opening in 100 years.','Starting')])
y=head('Known limits',y)
for t in ["<b>One radio, one job.</b> While it does LoRat it can't do ESP-NOW, Wi-Fi or Bluetooth, so a board has to switch or be a spare.",'<b>It needs the time.</b> A board that has lost its clock can\'t work out the tune.',"<b>It could hurt a board.</b> One of the projects this builds on warns it may change the radio for good. Use spares."]:
    y=para('&bull;&nbsp; '+t,M+6,y-4,CW-6,12)
y=head('Build order, and what counts as a pass',y)
for i,(a,b) in enumerate([('Walk test ESP-NOW outside','A real distance to beat.'),('Simulate it','False openings low enough to trust. First pass done, code in the repo.'),('One tone from an S3','It stays in the band, checked with an SDR that reaches 2.4 GHz, and we know its power.'),('Fixed pattern, S3 to S3','The second board finds the pips by itself.'),('Swap in the HMAC pattern','Right key opens. Wrong key and old recordings never do.'),('Range test','Further than step 1. If not, the LR2021 on the next page takes over.')]):
    y=para(f'<b>{i+1}. {a}.</b> {b}',M,y-5,CW,12)
y=head('Other radio chips looked at',y)
for t in ['<b>SX1262</b> (in the Heltec boards): no raw access found so far. Not worth waiting for.','<b>LR1121:</b> listens raw, and can play a changing tone, but how clean that tone is isn\'t settled.','<b>AT86RF215:</b> made for raw signals, but harder to build with.','<b>SX1276, SX1278 and nRF52840:</b> no raw access.']:
    y=para('&bull;&nbsp; '+t,M+6,y-3,CW-6,12)
y=para('Sources: github.com/SAMS0N1TE/lr2021-sdr, RadioFoundry/SoapyLR20xx, hardcoreerik/SX1262-SDR, naorunaoru/lr1121-sdr',M,y-7,CW,8)
print('p6',y)
y=page('To investigate: the LR2021 at 915 MHz','A second board to look into alongside the plain ESP32-S3, and the fallback if the S3 falls short. Same secret tune, different radio chip.')
y=head('Why this chip',y+4)
for t in ['<b>It can be driven directly.</b> A hidden command gives raw signal in and out. People have sent their own waveforms with it at 915 and 433 MHz.','<b>915 MHz should reach further.</b> Lower frequencies lose less over distance and usually get through walls better than 2.4 GHz.','<b>It comes with an ESP32-S3.</b> The Seeed Wio-LR2021 Dev Kit has both on one board, about 43 euros each in a European shop (December 2026).','<b>ESP-NOW could keep running.</b> LoRat gets its own radio, so the S3\'s is free. Not tried yet.']:
    y=para('&bull;&nbsp; '+t,M+6,y-4,CW-6,12)
y=head('What changes from the plain S3',y)
y=table(y,[('Band','Inside 915 to 928 MHz, the Australian part. The board must be the 915 version.','Starting'),
('Crystal error','About 18 kHz between two boards, down from 48, so less to search for.','Starting'),
('Listening','250,000 samples a second, non-stop. Already shown on this chip.','Starting'),
('Pattern width','Raw sending has only been shown to follow about 20 kHz, and LoRat is 128 kHz wide. Either retune for each pip, or squeeze the pattern.','Open'),
('Chip version','Only internal version 1.24 has been tested. Check it on the first board before buying more.','Open'),
('Transmit power','Raw sending power not confirmed. Measure it.','Open')])
y=head('What to find out, in order',y)
for i,(p,q) in enumerate([('Buy one kit first','Check its chip version is 1.24 and raw listening works.'),('Send one tone','It stays inside 915 to 928 MHz, and we know its power.'),('Hop the tone','It can jump across all 128 spots, 1 ms each. If not, find a narrower pattern that works.'),('Buy a second and pair them','The other board finds the pips by itself.'),('Range test beside the plain S3','Same spot, same day. The better one becomes the LoRat board.')]):
    y=para(f'<b>{i+1}. {p}.</b> {q}',M,y-5,CW,12)
print('p7',y)
print([match(p) for _,_,p,_ in items],y)
c.save()
