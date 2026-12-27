"""Generate Neon Rain artwork and CIF vector-quantized mip chains on Windows.
Needs Python, NumPy, Pillow, opencv-python and the Windows fonts used below.
The checked-in bank is sufficient for normal builds.
"""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont, ImageFilter
import numpy as np
import cv2, random
D=Path(__file__).resolve().parents[1]
rng=np.random.default_rng(173)
random.seed(17)
cv2.setRNGSeed(173)
cv2.setNumThreads(1)
ink='#080921';pink='#ff2460';cyan='#20ebff';gold='#ff9839';milk='#ffefd6'
colors=[cyan,pink,gold,'#af65ff']
Y,X=np.mgrid[:512,:512]/512.
r=np.hypot(X-.5,Y-.5)
def rgb(a):
 return Image.fromarray(np.clip(a,0,255).astype('uint8'))
def texture(i):
 im=Image.new('RGB',(512,512),ink)
 d=ImageDraw.Draw(im)
 def rect(*a):d.rectangle(a[:4],a[4])
 def txt(x,y,s,h,c,font='arialbd.ttf',stroke=0):
  f=ImageFont.truetype('C:/Windows/Fonts/'+font,h)
  d.text((x,y),s,fill=c,font=f,anchor='mm',stroke_width=stroke,stroke_fill=c)
 def jp(x,y,s,h,c):txt(x,y,s,h,c,'msyhbd.ttc')
 def bloom(strength=1):
  a=np.array(im,dtype=float)
  b=rgb(np.maximum(a-60,0))
  for w,k in [(5,.58),(19,.65),(44,.44)]:a+=strength*k*np.asarray(b.filter(ImageFilter.GaussianBlur(w)))
  return rgb(a)
 if i==0:
  a=np.zeros((512,512,3))
  for y,c in [(0,[5,5,25]),(.36,[34,22,87]),(.5,[188,50,135]),(.62,[253,100,90]),(1,[23,28,71])]:
   if y:
    mask=(Y>=last)&(Y<y)
    a[mask]=prev+(np.array(c)-prev)*((Y[mask]-last)/(y-last))[:,None]
   last=y;prev=np.array(c)
  for k in [8,16,32,64,128]:
   a+=cv2.resize(rng.normal(0,8,(k,k//4)),(512,512),interpolation=cv2.INTER_CUBIC)[:,:,None]
  return rgb(a)
 if i in (1,2,23):
  w,h=(32,32) if i==1 else (64,32) if i==2 else (32,64)
  for x in range(0,512,w):
   for y in range(0,512,h):
    rect(x,y,x+w-2,y+h-3,random.choice(['#161735','#11152e','#152044']))
    col=random.choice(([cyan,'#76adff',milk] if i==1 else [pink,gold,milk] if i==2 else ['#b3fbff',cyan,'#498dff']))
    if random.random()<.58:col=random.choice(['#212046','#322550','#15203e'])
    rect(x+4,y+4,x+w-5,y+h-10,col)
    for b in range(6,h-9,5):rect(x+4,y+b,x+w-5,y+b,'#15132d')
    rect(x+w//2,y+3,x+w//2+2,y+h-5,ink)
  for x in (0,245,501):rect(x,0,x+13,511,ink)
  if i!=1:
   for y in [2,253,505]:rect(0,y,512,y+4,pink if i==2 else cyan)
  return bloom(.68)
 if i==3:
  for x in range(0,512,128):
   rect(x+6,123,x+122,450,random.choice([gold,'#ff602f','#fa326b']))
   for y in range(203,460,64):
    for j in range(8):
     h=random.randrange(14,44)
     rect(x+8+j*14,y-h,x+18+j*14,y,random.choice([ink,'#863948','#573051']))
    rect(x,y,x+128,y+10,ink)
   rect(x+58,123,x+65,450,ink)
   rect(x+5,133,x+120,142,milk)
  rect(0,3,511,10,pink);rect(0,98,511,106,pink)
  jp(163,48,'深夜食堂',63,milk);txt(409,55,'24 H',58,gold,'impact.ttf')
  rect(0,461,511,470,cyan)
  return bloom(.67)
 if i==4:
  for j,name in enumerate(['電子街','夜行列車','未来都市','星空酒店']):
   x=64+j*128;c=colors[j]
   d.rounded_rectangle((x-54,6,x+54,505),21,fill='#101034',outline=c,width=6)
   for t,ch in enumerate(name):jp(x,72+t*106,ch,82,c)
   txt(x,465,['AKI','LINE','NOVA','HOTEL'][j],24,milk)
  return bloom()
 if i==5:
  grain=rng.normal(0,13,(512,512))
  a=np.zeros((512,512,3))+[20,20,43]+grain[:,:,None]
  for k in (8,32,128):
   a+=cv2.resize(rng.normal(0,9,(k,k//2)),(512,512),interpolation=cv2.INTER_CUBIC)[:,:,None]
  im=rgb(a);d=ImageDraw.Draw(im)
  for x in (12,496,251,258):rect(x,0,x+3,511,gold if 100<x<400 else '#8ebcdc')
  for x in [105,403]:rect(x,48,x+5,223,'#afb2ca')
  for j in range(220):
   x=random.randrange(512);y=random.randrange(512)
   rect(x,y,x+random.randrange(2,19),y,random.choice(['#595274','#425072',ink]))
  return im
 if i==6:
  f=np.maximum(0,1-r*2)**3
  return rgb((f*.74+.6*np.exp(-r*r*135))[:,:,None]*[255]*1*np.ones(3))
 if i==7:
  for j in range(4):
   x=j*128
   rect(x,0,x+125,511,'#212750')
   rect(x+7,72,x+119,338,ink)
   rect(x+15,88,x+110,312,'#95eaff')
   for b in range(5):
    rect(x+19+b*18,random.randrange(181,270),x+34+b*18,312,'#38336b')
  rect(0,23,511,42,milk);rect(0,370,511,410,pink);rect(0,465,511,469,cyan)
  txt(252,437,'N  0  7     /     E X P R E S S',23,milk)
  return bloom(.55)
 if i in (8,24):
  c=pink if i==8 else cyan
  for y in range(0,512,9):rect(0,y,511,y+1,'#272557')
  d.ellipse((78,12,434,368),fill=c)
  if i==8:
   d.polygon([(114,94),(205,144),(305,144),(398,94),(388,264),(345,312),(256,348),(168,312),(124,264)],ink)
   for x in (188,324):
    d.ellipse((x-32,190,x+32,253),fill=cyan);rect(x-6,188,x+6,254,ink)
    for y in (265,279,293):rect(x-49,y,x+49,y+3,milk)
   d.polygon([(241,252),(271,252),(256,266)],pink)
   jp(256,392,'電脳猫',70,milk);txt(256,468,'N E K O   /   9 9',34,pink)
  else:
   for y in range(120,352,28):rect(66,y,450,y+(y-80)//14,ink)
   d.polygon([(46,350),(186,160),(234,219),(300,110),(465,350)],ink)
   d.line([(46,350),(186,160),(234,219),(300,110),(465,350)],milk,7)
   txt(255,388,'AURORA',86,milk,'impact.ttf');jp(256,471,'北極光通信',38,cyan)
  return bloom(.76)
 if i==9:
  for y in range(0,512,128):
   rect(4,y+4,508,y+125,'#29274a')
   for x in range(15,490,18):rect(x,y+22,x+9,y+97,ink)
   rect(0,y+112,511,y+118,'#66658a')
  return im
 if i==10:
  rect(0,0,511,225,'#343567')
  for x in range(10,512,35):rect(x,10,x+8,220,'#515183')
  rect(4,258,507,332,pink);rect(25,274,486,303,milk)
  rect(190,372,315,453,gold);txt(253,417,'07-91',37,ink)
  return bloom()
 if i==11:
  rect(0,0,511,511,'black')
  txt(255,125,'S  O  L  S  T  I  C  E',31,cyan)
  txt(254,247,'NEON RAIN',106,milk,'impact.ttf')
  rect(30,319,481,326,pink);jp(255,380,'雨 の 都 市',46,pink)
  return bloom(.55)
 if i==14:
  a=np.zeros((512,512,3))
  t=(Y-.5)*1.3+.5
  for j in range(3):a[:,:,j]=(1-t)*[255,226,129][j]+t*[255,9,84][j]
  a[(r>.458)|((Y>.45)&((Y*17)%1<.065+.6*(Y-.45)))]=0
  return rgb(a)
 if i==12:
  g=rng.normal(126,13,(512,512));g[::64]-=40;g[:,::128]-=44
  return rgb(g[:,:,None]*np.ones(3))
 if i==25:
  g=cv2.resize(rng.random((400,18)),(512,512),interpolation=cv2.INTER_CUBIC)
  return rgb((np.maximum(g-.25,0)*np.exp(-((X-.5)*5)**2)*np.sin(Y*np.pi)**1.4)[:,:,None]*[255,255,255])
 if i==26:
  return rgb((np.maximum(1-abs(X-.5)*2,0)*Y**1.5)[:,:,None]*[250,255,255])
 c=[[40,118,155],[182,32,106],[184,93,28]][i%3]
 return rgb(85+(np.exp(-((X-.2-i%3*.3)**2*6+(Y-.24)**2*4)))[:,:,None]*c)


def pack(a):
 a=a.astype(np.uint16)
 return ((a[...,0]>>3)<<11|(a[...,1]>>2)<<5|a[...,2]>>3).astype('<u2').tobytes()
def aligned(buf,data):
 buf.extend(data)
 buf.extend(bytes(-len(buf)%8))
def generate():
 vq=bytearray()
 rgb565=bytearray()
 for i in range(27):
  im=texture(i)
  if i in (6,7,9,12,14,26):im=im.resize((256,256),Image.Resampling.LANCZOS)
  levels=[]
  while True:
   a=np.asarray(im)
   aligned(rgb565,pack(a))
   n=len(a)
   if n==1:a=np.tile(a,(2,2,1))
   levels.append(a.reshape(-1,2,len(a)//2,2,3).transpose(0,2,1,3,4).reshape(-1,12))
   if n==1:break
   im=im.resize((n//2,n//2),Image.Resampling.BOX)
  cv2.setRNGSeed(173+i) if i>=14 else None
  samples=np.concatenate(levels).astype('f')
  _,labels,book=cv2.kmeans(samples,256,None,(cv2.TERM_CRITERIA_MAX_ITER,10,0),1,cv2.KMEANS_PP_CENTERS)
  vq.extend(pack(book.round().reshape(-1,3)))
  pos=0
  for level in levels:
   aligned(vq,labels[pos:pos+len(level)].astype('u1').tobytes())
   pos+=len(level)
  print(i,len(vq),flush=True)
 bank=vq+rgb565
 assert len(bank)==17750664
 h=2166136261
 for b in bank:h=((h^b)*16777619)&0xffffffff
 (D/'assets/CITY.DAT').write_bytes(bank)
 (D/'src/cityhash.h').write_text('#define CITYHASH %du\n'%h)
if __name__=='__main__':generate()

