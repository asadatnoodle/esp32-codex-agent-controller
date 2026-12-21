"""Render the preview drawing commands to an animated GIF. Run make demo-gif."""
import io,json,re,base64
import numpy as np
from PIL import Image,ImageDraw,ImageFont,ImageFilter
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont
from pathlib import Path
scale=2
w,h=720,522
cx,cy=366,224
y,x=np.mgrid[:h*scale,:w*scale]/scale
u=x-cx;v=y-cy
r=np.hypot(u,v)
a=np.arctan2(v,u)
noise=np.random.default_rng(42).normal(0,1,r.shape)
base=234-0.033*x-.026*y+11*np.cos((x+y*.74)/125)+2.1*noise
for offset,blur,alpha in [(12,5,.54),(26,16,.32),(63,34,.26)]:
    dist=np.hypot(u-offset*.59,v-offset)-202
    base*=1-alpha/(1+np.exp(dist/blur))
base*=1-.36*np.exp(-((u-10)/30)**2)*(v<-150)
base=np.stack([base+5,base+2,base-4],axis=2)
def coat(cond,val,color=(1,1,1)):
    base[cond]=np.asarray(val)[cond][:,None]*np.array(color)
coat((abs(u)<13)&(v<-150),50-1.2*u+noise*4)
coat((abs(u)<36)&(v<-167)&(v>-221),47-0.44*u+np.exp(-((u+30)/4)**2)*40+noise)
coat(np.hypot(u,v-9)<204,97+34*np.cos(4*a+2)+25*np.cos(6*a)+noise*6+12*np.sin(x*3))
coat(r<204,166+40*np.sin(6*a+1)+22*np.cos(9*a)+12*np.cos(a)+noise*4,(1.03,1.015,1))
coat(r<201,174+43*np.sin(3*a-.3)+9*np.sin(7*a)+13*np.sin(7*r)+noise*7,(1.025,1.01,1))
coat(r<192,39+19*np.sin(2*a-.8)+10*np.cos(a)+noise*2)
coat(r<189,15+10*np.cos(2*a)+2*noise)
coat(r<182,5+3*np.cos(3*a))
desk=Image.fromarray(np.uint8(np.clip(base,0,255)))
# Keyboard at the edge of the desk
key=Image.new('RGBA',(780,810));d=ImageDraw.Draw(key)
d.rounded_rectangle((12,0,760,785),52,fill='#a5a6a6',outline='#555558',width=5)
d.rounded_rectangle((12,-8,760,775),52,fill='#d1d1d2',outline='#eeeeef',width=4)
for row in range(5):
 for col in range(3):
    right=728-175*col;bottom=735-168*row
    d.rounded_rectangle((right-163,bottom-154,right,bottom+4),17,fill='#131313')
    d.rounded_rectangle((right-159,bottom-153,right-4,bottom-3),16,fill='#2a2a2c',outline='#454548',width=2)
    if row==0 and col==0:d.polygon([(right-87,bottom-84),(right-68,bottom-73),(right-87,bottom-62)],fill='white')
key=key.rotate(14,expand=True,resample=Image.Resampling.BICUBIC)
offset=(-key.width+175,-key.height+755)
shadow=Image.new('L',desk.size);shadow.paste(key.getchannel('A'),(offset[0]+17,offset[1]+36))
desk.paste((31,28,25),mask=shadow.filter(ImageFilter.GaussianBlur(27)).point(lambda x:x*.43));desk.paste(key,offset,key)
desk=desk.resize((w,h),Image.Resampling.LANCZOS)
font=instantiateVariableFont(TTFont(io.BytesIO(base64.b64decode(re.search(r'woff2;base64,([^)]*)',Path('simulator/index.html').read_text())[1]))),{'wght':550})
font.flavor=None;buf=io.BytesIO();font.save(buf)
font=ImageFont.truetype(io.BytesIO(buf.getvalue()),20)
def ink(c):
    return (round((c>>11)*255/31),round((c>>5&63)*255/63),round((c&31)*255/31))
def screen(ops):
    im=Image.new('RGB',(720,720));d=ImageDraw.Draw(im)
    for name,*p in ops:
        if name=='pixel':
            x,y,c=p;d.rectangle((x*3,y*3,x*3+2,y*3+2),ink(c))
        elif name=='box':
            x,y,b,h,r,c,f=p;d.rounded_rectangle((x*3,y*3,(x+b)*3-1,(y+h)*3-1),r*3,fill=ink(c) if f else None,outline=ink(c),width=3)
        elif name=='dot':
            x,y,r,c,f=p;d.ellipse(((x-r)*3,(y-r)*3,(x+r)*3,(y+r)*3),fill=ink(c) if f else None,outline=ink(c),width=4)
        elif name=='line':
            x,y,xx,yy,b,c=p;d.line((x*3,y*3,xx*3,yy*3),fill=ink(c),width=round(b*3))
        elif name=='arc':
            x,y,r,i,start,end,c=p;d.arc(((x-r)*3,(y-r)*3,(x+r)*3,(y+r)*3),start+90,end+90,ink(c),3*(r-i))
    return im.resize((352,352),Image.Resampling.LANCZOS)
mask=Image.new('L',(352,352));ImageDraw.Draw(mask).ellipse((0,0,351,351),255)
frames=[];times=[]
for line in Path(".tools/record.jsonl").read_text().splitlines():
    delay,title,touch,ops=json.loads(line)
    frame=desk.copy();frame.paste(screen(ops),(cx-176,cy-176),mask)
    draw=ImageDraw.Draw(frame,'RGBA')
    draw.text((cx,473),title,font=font,anchor='mm',fill='#201f1d')
    if touch:
        xx,yy,r=touch;xx=cx+(xx-120)*352/240;yy=cy+(yy-120)*352/240
        draw.ellipse((xx-r,yy-r,xx+r,yy+r),fill=(255,255,255,90),outline='white',width=2)
    frames.append(frame);times.append(delay)
palette=Image.new('RGB',(w,h*10))
for i,f in enumerate([frames[0],frames[25],frames[40]]+[f for f,t in zip(frames,times) if t>1000][:7]):
    palette.paste(f,(0,h*i))
palette=palette.quantize(256)
frames=[f.quantize(palette=palette,dither=Image.Dither.NONE) for f in frames]
Path("docs").mkdir(exist_ok=True)
frames[0].save('docs/smart-attention.gif',save_all=True,append_images=frames[1:],duration=times,loop=0,disposal=1,optimize=True)
print(len(frames),sum(times),Path('docs/smart-attention.gif').stat().st_size)
