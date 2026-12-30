"""Arrange scanned twigs and leaves into whole branches for eight kinds of trees, and paint their bark.

Every tile grows from its bottom centre to the top. A tree card shows one branch some two metres long,
so a single scanned twig stretched over it would look like a toy.
"""
from concurrent.futures import ProcessPoolExecutor
from dataclasses import dataclass
from pathlib import Path
import math
import os
import random
import sys
# One thread per worker. Otherwise every process reserves memory for all cores.
os.environ.setdefault('OPENBLAS_NUM_THREADS','1')
import numpy as np
from PIL import Image, ImageChops, ImageDraw
from scipy.ndimage import gaussian_filter, label, find_objects, zoom
from cutout import Bytes, Floats, bleed, linear, pyramid, sheet, write_dds

ROOT=Path(__file__).resolve().parents[1]
TILE, SCALE, COLUMNS, LEVELS=512, 2, 4, 7
SIZE=TILE*SCALE
KINDS=('spruce','fir','larch','arolla','pine','birch','maple','beech')
Colour=tuple[int,int,int]


@dataclass
class Sprite:
    colour: Image.Image
    normal: Image.Image
    # Where the stalk starts, as a share of the height from the bottom.
    foot: float=0.


def cut(name: str) -> list[Sprite]:
    folder=ROOT/'Assets/Leaves'
    alpha=np.asarray(Image.open(folder/f'{name}Alpha.jpg').convert('L'))
    colour=np.asarray(Image.open(folder/f'{name}.jpg').convert('RGB'))
    normal=np.asarray(Image.open(folder/f'{name}Normal.jpg').convert('RGB'))
    parts,_=label(alpha>90)
    out: list[Sprite]=[]
    for i,box in enumerate(find_objects(parts)):
        solid=parts[box]==i+1
        if solid.sum()<4000:
            continue
        rgb=bleed(colour[box].astype('f4'),solid).astype('u1')
        flat=bleed(normal[box].astype('f4'),solid).astype('u1')
        out.append(Sprite(Image.fromarray(np.dstack((rgb,np.where(solid,alpha[box],0).astype('u1')))),Image.fromarray(flat)))
    return out


def graded(s: Sprite, gain: tuple[float,float,float], flat: float=0.) -> Sprite:
    """Recolour a scan. flat pulls odd yellow or brown parts towards the mean colour."""
    v=np.asarray(s.colour).astype('f4')
    solid=v[...,3]>128
    mean=v[solid][:,:3].mean(0)
    light=v[...,:3].mean(2,keepdims=True)/mean.mean()
    v[...,:3]=(v[...,:3]*(1-flat)+mean*light*flat)*np.array(gain,'f4')
    return Sprite(Image.fromarray(np.clip(v,0,255).astype('u1')),s.normal,s.foot)


class Canvas:
    def __init__(self) -> None:
        self.colour=Image.new('RGBA',(SIZE,SIZE))
        self.normal=Image.new('RGB',(SIZE,SIZE),(128,128,255))
        self.draw=ImageDraw.Draw(self.colour)
        self.lines=ImageDraw.Draw(self.normal)

    def wood(self, a: tuple[float,float], b: tuple[float,float], width: float, tone: Colour, light: float) -> None:
        c=tuple(int(min(255,v*light)) for v in tone)
        w=max(1,int(round(width)))
        self.draw.line((*a,*b),fill=(*c,255),width=w)
        self.lines.line((*a,*b),fill=(128,128,255),width=w)

    def stamp(self, s: Sprite, at: tuple[float,float], turn: float, length: float, light: float, squash: float, tilt: tuple[float,float]) -> None:
        """Place a twig whose foot is at the given point. turn is clockwise from straight up."""
        w=max(3,int(s.colour.width/s.colour.height*length*squash))
        h=max(3,int(length))
        degrees=-math.degrees(turn)
        picture=s.colour.resize((w,h),Image.Resampling.BOX).rotate(degrees,expand=True,resample=Image.Resampling.BILINEAR)
        flat=np.asarray(s.normal.resize((w,h),Image.Resampling.BOX).rotate(degrees,expand=True,resample=Image.Resampling.BILINEAR,fillcolor=(128,128,255))).astype('f4')
        c, q=math.cos(-turn), math.sin(-turn)
        x, y=flat[...,0]-128, flat[...,1]-128
        turned=np.dstack((x*c-y*q+128+90*tilt[0],x*q+y*c+128+90*tilt[1],flat[...,2]))
        v=np.asarray(picture).astype('f4')
        v[...,:3]*=light
        picture=Image.fromarray(np.clip(v,0,255).astype('u1'))
        up=length*(.5-s.foot)
        spot=(int(at[0]+math.sin(turn)*up-picture.width/2),int(at[1]-math.cos(turn)*up-picture.height/2))
        # A cut edge would show as a straight line on the tree.
        if spot[0]<2 or spot[1]<2 or spot[0]+picture.width>SIZE-2 or spot[1]+picture.height>SIZE+40:
            return
        mask=picture.getchannel('A')
        # A soft shadow on whatever lies below keeps single twigs and leaves apart.
        fall=(spot[0]+int(SIZE*.006),spot[1]+int(SIZE*.010))
        size=(fall[0],fall[1],fall[0]+picture.width,fall[1]+picture.height)
        shade=ImageChops.multiply(mask.point(lambda v: int(v*.50)),self.colour.getchannel('A').crop(size))
        dark=Image.new('RGBA',picture.size,(8,12,6,255))
        dark.putalpha(shade)
        self.colour.paste(Image.alpha_composite(self.colour.crop(size),dark),fall)
        self.colour.paste(Image.alpha_composite(self.colour.crop((*spot,spot[0]+picture.width,spot[1]+picture.height)),picture),spot)
        self.normal.paste(Image.fromarray(np.clip(turned,0,255).astype('u1')),spot,mask)


def conifer(kind: str, folder: Path, rng: random.Random) -> Canvas:
    canvas=Canvas()
    name='Fir' if kind in ('spruce','fir') else 'Pine'
    twig=Sprite(Image.open(folder/f'{name}.png').convert('RGBA'),Image.open(folder/f'{name}Normal.png').convert('RGB'),.02)
    # The pine scan carries many dead needles.
    twig=graded(twig,{'spruce':(.84,.98,.94),'fir':(.76,.98,1.04),'arolla':(.72,1.16,.98),'pine':(.86,1.17,1.05)}[kind],0. if name=='Fir' else .62)
    bark={'spruce':(96,72,52),'fir':(110,98,84),'arolla':(98,84,70),'pine':(150,92,56)}[kind]
    # reach: half width. pairs: side shoots. size: twig length. spread: angle of the side shoots at the foot.
    reach,pairs,size,spread,step={'spruce':(.50,7,.092,1.02,.036),'fir':(.47,8,.086,1.20,.034),
                                  'arolla':(.42,7,.165,.80,.070),'pine':(.42,8,.190,.86,.105)}[kind]
    foot=(SIZE/2,SIZE*.995)
    shoots: list[tuple[float,float,float,float]]=[]
    for i in range(pairs):
        t=.06+.80*i/pairs
        for side in (-1,1):
            # Spruce and fir boughs run out into a point.
            shape=min(1,(t+.05)*4.5)*(1.04-t)**.85 if name=='Fir' else math.sin(math.pi*min(1,(t+.07)**.56))**.8
            length=SIZE*reach*max(.16,shape)*rng.uniform(.80,1.06)
            shoots.append((t+rng.uniform(-.02,.02),side*(spread-.42*t+rng.uniform(-.10,.10)),length,rng.random()))
    rng.shuffle(shoots)
    order=sorted(shoots,key=lambda v: v[3])
    bend=rng.uniform(-.05,.05)

    def axis(t: float) -> tuple[float,float]:
        return foot[0]+SIZE*bend*math.sin(t*3),foot[1]-SIZE*.93*t
    for i in range(16):
        canvas.wood(axis(i/16),axis((i+1)/16),SIZE*.013*(1-.85*i/16),bark,.75)
    bare=.42 if kind=='pine' else .18 if kind=='arolla' else 0.
    for k,(t,turn,length,_) in enumerate(order):
        deep=k/len(order)
        x,y=axis(t)
        n=max(3,int(length/(SIZE*step)))
        a=turn
        for j in range(n):
            u=(j+1)/n
            nx,ny=x+math.sin(a)*length/n,y-math.cos(a)*length/n
            canvas.wood((x,y),(nx,ny),SIZE*.0055*(1-.7*u),bark,.55+.4*deep)
            a-=turn*.32/n
            x,y=nx,ny
            if u<bare:
                continue
            light=(.50+.40*deep+.30*u)*rng.uniform(.82,1.18)
            for side in (-1,1):
                canvas.stamp(twig,(x,y),a+side*rng.uniform(.40,.90),SIZE*size*rng.uniform(.72,1.05)*(1.10-.45*u),light,1.,(side*.25+rng.uniform(-.2,.2),rng.uniform(-.2,.2)))
        canvas.stamp(twig,(x,y),a,SIZE*size*rng.uniform(.8,1.1),.98,1.,(0,rng.uniform(-.2,.2)))
    for j in range(20):
        t=.10+.82*j/20
        canvas.stamp(twig,axis(t),rng.choice((-1,1))*rng.uniform(.3,.9)*(1-t),SIZE*size*1.05,.9+.2*t,1.,(rng.uniform(-.3,.3),0))
    return canvas


def larch(rng: random.Random) -> Canvas:
    """Soft needles in small rosettes along bare golden twigs."""
    canvas=Canvas()
    foot=(SIZE/2,SIZE*.995)
    lines: list[tuple[float,float,float,float]]=[]
    for i in range(16):
        t=.08+.80*i/16
        for side in (-1,1):
            lines.append((t,side*rng.uniform(.62,1.15),SIZE*.47*max(.2,math.sin(math.pi*min(1,(t+.12)**.7))**.7)*rng.uniform(.7,1.05),rng.random()))
    lines.sort(key=lambda v: v[3])

    def rosette(x: float, y: float, light: float) -> None:
        tone=(rng.randint(74,96),rng.randint(102,120),rng.randint(50,64))
        phase=rng.uniform(0,6.28)
        n=rng.randint(13,18)
        for i in range(n):
            a=phase+6.283*i/n+rng.uniform(-.15,.15)
            r=SIZE*rng.uniform(.014,.024)
            gain=light*rng.uniform(.75,1.2)
            c=tuple(int(min(255,v*gain)) for v in tone)
            end=(x+math.cos(a)*r,y+math.sin(a)*r)
            canvas.draw.line((x,y,*end),fill=(*c,255),width=3)
            canvas.lines.line((x,y,*end),fill=(int(128+60*math.cos(a)),int(128-60*math.sin(a)),235),width=3)
    wood=(150,112,70)
    canvas.wood(foot,(foot[0],SIZE*.06),SIZE*.010,wood,.7)
    for k,(t,turn,length,_) in enumerate(lines):
        x,y,a=foot[0],foot[1]-SIZE*.92*t,turn
        n=max(5,int(length/(SIZE*.021)))
        light=.62+.45*k/len(lines)
        for j in range(n):
            nx,ny=x+math.sin(a)*length/n,y-math.cos(a)*length/n
            canvas.wood((x,y),(nx,ny),SIZE*.0045*(1-.6*j/n),wood,light)
            x,y=nx,ny
            a+=rng.uniform(-.09,.09)-turn*.25/n
            if 12<x<SIZE-12 and 12<y<SIZE-12:
                rosette(x+rng.uniform(-6,6),y+rng.uniform(-6,6),light+.15*j/n)
                if rng.random()<.45:
                    b=a+rng.choice((-1,1))*rng.uniform(.6,1.1)
                    for q in range(1,rng.randint(2,5)):
                        u,v=x+math.sin(b)*q*SIZE*.022,y-math.cos(b)*q*SIZE*.022
                        if 26<u<SIZE-26 and 26<v<SIZE-26:
                            canvas.wood((x,y),(u,v),2,wood,light)
                            rosette(u,v,light+.1)
    for j in range(34):
        rosette(foot[0]+rng.uniform(-9,9),SIZE*(.95-.87*j/34),1.02)
    return canvas


def leafy(kind: str, rng: random.Random) -> Canvas:
    canvas=Canvas()
    scans=cut(kind.capitalize())
    scans=[graded(s,{'birch':(.66,.72,.56),'maple':(.70,.68,.90),'beech':(.80,.78,.84)}[kind],.55 if kind=='maple' else .25) for s in scans]
    size,shoots,gap={'birch':(.062,34,.040),'maple':(.125,20,.085),'beech':(.082,28,.052)}[kind]
    wood={'birch':(86,58,46),'maple':(104,88,66),'beech':(96,82,68)}[kind]
    for s in scans:
        s.foot=.02
    foot=(SIZE/2,SIZE*.995)
    top=[(k,rng.random()) for k in range(shoots)]
    canvas.wood(foot,(foot[0],SIZE*.40),SIZE*.011,wood,.6)
    for k,_ in top:
        deep=k/shoots
        turn=rng.uniform(-1.25,1.25)*(1-.25*deep)
        x,y=foot[0],foot[1]-SIZE*rng.uniform(.02,.52)
        length=SIZE*rng.uniform(.34,.56)
        length=min(length,(SIZE*.47)/max(.05,abs(math.sin(turn))),(y-SIZE*.05)/max(.05,math.cos(turn)))
        a=turn*.7
        n=max(3,int(length/(SIZE*gap)))
        for j in range(n):
            u=(j+1)/n
            nx,ny=x+math.sin(a)*length/n,y-math.cos(a)*length/n
            canvas.wood((x,y),(nx,ny),SIZE*.0065*(1-.75*u),wood,.5+.4*deep)
            x,y=nx,ny
            a+=turn*.5/n+rng.uniform(-.10,.10)
            light=(.50+.42*deep+.28*u)*rng.uniform(.76,1.24)
            for side in (-1,1):
                if rng.random()<.12:
                    continue
                lean=(rng.uniform(-.45,.45),rng.uniform(-.45,.45))
                canvas.stamp(rng.choice(scans),(x,y),a+side*rng.uniform(.55,1.35),SIZE*size*rng.uniform(.70,1.12),light,rng.uniform(.55,1.),lean)
        canvas.stamp(rng.choice(scans),(x,y),a,SIZE*size*1.05,.92+.2*deep,.9,(0,0))
    return canvas


def tile(job: tuple[int,int,Path]) -> list[tuple[Bytes,Bytes]]:
    index,variant,folder=job
    kind=KINDS[index]
    rng=random.Random(900+index*7+variant)
    canvas=larch(rng) if kind=='larch' else leafy(kind,rng) if index>4 else conifer(kind,folder,rng)
    colour=np.asarray(canvas.colour).astype('f4')/255
    alpha=colour[...,3]
    alpha[:2]=0
    alpha[:,:2]=alpha[:,-2:]=0
    normal=np.asarray(canvas.normal).astype('f4')/127.5-1
    # Work at twice the size, then drop the largest copy.
    full=pyramid(linear(colour[...,:3]),normal,alpha,LEVELS+1,.07 if index<5 else .04)
    return full[1:]


def bark_strips(folder: Path) -> tuple[list[Bytes],list[Bytes]]:
    """Four barks side by side, each wraps around the trunk once: spruce, pine, birch, smooth grey."""
    w, h=256, 1024
    rng=np.random.default_rng(77)

    def scan(colour: Path, normal: Path) -> tuple[Floats,Floats]:
        c=np.asarray(Image.open(colour).convert('RGB').resize((w,h),Image.Resampling.LANCZOS)).astype('f4')/255
        n=np.asarray(Image.open(normal).convert('RGB').resize((w,h),Image.Resampling.LANCZOS)).astype('f4')/127.5-1
        return c,n

    def noise(size: tuple[float,float]) -> Floats:
        v=gaussian_filter(rng.random((h,w)),size,mode='wrap')
        return ((v-v.min())/(v.max()-v.min())).astype('f4')

    def relief(v: Floats, strength: float) -> Floats:
        gy,gx=(np.roll(v,-1,k)-np.roll(v,1,k) for k in (0,1))
        n=np.dstack((-gx*strength,gy*strength,np.ones_like(v)))
        return (n/np.linalg.norm(n,axis=2,keepdims=True)).astype('f4')
    spruce=scan(ROOT/'Assets/Serein/fir_tree_01_bark_diff.jpg',ROOT/'Assets/Serein/fir_tree_01_bark_nor_gl.jpg')
    pine=scan(folder/'Bark.png',folder/'BarkNormal.png')
    # Birch: chalky white, thin dark lines across and black rough scars.
    white=.80+.12*noise((26,7))+.05*noise((2,9))
    lines=np.clip((noise((1.1,11))-.63)*9,0,1)*np.clip((noise((40,16))-.32)*4,0,1)
    scars=np.clip((noise((15,17))*.72+noise((3,3))*.28-.66)*14,0,1)
    dark=np.maximum(lines*.72,scars)[...,None]
    birch=np.dstack((white,white*.965,white*.90))*(1-dark)+np.array([.13,.11,.10],'f4')*dark
    # Beech and maple: silver grey with pale lichen.
    grey=.42+.14*noise((30,12))+.10*noise((5,3))
    lichen=np.clip((noise((13,10))-.60)*7,0,1)[...,None]
    smooth=np.dstack((grey*1.02,grey,grey*.90))*(1-lichen*.45)+np.array([.62,.66,.55],'f4')*lichen*.45
    strips=[spruce,pine,(birch.astype('f4'),relief(gaussian_filter(1-dark[...,0],1.2,mode='wrap'),1.6)),(smooth.astype('f4'),relief(noise((5,3))+.5*noise((2,14)),5.))]
    tiles=[pyramid(linear(np.clip(c,0,1)),n,np.ones((h,w),'f4'),LEVELS) for c,n in strips]
    return sheet(tiles,4)


def main(folder: Path) -> None:
    jobs=[(k,v,folder) for k in range(len(KINDS)) for v in range(2)]
    with ProcessPoolExecutor(4) as pool:
        barks=pool.submit(bark_strips,folder)
        tiles=list(pool.map(tile,jobs))
        colour,normal=barks.result()
    write_dds(folder/'Barks.dds',colour,True)
    write_dds(folder/'BarkNormals.dds',normal,True)
    bark=colour[4]
    colour,normal=sheet(tiles,COLUMNS)
    write_dds(folder/'Boughs.dds',colour)
    write_dds(folder/'BoughNormals.dds',normal,True)
    # Tools/trees.py paints its distant views with these smaller copies.
    np.savez(folder/'Boughs.npz',leaf=colour[2],bark=bark)
    print('Boughs',len(jobs),'cover',[round(float(t[0][0][...,3].mean()/255),2) for t in tiles])


if __name__=='__main__':
    main(Path(sys.argv[1]))
