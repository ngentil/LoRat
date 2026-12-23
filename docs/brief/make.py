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
    c.setFillColor(MUT); c.setFont('Helvetica',10); c.drawString(M,26,'LoRat design brief, draft 9'); c.drawRightString(W-M,26,f'{pg[0]} of 21')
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
c.setFillColor(WH); c.setFont('Helvetica-Bold',44); c.drawString(M,H-92,'LoRat'); c.setFont('Helvetica',15); c.drawString(M,H-116,'Low Rate Authenticated Tones'); c.setFont('Helvetica-Bold',13); c.drawString(M,H-140,'Design brief, draft 9. December 2026')
c.setFillColor(MUT); c.setFont('Helvetica',10); c.drawString(M,26,'LoRat design brief, draft 9'); c.drawRightString(W-M,26,'1 of 21')
y=H-206
for t,b in [('What we\'re making','A new radio format for one job: sending short, secure commands like "open gate", and knowing they landed.'),
('Why','ESP-NOW is quick but doesn\'t go far through a house. LoRa goes far, but it was built to carry any data, with security and answers added on top. Neither was made just for commands.'),
('The idea','Don\'t put the command inside a message. Make the pattern of tones the command. The security and the protocol don\'t sit on top as extra data. They\'re baked into the signal, and only a board with the key can recognise it.')]:
    y=para(f'<b>{t}</b>',M,y-8,CW,15); y=para(b,M,y-2,CW,12.5)
y=para('<b>It has to be better at</b>',M,y-10,CW,15)-6; bw=(CW-24)/4
for i,(t,b) in enumerate([('Range','Further than ESP-NOW, then match LoRa'),('Reliability','Works with some tones lost'),('Security','No fakes, no replays'),('Confirmation','The RX answers "done"')]):
    x=M+i*(bw+8); c.setFillColor(GOL); c.roundRect(x,y-74,bw,74,6,fill=1,stroke=0); para(f'<b>{t}</b>',x+8,y-7,bw-14,12.5,GO); para(b,x+8,y-27,bw-14,11,lead=14)
y-=80
y=para('<b>Limits we\'ve set</b>',M,y-8,CW,15)
y=para('Start with a plain ESP32-S3 at each end, on the 2.4 GHz band. Look into the LR2021 chip at 915 MHz alongside it. Stay inside the licence-free bands. Not for updates or big data.',M,y-2,CW,12.5)
y=para('<b>Where it\'s up to</b>',M,y-8,CW,15)
y=para('An idea with sums and a first simulation behind it. Nothing has been sent on air. Next job: measure how strong a tone the plain S3 can send.',M,y-2,CW,12.5)
y=para('<b>Inside:</b> how it works, pages 2 to 5. The protocol, 6 to 14, with the security on 11 to 13. Against LoRa, 15 to 18. The numbers, rules and build order, 19 and 20. The LR2021, 21.',M,y-10,CW,11.5,MUT)
y=para('<b>Disclaimer.</b> LoRa is a trademark of Semtech Corporation. LoRat isn\'t LoRa. It isn\'t made, approved or supported by Semtech or the LoRa Alliance, and has no connection with either. It doesn\'t use LoRa\'s modulation or chips, and can\'t talk to LoRa devices. LoRa is only mentioned here to compare the two. No confusion or infringement is meant.',M,y-9,CW,9.5,MUT); print('brief',y)
# 1
y=page('What "open gate" looks like on air','Each green dash is one short tone, called a pip. The sender (TX) plays 64 of them, one after another, each on its own frequency.')
grid(M+8,y-350,CW-8,330,A); y=y-384
y=para('<b>The trick: the message is the pattern.</b> A normal radio sends a packet with "open gate" written inside it. LoRat has nothing written inside. Which frequencies light up, and in what order, <i>is</i> the message.',M,y,CW)
y=para('<b>Think of a secret tune.</b> The TX and the receiver (RX) both know how to work out the same tune. The RX only acts when it hears that tune. To anyone else it sounds like random beeps.',M,y-10,CW)
y=para('<b>Why it could reach further.</b> All the transmit power goes into one thin tone at a time, and the RX listens only where the next tone should be. That shuts out most of the noise.',M,y-10,CW)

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
y=para('<b>Technical bit.</b> HMAC-SHA256 gives 32 numbers (bytes) a go, so it\'s run twice, with a counter added, to get 64. In short: spot = HMAC(key, message, time slot, counter) mod 128. The protocol puts more into the message: see page 12.',M,y-10,CW,12,MUT)

# 3
y=page('Change one thing, change it all','Same machine, one thing changed each time. The dashes don\'t shift a little. They land somewhere completely different.')
gw=(CW-22)/2; gh=196; y-=14
items=[('Open gate, slot 1000','The one from page 2',A,GO),('Open gate, slot 1001','Same button, next time slot',pat(KEY,'open gate',1001),GO),('Close gate, slot 1000','Different message',pat(KEY,'close gate',1000),GO),('Open gate, wrong key',"A stranger's guess",pat(b'some-other-key','open gate',1000),BAD)]
for i,(t,s,p,col) in enumerate(items):
    x=M+(i%2)*(gw+22); yy=y-(i//2)*(gh+58)
    c.setFillColor(INK); c.setFont('Helvetica-Bold',13); c.drawString(x,yy-12,t); c.setFillColor(MUT); c.setFont('Helvetica',11.5); c.drawString(x,yy-27,s)
    grid(x,yy-34-gh,gw,gh,p,col,3.4,axes=False)
y=y-2*(gh+58)+2
y=para('<b>So an old recording is useless.</b> Someone could record your "open gate" and play it back later. By then the RX is listening for a new tune, and the old one doesn\'t fit. Page 13 covers quick replays and power cuts.',M,y,CW)
para('<b>And it\'s why the clocks matter.</b> The TX and the RX must agree on the time slot, so boards that keep good time come first.',M,y-10,CW)

# 4
rnd=random.Random(7); keep=set(rnd.sample(range(64),40)); heard=[s if i in keep else None for i,s in enumerate(A)]
noise=[(rnd.randrange(64),rnd.randrange(128)) for _ in range(45)]
noise=[(i,s) for i,s in noise if abs(s-A[i])>4]
y=page('How the RX decides','The RX works out the tune itself, then checks those exact spots (the outlines). It counts how many have a pip in them.')
grid(M+8,y-268,CW-8,250,heard,rings=A,noise=noise); y-=296
c.setFont('Helvetica',11)
x=M+8
for col,t in((GO,'pip heard where expected'),(C('#a9b3bd'),'noise, ignored')):
    c.setFillColor(col); c.roundRect(x,y-8,12,5,1,fill=1,stroke=0); c.setFillColor(INK); c.drawString(x+17,y-10,t); x+=165
c.setStrokeColor(INK); c.setLineWidth(.8); c.roundRect(x,y-10,12,8,2,fill=0); c.drawString(x+17,y-10,'empty outline: pip lost')
y=para('<b>A weak signal here: 24 pips lost, 40 still found.</b> That\'s far more than luck, so the RX acts on it. It doesn\'t need every pip.',M,y-22,CW)
y-=10; rows=[('What arrives','Pips that fit','The gate it runs'),('Right key, strong signal',f'{match(A)} of 64','Opens'),('Right key, weak signal',f'{sum(s is not None for s in heard)} of 64','Opens'),('Wrong key',f"{match(pat(b'some-other-key','open gate',SLOT))} of 64",'Stays shut'),('Old recording, one slot late',f"{match(pat(KEY,'open gate',SLOT-1))} of 64",'Stays shut')]
for i,r in enumerate(rows):
    if i==0: c.setFillColor(C('#e3e8ee')); c.rect(M,y-rh,CW,rh,fill=1,stroke=0)
    c.setStrokeColor(LINE); c.setLineWidth(.6); c.line(M,y-rh,W-M,y-rh)
    for k,xx in enumerate((10,250,400)):
        c.setFillColor(INK if i==0 or k<2 else (GO if r[2]=='Opens' else BAD)); c.setFont('Helvetica-Bold' if i==0 or k==2 else 'Helvetica',12.5); c.drawString(M+xx,y-16,r[k])
    y-=rh
y=para('A random pip has a 1 in 128 chance of landing right, so a wrong tune averages half a pip out of 64.',M,y-8,CW,12,MUT)
y=para('<b>Still to prove</b>',M,y-10,CW,13)
for t in ['Nothing has been sent on air yet. These patterns are worked out by computer, and the noise is made up.','The pass mark works in simulation, set for one false opening in 100 years. It needs proving on real radios.',"Two boards' crystals never match exactly, which shifts every tone. The RX has to find and correct that first.",'The real range on a plain ESP32-S3, inside the 2.4 GHz band.']:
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
# 6-8: the protocol
y=page('Baked in, not sitting on top','This is what makes LoRat different. The rules of the conversation aren\'t carried by the signal. They are the signal.')
y-=18; pw=(CW-26)/2; txt(M,y-12,'Most radios: layers',15,BLU,True); txt(M+pw+26,y-12,'LoRat: one thing',15,GO,True); y-=24; lh=42; top=y
for i,(t,b_,f) in enumerate([('Command','"open"',C('#b3cdec')),('Security','code added on the end',C('#cfdff3')),('Protocol','addresses, numbers, "got it"',C('#cfdff3')),('Radio signal','carries whatever it\'s given',BLUL)]):
    yb=top-(i+1)*lh-i*5; c.setFillColor(f); c.roundRect(M,yb,pw,lh,5,fill=1,stroke=0); txt(M+pw/2,yb+24,t,12.5,BLU,True,'c'); txt(M+pw/2,yb+9,b_,11,INK,al='c')
h=4*lh+15; x=M+pw+26; c.setFillColor(GOL); c.roundRect(x,top-h,pw,h,6,fill=1,stroke=0)
c.setFillColor(C('#8fcdb8'))
for i,q in enumerate(A): c.roundRect(x+6+i*(pw-12)/64,top-h+6+q/128*(h-14),(pw-12)/64-.6,3.4,1,fill=1,stroke=0)
c.setFillColor(C('#ffffff')); c.roundRect(x+24,top-h/2-46,pw-48,92,6,fill=1,stroke=0)
for i,t in enumerate(['who it\'s from and for','which message it is','the command','the proof it\'s real']): txt(x+pw/2,top-h/2+26-i*20,t,12.5,GO,True,'c')
y=top-h-12
y=para('<b>The usual way.</b> The radio moves bits and doesn\'t know what they mean. The rules and the security are more bits, packed in with the message. The RX has to receive the packet first, then check it.',M,y,CW,12.5)
y=para('<b>LoRat\'s way.</b> There are no bits to unpack, no header and no code on the end. Who sent it, which message it is, what it says and the proof all go into HMAC with the key. What comes out is the pattern of tones. If the RX recognises the pattern, all of it is true at once. If anything is wrong, it doesn\'t fit.',M,y-9,CW,12.5)
y=para('<b>So is it a protocol?</b> Yes: it has rules for who talks, when, and what counts as an answer. They live in the signal instead of in data on top. Radio people call the signal and its rules together an <b>air interface</b>.',M,y-9,CW,12.5)
y=para('<b>What\'s this kind of security called?</b> <b>Transmission security</b>, or TRANSEC. It protects the signal itself, not just the words inside it. Military radios do it by letting a secret key choose their frequencies. LoRat uses the same idea, and makes the pattern prove who sent it and what it says.',M,y-9,CW,12.5)
y=para('<b>Is it brand new?</b> The parts aren\'t: HMAC and transmission security are both old and well tested. LoRat puts the whole conversation into the pattern, on a cheap chip. We haven\'t found another that does, but we haven\'t searched everywhere.',M,y-9,CW,12.5)
y=para('<b>The price.</b> The RX can only recognise a pattern it\'s expecting. So everything goes one byte at a time, and the RX works out all 256 a byte could be. That\'s slow: about 7 bytes a second.',M,y-9,CW,12.5); print('baked',y)

y=page('The words we use','Four words cover the whole thing. Each one is made out of the one before.')
y-=16; gw=128; rx_=M+gw+24; rw=CW-gw-24
def word(y,h,t,body):
    p1=Paragraph(f'<b>{t}</b>',ParagraphStyle('w',fontName='Helvetica',fontSize=16,leading=20,textColor=GO)); p1.wrap(rw,50); p1.drawOn(c,rx_,y-20); para(body,rx_,y-26,rw,12.5); return y-h-16
one=[None]*64
c.setFillColor(PALE); c.setStrokeColor(LINE); c.setLineWidth(.8); c.rect(M,y-84,gw,84,fill=1,stroke=1); c.setFillColor(GO); c.roundRect(M+gw/2-22,y-46,44,8,2,fill=1,stroke=0)
y=word(y,84,'Pip','One short tone on one frequency. It lasts about 2 thousandths of a second. On its own it means nothing.')
grid(M,y-104,gw,104,A,GO,2.8,axes=False)
y=word(y,104,'Symbol','64 pips in a row, each on its own frequency. A symbol stands for one choice: here, any number from 0 to 255. That\'s one <b>byte</b>, or 8 bits. The key and the time decide what the 64 pips look like, so the same byte never looks the same twice.')
for i,t in enumerate(['listen up','open']): c.setFillColor(GOL); c.roundRect(M+i*66,y-46,62,34,4,fill=1,stroke=0); txt(M+i*66+31,y-33,t,10.5,GO,True,'c')
y=word(y,72,'Message','"Listen up", then 1 to 64 bytes. The other board sends its answer back the same way.')
c.setFillColor(BLUL); c.roundRect(M,y-50,gw,42,6,fill=1,stroke=0); txt(M+gw/2,y-26,'open = 1',14,BLU,True,'c'); txt(M+gw/2,y-42,'0000 0001',11,INK,al='c')
y=word(y,66,'Command','A byte with a name. "Open" is byte 1. The radio only ever sends the byte.')
y=para('<b>How fast is it?</b>',M,y-2,CW,14)
y=para('A symbol takes 140 thousandths of a second, so LoRat sends about 7 a second. Symbols per second has a name: <b>baud</b>. So LoRat is about 7 baud, and with 8 bits in each one, that\'s 57 bits a second.',M,y-4,CW,12.5)
y=para('That\'s slow. A photo would take days. A command and its answer take less than half a second.',M,y-7,CW,12.5); print('words',y)

y=page('A whole conversation','Each box is one symbol. The TX sends "listen up", then its bytes. The RX answers.')
def lane(y,name,blocks,col,fill,n=9.2):
    txt(M,y+11,name,12.5,INK,True); u=(CW-34)/n
    for at,t in blocks: c.setFillColor(fill); c.roundRect(M+34+at*u+1.5,y,u-3,32,4,fill=1,stroke=0); txt(M+34+at*u+u/2,y+11.5,t,9.5 if len(t)>8 else 11.5,col,True,'c')
y-=14; txt(M,y-12,'Sending a command',14,b=True); y-=58; lane(y,'TX',[(0,'listen up'),(1,'open')],GO,GOL); lane(y-40,'RX',[(2.1,'done')],BLU,BLUL); txt(W-M,y-29,'0.43 seconds, there and back',11.5,MUT,al='r')
y-=66; txt(M,y-12,'Sending typed words',14,b=True); y-=58; lane(y,'TX',[(0,'listen up'),(1,'text')]+[(2+i,t) for i,t in enumerate(['h','e','l','l','o, end'])],GO,GOL); lane(y-40,'RX',[(7.1,'done')],BLU,BLUL); txt(M+34,y-29,'1.13 seconds, there and back',11.5,MUT)
y-=58
for t in ['<b>Every message starts with "listen up".</b> It can\'t open anything. It lets the RX listen for only 3 patterns, then tells it exactly when and where to look for the rest.',
 '<b>The answer is a pattern too.</b> It\'s made from the message it answers, so nobody without the key can fake a "done". The other answers are refused, busy and unknown.',
 '<b>No answer?</b> The TX tries again, up to five times. Each try looks different on air, and the RX still only acts once.',
 '<b>It never says "failed".</b> The answer might be the part that got lost, so it says "No answer. It may have worked".',
 '<b>Bytes are chained.</b> Each one\'s pattern depends on all the bytes before it, so nobody can swap, drop or add one.']: y=para('&bull;&nbsp; '+t,M+6,y-6,CW-6,12)
y=para('<b>What the simulation says</b>',M,y-14,CW,14)-6
for i,r in enumerate([('Tone strength','Command and answer, first try','Within 5 tries'),('3 dB (very weak)','75 in 100','More than 99 in 100'),('4 dB (weak)','99 in 100','All of them')]):
    if i==0: c.setFillColor(C('#e3e8ee')); c.rect(M,y-23,CW,23,fill=1,stroke=0)
    c.setStrokeColor(LINE); c.setLineWidth(.6); c.line(M,y-23,W-M,y-23)
    for k,xx in enumerate((10,150,375)): txt(M+xx,y-16,r[k],11.5,INK,i==0)
    y-=23
y=para('1,000 bytes sent at 5 dB were all read right. At 2 dB many were "not sure", but none were read wrong. It treats each try as a fresh chance, which real life doesn\'t. Not a radio test. Full rules: docs/PROTOCOL.md.',M,y-8,CW,10.5,MUT); print('talk',y)

def tl(y,name,blocks,U,x0=M+62,h=34):
    """Blocks on a time line. blocks: (start ms, text, fill, colour). U = points per ms."""
    txt(M,y+h/2-4,name,11.5,INK,True)
    for at,t,f,k in blocks: c.setFillColor(f); c.roundRect(x0+at*U+1,y,140*U-2,h,4,fill=1,stroke=0); txt(x0+at*U+70*U,y+h/2-4,t,9.5 if len(t)>9 and U<.8 else 11.5,k,True,'c')
def ticks(y,ms,U,x0=M+62,top=0):
    c.setStrokeColor(LINE); c.setLineWidth(.8)
    for m_,l in ms: c.setDash(2,2); c.line(x0+m_*U,y+12,x0+m_*U,top); c.setDash(); txt(x0+m_*U,y,l,10,MUT,al='c')
GR=C('#e3e8ee')
y=page('A command, step by step','You press "open". Time runs left to right. Every box is one symbol, and the whole thing takes less than half a second.')
y-=16; U=.98; top=y
ticks(top-152,[(0,'0'),(140,'0.14'),(280,'0.28'),(430,'0.43 s')],U,top=top)
tl(top-38,'TX sends',[(0,'listen up',GOL,GO),(140,'open',GOL,GO)],U)
tl(top-80,'RX checks',[(0,'3 patterns',GR,INK),(140,'10,240 patterns',GR,INK)],U)
tl(top-122,'RX sends',[(290,'done',BLUL,BLU)],U)
y=top-172
def step(y,n,t,b_):
    c.setFillColor(GO); c.circle(M+11,y-12,11,fill=1,stroke=0); txt(M+11,y-16,str(n),12.5,C('#ffffff'),True,'c'); return min(para(f'<b>{t}</b> {b_}',M+32,y-3,CW-32,12.5),y-24)-7
y=step(y,1,'Listen up.','The RX is always listening for this, and only this. It checks 3 patterns: one for this time slot, and one either side in case the clocks are a bit out. When one fits, it knows exactly when the next symbol starts.')
y=step(y,2,'The byte.','Now it knows where to look, it can check a lot more. It works out what the 64 pips would look like for every byte, then sees which one fits. Byte 1 fits, and byte 1 is "open".')
y=step(y,3,'Act and answer.','The output switches. The RX sends "done", which is a pattern of its own.')
y=step(y,4,'The TX hears it.','The light goes green. If it hears nothing, it starts again from step 1.')
y=para('<b>The RX doesn\'t store patterns.</b> It works them out fresh for each time slot, from the key, the time and the byte.',M,y-6,CW,12.5)
y=para('<b>Why 10,240?</b> The byte could be any of 256, and it could be the last one or not. It could also be any of the next 4 message numbers and any of 5 tries, and every one of those looks different: 256 x 2 x 4 x 5.',M,y-8,CW,12.5)
y=para('<b>After the first byte it gets easy.</b> The message number and the try are settled by then, so each byte after that is only 512.',M,y-8,CW,12.5)
y=para('<b>Can the chip keep up?</b> We ran the code on an emulated S3. It fits, but only just: about 84% of the chip while listening, and up to 94% while reading. That includes the work of catching the radio signal. It hasn\'t been tried on a real board. See docs/S3-SPEED.md.',M,y-8,CW,12.5); print('step',y)

y=page('Bytes underneath, names on top','LoRat carries bytes and doesn\'t care what they mean. Commands are just names for some of them, so anyone can add more.')
y-=14; h=36
for i,(t,b_,f,k) in enumerate([('Names','"open", "pump on", "temperature"',C('#ffffff'),INK),('Bytes','1, 128, 32',GR,INK),('Signal','64 pips for each byte, with the security baked in',GOL,GO)]):
    c.setFillColor(f); c.setStrokeColor(LINE); c.setLineWidth(.8); c.roundRect(M,y-h,CW,h,5,fill=1,stroke=1); txt(M+14,y-22.5,t,13,k,True); txt(M+100,y-22,b_,12,INK); y-=h+5
y=para('The names live in the app and on the boards. Adding one never touches the radio or the security.',M,y-1,CW,12,MUT)
y=para('<b>The first byte says what kind of message it is</b>',M,y-10,CW,14)-7
for i,r in enumerate([('First byte','Name','What follows'),('0','Raw data: anything you like','Up to 63 bytes'),('1 to 5','open, close, stop, on, off','Nothing'),('32 to 34','temperature, humidity, vibration','2 bytes'),('64','text','Up to 63 bytes'),('128 to 239','Yours: 112 names you set in the app','Nothing, or up to 63 bytes'),('240 to 244','ping, signal, status, time, dummy','See page 14'),('The rest','Spare, for later','')]):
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
y=para('<b>How 21.5 becomes "0, 215".</b> It\'s sent in tenths, so 21.5 is 215. One byte only goes up to 255, so readings use two, which gives 65,536 values.',M,y-2,CW,12)
y=para('<b>If a board doesn\'t know a byte,</b> it answers "unknown" and does nothing. So old boards cope when new names are added. The list is public, and still a proposal.',M,y-6,CW,12); print('bytes',y)

def side(x,w,y,name,items,mid,out,f,k,pips,col):
    """One column: what goes in, the mixer, the pattern that comes out."""
    txt(x+w/2,y-13,name,14,k,True,'c'); y-=22
    for t,v,ok in items:
        c.setFillColor(BADL if not ok else GR if f==BADL else f); c.roundRect(x,y-24,w,24,5,fill=1,stroke=0); txt(x+9,y-16.5,t,11,INK,True); txt(x+w-9,y-16.5,v,11,BAD if not ok else INK if f==BADL else k,al='r'); y-=28
    arrow(x+w/2,y+2,y-14); y-=16; c.setFillColor(GR); c.roundRect(x,y-26,w,26,5,fill=1,stroke=0); txt(x+w/2,y-17.5,mid,11.5,INK,True,'c'); y-=28
    arrow(x+w/2,y,y-16); y-=18; grid(x,y-118,w,118,pips,col,2.8,axes=False); txt(x+w/2,y-133,out,11.5,k,True,'c'); return y-140
y=page('Two boards, one secret','Pairing gives both boards the same key. After that the key never goes over the air. Each board works out the pattern for itself.')
y-=12; w3=(CW-36)/3
its=lambda v,ok:[('Key',v,ok),('Time','slot 1000',1),('Command','open gate',1)]
side(M,w3,y,'TX',its('the secret',1),'HMAC','sends this',GOL,GO,A,GO)
side(M+w3+18,w3,y,'RX',its('the secret',1),'HMAC','expects this',GOL,GO,A,GO)
y=side(M+2*(w3+18),w3,y,'A stranger',its('a guess',0),'HMAC','sends this',BADL,BAD,pat(b'some-other-key','open gate',1000),BAD)
y=para('<b>TX and RX match, so it\'s real.</b> They never compare keys. They compare patterns, and only the same key gives the same pattern. The stranger knows the time, the command and how LoRat works. Without the key it\'s no use.',M,y-6,CW,12.5)
y=para('<b>The same signal, seen two ways</b>',M,y-12,CW,14)-8; hw=(CW-22)/2
rs=random.Random(11); nz=[(i,q) for i,q in ((rs.randrange(64),rs.randrange(128)) for _ in range(26)) if abs(q-A[i])>5]
grid(M,y-124,hw,124,A,GO,3,rings=A,noise=nz,axes=False); grid(M+hw+22,y-124,hw,124,A,C('#a9b3bd'),3,noise=nz,axes=False)
txt(M+hw/2,y-139,'With the key: every dot is where it should be',10.5,GO,True,'c'); txt(M+hw+22+hw/2,y-139,'Without it: scattered dots',10.5,MUT,True,'c')
y=para('A stranger can see that something was sent. They can\'t tell what it said, or work back from the dots to the key.',M,y-146,CW,12,MUT); print('two',y)

y=page('One wrong ingredient spoils it','Six things go into every command. Change any one and all 64 dots move, so the RX doesn\'t recognise it.')
y-=16; cols=['key','from, to','time','number','random','command']; lx=126; cw_=(CW-lx-70)/6
for i,t in enumerate(cols): txt(M+lx+i*cw_+cw_/2,y-10,t,10.5,MUT,True,'c')
y-=18
for t,bad in [('Your real press',[]),('A guessed key',[0]),('Sent back at you',[1]),('A late recording',[2]),('A quick recording',[3]),('From before a power cut',[4]),('Changed to "close"',[5])]:
    c.setFillColor(C('#ffffff')); P=Paragraph(t,ParagraphStyle('r',fontName='Helvetica-Bold',fontSize=11.5,leading=13.5,textColor=INK)); P.wrap(lx-8,90); P.drawOn(c,M,y-16-P.height/2)
    for i in range(6):
        ok=i not in bad; xx=M+lx+i*cw_; c.setFillColor(GOL if ok else BADL); c.roundRect(xx+2,y-30,cw_-4,28,5,fill=1,stroke=0); mx,my=xx+cw_/2,y-16; c.setLineWidth(2.4)
        if ok: c.setStrokeColor(GO); c.line(mx-6,my,mx-1.5,my-5); c.line(mx-1.5,my-5,mx+7,my+6)
        else: c.setStrokeColor(BAD); c.line(mx-5,my-5,mx+5,my+5); c.line(mx-5,my+5,mx+5,my-5)
    txt(W-M,y-20,'works' if not bad else 'ignored',12,GO if not bad else BAD,True,'r'); y-=35
y-=2
for a_,b_ in [('Key.','The secret. Each pair of boards has its own, so losing one doesn\'t give away the rest.'),('From, to.','Which board sent it and which it\'s for, so a message can\'t be bounced back or sent to another board.'),('Time.','The 10-second slot. This is what makes recordings go stale.'),('Number.','Goes up with each message in a slot. The RX won\'t act on the same number twice.'),('Random.','Picked by the RX each time it powers up. It isn\'t secret. It makes everything from before the power cut useless.'),('Command.','What to do. "Open" and "close" have nothing in common on air.')]:
    y=para(f'<b>{a_}</b> {b_}',M,y-5,CW,12)
y=para('<b>It\'s one check, not six.</b> The RX doesn\'t test them in turn. They\'re all mixed together before anything is sent, so the pattern either fits or it doesn\'t. An attacker never finds out which part was wrong.',M,y-11,CW,12.5)
y=para('<b>What it all rests on.</b> The key. If someone gets the key out of a board, they can do anything that board can. That\'s why the boards need locking as well as the radio.',M,y-8,CW,12.5); print('six',y)

y=page('Stopping recordings','A recording is the one trick that doesn\'t need the key. Someone tapes the tones and plays them back. Here\'s what stops it.')
def tape(x,y):
    c.setFillColor(BAD); c.roundRect(x-16,y-11,32,22,4,fill=1,stroke=0); c.setFillColor(C('#ffffff')); c.circle(x-7,y,4,fill=1,stroke=0); c.circle(x+7,y,4,fill=1,stroke=0)
y-=14
for i,(t,a_,b_,body) in enumerate([
 ('Played back later','pattern for 5:00:00','RX wants 5:00:30','<b>The time has moved on.</b> The pattern changes with every time slot, and 10 seconds is the plan. The RX takes the slot before and after as well, so a recording is dead within about 30 seconds.'),
 ('Played back straight away','message 7','already done 7','<b>The RX remembers.</b> It keeps the number of the last message it used, not the recording itself. The same number again gets the same answer, but nothing moves.'),
 ('Played back after a power cut','old random number','new random number','<b>A fresh start.</b> A power cut wipes the RX\'s memory. So when it wakes, it picks a new random number and sends it out. The TX answers with the time, and that number is baked into every pattern from then on. Old recordings have the old one, so they don\'t fit. The number isn\'t secret. Without the key it\'s no use to anyone.')]):
    hh=(118,118,148)[i]; frame(M,y-hh,CW,hh,C('#ffffff')); c.setFillColor(GO); c.circle(M+20,y-20,11,fill=1,stroke=0); txt(M+20,y-24,str(i+1),12.5,C('#ffffff'),True,'c'); txt(M+38,y-25,t,14,b=True)
    yy=y-64; tape(M+32,yy); arr(M+54,yy,M+178,yy,BAD); txt(M+113,yy+8,a_,10.5,BAD,True,'c'); c.setStrokeColor(BAD); c.setLineWidth(3); q=M+192; c.line(q-5,yy-5,q+5,yy+5); c.line(q-5,yy+5,q+5,yy-5); txt(M+113,yy-22,b_,10.5,GO,True,'c')
    para(body,M+214,y-34,CW-226,11.5,lead=15.5); y-=hh+10
y=para('<b>Waking up.</b> Until the RX has the time back, it refuses everything. Getting it back takes about 1.3 seconds once both boards are listening. If the TX was asleep, the first press takes a few seconds longer.',M,y-4,CW,12.5)
y=para('<b>Still open</b>',M,y-11,CW,14)
for t in ['<b>A recording the RX never heard.</b> If someone blocks the RX while they tape the command, they can play it back until its time slot runs out, unless a newer message got through first. Short slots limit it. It isn\'t solved.',
 '<b>Speed.</b> A plain S3 can just keep up, by our estimate. It hasn\'t been tried on a real board.',
 '<b>A second opinion.</b> The security needs checking by someone outside the project before it opens anything real.']: y=para('&bull;&nbsp; '+t,M+6,y-4,CW-6,12)
print('replay',y)

y=page('Built-in tools','Like ping and a network scan, but every question and answer needs the key. These come with every board, on top of your own names.')
y-=14
for i,(t,ti,body) in enumerate([
 ('Ping','0.43 s','"Are you there?" "Yes." It shows how many tries it took.'),
 ('Signal','0.71 s','The RX sends back how strong it heard you, in dBm and above the noise. The TX measures the answer too.'),
 ('Status','0.57 s','Battery, health, restarts, and if the output is on or off. Use it after "No answer. It may have worked".'),
 ('Time','0.71 s','The board that asks gets its clock corrected. The answer has to land at the exact moment it\'s expected, so a held-back recording can\'t put the clock wrong.'),
 ('Roll call','0.43 s a board','Asks each paired board in turn, and lists who answered and who\'s missing.'),
 ('Dummy','off to start with','A fake message, so nobody can tell when you really press. The other board knows it\'s a dummy, answers and does nothing. Send one every 5 seconds to every 24 hours, on average. It starts at 5 minutes.')]):
    p=Paragraph(body,ParagraphStyle('b',fontName='Helvetica',fontSize=12,leading=17,textColor=INK)); h_=max(46,p.wrap(CW-160,900)[1]+18)
    c.setFillColor(GOL); c.roundRect(M,y-h_,132,h_,6,fill=1,stroke=0); txt(M+12,y-h_/2+3,t,14,GO,True); txt(M+12,y-h_/2-13,ti,11,INK); p.drawOn(c,M+148,y-h_/2-p.height/2); y-=h_+9
y=para('<b>A roll call</b>',M,y-8,CW,14)-10
bw=(CW-36)/4
for i,(n_,s_,ok) in enumerate([('Shed','-61 dBm',1),('Pump','-88 dBm',1),('Tank','no answer',0),('Lights','-73 dBm',1)]):
    x=M+i*(bw+12); c.setFillColor(GOL if ok else BADL); c.roundRect(x,y-46,bw,46,6,fill=1,stroke=0); txt(x+bw/2,y-19,n_,13,GO if ok else BAD,True,'c'); txt(x+bw/2,y-36,s_,11,INK,al='c')
y=para('An example with made-up numbers. Who answered is baked into the answer, so it can\'t be faked.',M,y-52,CW,10.5,MUT)
y=para('<b>It only finds boards you\'ve paired.</b> It can\'t discover strangers. The other side of that: strangers can\'t use it to map your network.',M,y-10,CW,12.5)
y=para('<b>Fine steps aren\'t the same as exact.</b> Signal is sent in 1 dB steps, but nobody has checked how far out an S3 is. It\'s good for comparing one spot with another.',M,y-8,CW,12.5)
y=para('<b>Not like IPv4:</b> no network addresses, no ports, and nothing is passed along from board to board. Boards talk straight to the ones they\'re paired with.',M,y-8,CW,12.5); print('tools',y)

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
y=para('<b>What it costs.</b> Both can carry any data, but LoRat is slow: about 7 bytes a second. It\'s made for commands, readings and short messages, not files.',M,y-8,CW,12.5)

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
x,b=panel(1,'Reliability',f'Something noisy sits on a fifth of the frequencies. {sum(38<=q<=62 for q in A)} pips are wiped out, but {64-sum(38<=q<=62 for q in A)} of the 64 still get through. That\'s plenty, so the RX still gets it. LoRa handles interference well too, so this one is about matching it.')
gx,gy,gw2,gh2=x+14,b+20,pw-28,100; wiped=[(38,62)]
hit=[any(lo<=q<=hi for lo,hi in wiped) for q in A]
grid(gx,gy,gw2,gh2,[None if z else q for z,q in zip(hit,A)],GO,3.4,axes=False)
c.setFillColor(BADL); c.rect(gx,gy+38/128*gh2,gw2,25/128*gh2,fill=1,stroke=0); c.setFillColor(BAD)
for i,(z,q) in enumerate(zip(hit,A)):
    if z: c.roundRect(gx+i*gw2/64+.5,gy+(q+.5)/128*gh2-1.7,gw2/64-1,3.4,1,fill=1,stroke=0)
c.setFillColor(BADL); c.rect(gx,b+5,12,8,fill=1,stroke=0); txt(gx+17,b+5.5,'interference, and the pips it wipes out',10,BAD)
lost=sum(hit)
x,b=panel(2,'Security','Someone records "open gate" and plays it back. The time slot has moved on, so the RX is listening for a different tune and nothing happens. Without the key they can\'t make a new one either.')
remote(x+30,b+88); gate(x+pw-44,b+88,GO,True); arr(x+48,b+88,x+pw-76,b+88,GO); txt(x+pw/2-8,b+95,'tune 1000',11,GO,True,'c')
c.setFillColor(BAD); c.roundRect(x+15,b+12,32,22,4,fill=1,stroke=0); c.setFillColor(C('#ffffff')); c.circle(x+24,b+23,4,fill=1,stroke=0); c.circle(x+38,b+23,4,fill=1,stroke=0)
arr(x+30,b+66,x+30,b+38,BAD,1.2,(3,2)); txt(x+37,b+50,'recorded',10,BAD); arr(x+52,b+23,x+pw-92,b+23,BAD); txt(x+pw/2-10,b+30,'tune 1000',11,BAD,True,'c'); gate(x+pw-44,b+23); 
c.setStrokeColor(BAD); c.setLineWidth(3); q=x+pw-82; c.line(q-5,b+18,q+5,b+28); c.line(q-5,b+28,q+5,b+18); txt(x+pw-44,b+50,'wants 1001',10,MUT,al='c')
x,b=panel(3,'Confirmation','The RX answers with a tune of its own that says "done". No answer, and the TX tries again, up to five times. You find out either way, instead of sending and hoping.')
remote(x+30,b+70); gate(x+pw-44,b+70,GO,True); arr(x+48,b+82,x+pw-74,b+82,GO); txt(x+pw/2-8,b+89,'open',11.5,GO,True,'c'); arr(x+pw-74,b+58,x+48,b+58,BLU); txt(x+pw/2-8,b+43,'done',11.5,BLU,True,'c')
c.setFillColor(GOL); c.roundRect(x+14,b+8,pw-28,22,5,fill=1,stroke=0); txt(x+pw/2,b+15,'TX light goes green',11,GO,True,'c')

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
y=para('<b>Why it can.</b> Not magic: it says far less. The LoRa bars carry a 12 to 16 byte message. The LoRat bars are for a single symbol, picking one of about ten commands.',M,y-7,CW,12.5)
y=para('<b>The catch.</b> This compares the signals, not the boards. A plain S3 is stuck at 2.4 GHz, which costs about 8 dB against 915, and its sending power this way is unknown. It could easily lose to a real LoRa board. The LR2021 at 915 MHz is the fair fight.',M,y-7,CW,12.5)
y=para('Sums: 64 tones added up without phase, 99 in 100 heard, one false opening per 100 years, searching 10 commands and 18 kHz of crystal error. LoRa limits are the usual -7.5, -12.5 and -20 dB at 125 kHz. A first simulation put 1 ms pips at 9 dB, inside the bar. Not a radio test.',M,y-8,CW,10,MUT)
print('range',y)

y=page('Scoreboard, and what could sink it','LoRa is very good. This is where each one should come out ahead, if the tests agree.')
y-=12; cx=[0,120,310]; rows=[('','LoRa','LoRat (the plan)',0),('Any kind of data','Yes, that\'s what it\'s for','Yes, but only about 7 bytes a second',1),('Proven','Millions of devices','Nothing sent yet',1),('Range','Kilometres in the open','Could match it at 915 MHz, less on a plain S3',0),('Interference','Handles it well','Handles it well: tones can be lost',0),('Security','Added on top (LoRaWAN has it, plain LoRa doesn\'t)','Built into the signal',2),('Hard to spot','No, the sweep is easy to see','Harder without the key',2),('Confirmation','Possible, but often skipped to save airtime','Every command gets an answer',2),('Time on air','0.05 to 1.2 seconds','0.06 to 1 second, each way',0)]
for i,(a_,b_,d_,win) in enumerate(rows):
    P=lambda t,b=False,k=INK:Paragraph(t,ParagraphStyle('q',fontName='Helvetica-Bold' if b else 'Helvetica',fontSize=11.5,leading=15,textColor=k))
    p=[P(a_,True),P(b_,i==0,BLU if i==0 else INK),P(d_,i==0,GO if i==0 else INK)]; ws=(112,178,CW-318); h=max(q.wrap(w_,900)[1] for q,w_ in zip(p,ws))+11
    if win==1: c.setFillColor(BLUL); c.rect(M+cx[1]-6,y-h,186,h,fill=1,stroke=0)
    if win==2: c.setFillColor(GOL); c.rect(M+cx[2]-6,y-h,CW-304,h,fill=1,stroke=0)
    for q,xx in zip(p,cx): q.drawOn(c,M+xx,y-5.5-q.height)
    y-=h; c.setStrokeColor(LINE); c.setLineWidth(.6); c.line(M,y,W-M,y)
txt(M,y-14,'Shaded = should win that row.',10,MUT); y-=22
y=para('<b>Targets to earn "better than LoRa"</b>',M,y-10,CW,15)-4
for t in ['<b>False openings:</b> fewer than one in 100 years.','<b>Heard first time:</b> 99 in 100 at the edge of range, then retries.','<b>Press to "done":</b> under a second. The protocol takes 0.43 seconds there and back on the S3, on paper.','<b>Side by side:</b> same boards, same power, same spot as LoRa.']: y=para('&bull;&nbsp; '+t,M+6,y-3,CW-6,12)
y=para('<b>What could sink it</b>',M,y-13,CW,15)-4
for t in ['<b>Flooding.</b> If someone blasts every frequency, or even a third of them, a simple RX is fooled. The fix: rank the 128 spots by loudness for each pip and see where the expected one comes. Without the key that\'s always pure luck. It held in simulation.','<b>Jamming.</b> Enough noise blocks any radio, this one included. It should fail shut, and say so.','<b>Lost clocks.</b> No time, no tune. Page 13 has a way to get back in step. It needs checking.']: y=para('&bull;&nbsp; '+t,M+6,y-3,CW-6,12)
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
('Hardware','A plain ESP32-S3 at each end. No extra radio chip. A second board, on page 21, is being looked into as well.','Agreed'),
('Where it fits','A clone of Ratcomms, app and firmware, with LoRat as its only link.','Agreed'),
('Speed','About 0.3 seconds from press to action, and 0.43 to the answer.','Starting'),
('Range','Beat ESP-NOW long range in the same spot. Measure that first, with a walk test outside.','Open')])
y=head('The signal',y)
y=table(y,[('Pips','64 make a symbol. 1 ms each in the sums. The S3\'s steps make it 2.2 ms, so 140 ms a symbol.','Starting'),
('Frequency spots','128. Spaced 1 kHz apart in the sums, about 458 Hz on the S3.','Starting'),
('Band','Everything stays inside 2400 to 2483.5 MHz. Which part of it is still to pick.','Agreed'),
('Pattern','HMAC-SHA256 of key, message and time slot, mod 128. One symbol carries one byte.','Starting'),
('Transmit power','The S3 can make its own waveforms, but how much power that gives isn\'t measured yet. The evidence so far looks good.','Open')])
y=head('The receiver',y)
y=table(y,[('Listening window','250,000 samples a second. Shown working on ESP32s, but sent to a PC to be worked out.','Starting'),
('Crystal error','Up to about 48 kHz between two boards (10 parts per million each). The receiver must search for it.','Starting'),
('On-board detection','Works in code, and just fits an S3 on paper.','Open')])
print('p5',y)
y=page('Rules, limits and build order','What has to be true before this goes anywhere near a real gate.')
y=head('Security rules',y+4)
y=table(y,[('Keys','Every device gets its own key. The key is never sent.','Starting'),
('Replays','Each message number is used once, and old time slots are ignored. Fresh random number after a power cut.','Starting'),
('Commands','Say what state to be in ("open"), never "swap". Hearing it twice then does no harm.','Starting'),
('Time slot length','10 seconds proposed. Short is safer, long is more forgiving.','Open'),
('Pass mark','Rank each expected spot by loudness, add up 64 scores. Set for one false opening in 100 years.','Starting')])
y=head('Known limits',y)
for t in ["<b>One radio, one job.</b> While it does LoRat it can't do ESP-NOW, Wi-Fi or Bluetooth, so a board has to switch or be a spare.",'<b>It needs the time.</b> A board that has lost its clock can\'t work out the tune.',"<b>It could hurt a board.</b> One of the projects this builds on warns it may change the radio for good. Use spares."]:
    y=para('&bull;&nbsp; '+t,M+6,y-4,CW-6,12)
y=head('Build order, and what counts as a pass',y)
for i,(a,b) in enumerate([('Walk test ESP-NOW outside, and measure the S3\'s tone','A distance to beat, and a strong enough tone.'),('Simulate it','False openings low enough to trust. First pass done, code in the repo.'),('One tone from an S3','It stays in the band, checked with an SDR that reaches 2.4 GHz.'),('Fixed pattern, S3 to S3','The second board finds the pips by itself.'),('The real protocol','Right key works. Wrong key and old recordings never do.'),('Range test','3 times ESP-NOW outside, twice indoors. If not, the LR2021 is next.')]):
    y=para(f'<b>{i+1}. {a}.</b> {b}',M,y-5,CW,12)
y=head('Other radio chips looked at',y)
for t in ['<b>SX1262</b> (in the Heltec boards), <b>SX1276, SX1278, nRF52840:</b> no raw access found.','<b>LR1121:</b> listens raw, and can play a changing tone, but how clean that tone is isn\'t settled.','<b>AT86RF215:</b> made for raw signals, but harder to build with.']:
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
