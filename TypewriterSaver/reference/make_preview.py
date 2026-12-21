from pathlib import Path
from PIL import Image,ImageDraw,ImageFont,ImageFilter
import math,time,json,argparse,random
from physics import Machine,DT,LIMIT,PITCH
W=H=480
FONT='/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf'
font=ImageFont.truetype(FONT,12);small=ImageFont.truetype(FONT,9);label=ImageFont.truetype(FONT,13)
def rect(d,xy,fill,outline=None,r=6):d.rounded_rectangle(tuple(round(i) for i in xy),r,fill=fill,outline=outline,width=1)
def rod(d,a,b,w=5):
 d.line((a,b),fill=(16,18,19),width=w+4);d.line((a,b),fill=(103,110,110),width=w);d.line((a,b),fill=(202,205,194),width=max(1,w//3))
BG=Image.new('RGB',(480,480));d=ImageDraw.Draw(BG)
for y in range(480):
 for x in range(480):
  z=max(0,1-math.hypot((x-240)/325,(y-235)/380));d.point((x,y),fill=(int(13+32*z),int(15+29*z),int(17+24*z)))
rect(d,(28,250,452,467),(18,23,24),(88,93,89),26);rect(d,(40,263,440,454),(35,40,39),(9,13,13),22)
for y in range(266,449):
 z=math.sin((y-266)/183*math.pi);d.line((46,y,434,y),fill=(int(24+13*z),int(28+15*z),int(28+13*z)))
PAPER=Image.new('RGB',(390,260),(229,216,184));pd=ImageDraw.Draw(PAPER);rng=random.Random(713)
for i in range(12000):
 x=rng.randrange(390);y=rng.randrange(260);z=rng.randrange(-13,10);pd.line((x,y,x+rng.randrange(1,4),y),fill=(229+z,216+z,184+z))
PAPER=PAPER.filter(ImageFilter.GaussianBlur(.35))
def frame(m):
 im=BG.copy();left=46-round((m.x/PITCH)*1.55);top=20-round((m.paper/.00423)*3);paper=PAPER.copy();p=ImageDraw.Draw(paper)
 for pg,row,col,ch,pressure,t in m.marks:
  if pg==m.page:
   k=int(85-65*pressure);p.text((28+col*11.5,65+row*14),ch,font=font,fill=(k,k-6,k-10))
 im.paste(paper,(left,top));d=ImageDraw.Draw(im)
 rect(d,(left-10,225,left+399,263),(20,23,22),(93,99,96),9)
 for y in range(229,259):
  k=int(24+48*math.sin(math.pi*(y-229)/30));d.line((left,y,left+389,y),fill=(k,k+3,k+2))
 for x in (left-13,left+401):
  d.ellipse((x-13,229,x+13,257),fill=(42,45,43),outline=(139,143,130),width=2)
  for i in range(0,360,20):
   a=math.radians(i);d.line((x+10*math.cos(a),243+10*math.sin(a),x+13*math.cos(a),243+13*math.sin(a)),fill=(91,92,81),width=2)
 rod(d,(27,263),(453,263),4);rect(d,(24,266,456,274),(57,61,57),(126,129,117),2)
 for i in range(21):
  x=63+i*17.7;end=(240+(x-240)*.27,313+abs(x-240)*.075);rod(d,(x,375-abs(x-240)*.12),end,3)
  rect(d,(end[0]-4,end[1]-3,end[0]+4,end[1]+4),(107,113,109),(163,169,159),2)
 for x in (101,379):
  d.ellipse((x-27,271,x+27,325),fill=(12,13,14),outline=(117,120,112),width=2);d.ellipse((x-20,278,x+20,318),fill=(43,34,32),outline=(65,66,61),width=2);d.ellipse((x-6,292,x+6,304),fill=(155,156,141),outline=(23,24,24))
 d.polygon([(102,294),(239,245),(379,294),(379,307),(239,258),(102,307)],fill=(36,22,25));d.line((102,294,239,245,379,294),fill=(112,53,52),width=2)
 if m.active:
  q=m.q[2]/LIMIT;pivot=(240+((ord(m.ch)%21)-10)*9,375);tip=(pivot[0]+(240-pivot[0])*q,375-129*math.sin(q*math.pi/2));rod(d,pivot,tip,8);rect(d,(tip[0]-8,tip[1]-6,tip[0]+8,tip[1]+6),(178,181,170),(24,26,26),2);d.text((tip[0]-4,tip[1]-6),m.ch,font=small,fill=(43,41,38))
 for j,letters in enumerate(('QWERTYUIOP','ASDFGHJKL','ZXCVBNM')):
  y=379+j*24;start=65+(10-len(letters))*15
  for i,c in enumerate(letters):
   x=start+i*38;dep=round(4*m.q[0]) if m.active and c==m.ch else 0;yy=y+dep
   d.ellipse((x-15,yy-9,x+15,yy+11),fill=(12,14,14),outline=(98,103,99),width=2);d.ellipse((x-12,yy-9,x+12,yy+7),fill=(38,41,39),outline=(188,188,166),width=1);d.text((x-3,yy-6),c,font=small,fill=(224,215,187))
 d.ellipse((407,210,435,234),fill=(100,76,41),outline=(201,168,91),width=2)
 ring=sum(math.exp(-8*(m.t-t))*math.sin(2*math.pi*27*(m.t-t)) for t in m.bells[-2:] if 0<=m.t-t<.6)
 rod(d,(448,246),(435+ring*3,223),3);rod(d,(left+381,239),(left+414-(12 if m.ret else 0),205),5)
 d.text((181,343),'NOCTURNE  1954',font=label,fill=(170,159,120));return im
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--out',type=Path,default=Path(__file__).parent);args=ap.parse_args();args.out.mkdir(parents=True,exist_ok=True);start=time.perf_counter();m=Machine();ims=[]
 for k in range(300):
  for _ in range(1600):m.step()
  ims.append(frame(m).quantize(colors=96,method=Image.Quantize.FASTOCTREE,dither=Image.Dither.NONE))
 ims[0].save(args.out/'typewriter.gif',save_all=True,append_images=ims[1:],duration=50,loop=0,optimize=True,disposal=1);frame(m).save(args.out/'typewriter.png');r=m.stats();r.update(frames=300,steps=480000,playback_speed=4,wall_seconds=time.perf_counter()-start,gif_bytes=(args.out/'typewriter.gif').stat().st_size);(args.out/'metrics.json').write_text(json.dumps(r,indent=2));print(json.dumps(r,indent=2))
if __name__=='__main__':main()
