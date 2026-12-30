"""Paint leafy sprays for four modelled shrubs, one fern frond and the geraniums of the window boxes. Each grows from the bottom centre of its tile."""
from pathlib import Path
import math
import random
import sys
from PIL import Image, ImageDraw, ImageEnhance

SIZE=1024
Colour=tuple[int,int,int]


def tint(c: Colour, light: float) -> Colour:
    r,g,b=(min(255,max(0,int(v*light))) for v in c)
    return r,g,b


def leaf(draw: ImageDraw.ImageDraw, x: float, y: float, turn: float, length: float, width: float, c: Colour) -> None:
    """A pointed oval with one lighter half, so single leaves stay readable up close."""
    dx,dy=math.sin(turn),-math.cos(turn)
    outline=[(t,w*width) for t,w in ((0,0),(.22,.34),(.5,.5),(.78,.33),(1,0))]
    for side,light in ((-1,.86),(1,1.12)):
        half=[(x+dx*length*t-dy*w*side,y+dy*length*t+dx*w*side) for t,w in outline]
        draw.polygon(half+[(x+dx*length*.5,y+dy*length*.5)],fill=tint(c,light))


def conifer(folder: Path, rng: random.Random) -> Image.Image:
    """Dwarf mountain pine from the scanned twig."""
    tile=Image.new('RGBA',(SIZE,SIZE))
    twig=Image.open(folder/'Pine.png').convert('RGBA')
    # The scan carries many dead needles. Dwarf pine by the road is a fresh dark green.
    r,g,b,a=twig.split()
    twig=Image.merge('RGBA',(r.point(lambda v:int(v*.90)),g.point(lambda v:min(255,int(v*1.19))),b.point(lambda v:int(v*.86)),a))
    for k in range(34):
        deep=k/34
        turn=rng.uniform(-78,78)
        reach=rng.uniform(.30,.55)*SIZE
        start=rng.uniform(.02,.44)*SIZE*(1-deep*.4)
        a=math.radians(turn)
        part=twig.resize((int(reach*.62),int(reach))).rotate(-turn,expand=True,resample=Image.Resampling.BICUBIC)
        part=ImageEnhance.Brightness(part).enhance(.55+.55*deep+rng.uniform(-.06,.06))
        x,y=SIZE/2+math.sin(a)*(start+reach/2),SIZE*.985-math.cos(a)*(start+reach/2)
        tile.alpha_composite(part,(int(min(max(x-part.width/2,0),SIZE-part.width)),int(min(max(y-part.height/2,0),SIZE-part.height))))
    return tile


def broadleaf(rng: random.Random, colour: Colour, size: float, slim: float, shoots: int, flower: Colour | None) -> Image.Image:
    tile=Image.new('RGBA',(SIZE,SIZE))
    draw=ImageDraw.Draw(tile)
    tips: list[tuple[float,float,float]]=[]
    for k in range(shoots):
        deep=k/shoots
        turn=math.radians(rng.uniform(-70,70))
        reach=SIZE*rng.uniform(.52,.93)*(1-.22*abs(turn))
        # Keep the tips inside the tile, or the shrub shows a straight cut edge.
        reach=min(reach,(SIZE/2-2.1*size-30)/max(.01,math.sin(min(1.25*abs(turn),1.5))))
        x,y,a=SIZE/2+rng.uniform(-26,26),SIZE*.985,turn*.55
        steps=int(reach/(size*.36))
        for i in range(steps):
            t=i/steps
            nx,ny=x+math.sin(a)*reach/steps,y-math.cos(a)*reach/steps
            draw.line((x,y,nx,ny),fill=tint((92,70,46),.6+.5*deep),width=max(2,int(9*(1-t))))
            x,y=nx,ny
            a+=(turn*1.25-a)*.10+rng.uniform(-.13,.13)
            if t<.12:
                continue
            for side in (-1,1):
                light=(.44+.34*deep+.34*t)*rng.uniform(.80,1.18)
                hue=(int(colour[0]*rng.uniform(.86,1.22)),colour[1],int(colour[2]*rng.uniform(.8,1.1)))
                leaf(draw,x,y,a+side*rng.uniform(.5,1.25),size*rng.uniform(.75,1.2),size*slim*rng.uniform(.8,1.15),tint(hue,light))
        for j in range(5):
            leaf(draw,x,y,a+(j-2)*.42,size*rng.uniform(.8,1.1),size*slim,tint(colour,(.72+.45*deep)*rng.uniform(.9,1.15)))
        tips.append((x,y,deep))
    if flower:
        for x,y,deep in tips:
            if rng.random()<.62:
                continue
            for _ in range(9):
                u,v,r=x+rng.gauss(0,14),y+rng.gauss(0,11),rng.uniform(6,11)
                draw.ellipse((u-r,v-r,u+r,v+r),fill=tint(flower,(.68+.4*deep)*rng.uniform(.8,1.2)))
    return tile


def geranium(rng: random.Random) -> Image.Image:
    """Loose round leaves below full heads of red flowers."""
    tile=Image.new('RGBA',(SIZE,SIZE))
    draw=ImageDraw.Draw(tile)
    heads: list[tuple[float,float]]=[]
    for k in range(13):
        turn=(k-6)*.155+rng.uniform(-.06,.06)
        reach=SIZE*rng.uniform(.55,.84)*(1-.16*abs(turn))
        x,y=SIZE/2+math.sin(turn)*reach*.80,SIZE*.99-math.cos(turn)*reach
        draw.line((SIZE/2+rng.uniform(-40,40),SIZE*.99,x,y),fill=(74,104,46),width=11)
        heads.append((x,y))
    for _ in range(86):
        turn,reach=rng.uniform(-1.05,1.05),SIZE*rng.uniform(.10,.66)
        x,y,r=SIZE/2+math.sin(turn)*reach*.86,SIZE*.99-math.cos(turn)*reach,rng.uniform(38,62)
        light=rng.uniform(.62,1.12)*(.72+.45*reach/(SIZE*.66))
        lobes,spin=7,rng.uniform(0,6.28)
        edge=[(min(max(x+r*(1+.10*math.cos(lobes*a))*math.cos(a+spin),6),SIZE-6),min(y+r*.80*(1+.10*math.cos(lobes*a))*math.sin(a+spin),SIZE-2)) for a in (math.tau*j/42 for j in range(42))]
        draw.polygon(edge,fill=tint((78,122,48),light))
        # A darker ring and pale veins, as on a real leaf.
        draw.ellipse((x-r*.62,y-r*.50,x+r*.62,y+r*.50),outline=tint((58,84,38),light),width=max(3,int(r*.15)))
        for j in range(5):
            a=spin+math.tau*j/5
            draw.line((x,y,x+r*.8*math.cos(a),y+r*.64*math.sin(a)),fill=tint((112,152,74),light),width=2)
    for x,y in heads:
        size=rng.uniform(56,82)
        for j in range(30):
            a,q=rng.uniform(0,math.tau),size*math.sqrt(j/30)
            u,v,r=x+q*math.cos(a),y+q*.78*math.sin(a),rng.uniform(13,20)
            u,v=min(max(u,r+6),SIZE-r-6),max(v,r+6)
            light=(1.12-.42*(v-y+size)/(2*size))*rng.uniform(.80,1.12)
            draw.ellipse((u-r,v-r*.85,u+r,v+r*.85),fill=tint((214,30,28),light))
            draw.ellipse((u-r*.25,v-r*.2,u+r*.25,v+r*.2),fill=tint((150,10,20),light))
    return tile


def frond(rng: random.Random) -> Image.Image:
    """A single lady fern leaf, widest a third of the way up."""
    tile=Image.new('RGBA',(SIZE,SIZE))
    draw=ImageDraw.Draw(tile)
    top=SIZE*.95
    draw.line((SIZE/2,SIZE,SIZE/2,SIZE-top),fill=(88,92,40),width=9)
    for i in range(23):
        t=.11+.87*i/22
        reach=SIZE*.25*math.sin(math.pi*min(1,(t+.03)**.62))**.8+14
        for side in (-1,1):
            x,y,a=SIZE/2,SIZE-top*t,side*(1.28-.42*t)
            n=max(4,int(reach/14))
            draw.line((x,y,x+math.sin(a)*reach*.93,y-math.cos(a)*reach*.93+reach*.09),fill=(84,112,42),width=5)
            for j in range(n):
                s=j/n
                u,v=x+math.sin(a)*reach*s,y-math.cos(a)*reach*s+reach*.10*s*s
                size=34*(1-.45*s)*(.55+.45*math.sin(math.pi*min(1,t+.25)))
                light=(.72+.42*t)*rng.uniform(.82,1.15)
                for lean in (-1,1):
                    leaf(draw,u,v,a+lean*1.0,size,size*.60,tint((88,128,46),light))
    return tile


def main(folder: Path) -> None:
    rng=random.Random(771)
    tiles=[conifer(folder,rng),
           broadleaf(rng,(66,96,42),40,.40,30,(188,52,92)),
           broadleaf(rng,(82,108,60),46,.34,27,None),
           broadleaf(rng,(80,108,44),36,.55,30,None),
           frond(rng),
           geranium(rng)]
    atlas=Image.new('RGBA',(512*len(tiles),512))
    for k,tile in enumerate(tiles):
        small=tile.resize((500,500),Image.Resampling.LANCZOS)
        atlas.paste(small,(k*512+6,6))
    # Colour bleeds into empty pixels, or mipmaps pull a dark rim around every leaf.
    r,g,b,a=atlas.split()
    solid=Image.new('RGB',atlas.size)
    for k,tile in enumerate(tiles):
        flat=tile.resize((1,1),Image.Resampling.BOX).getpixel((0,0))
        assert isinstance(flat,tuple)
        solid.paste(tint((flat[0],flat[1],flat[2]),255/max(flat[3],1)),(k*512,0,k*512+512,512))
    solid.paste(Image.merge('RGB',(r,g,b)),mask=a.point(lambda v:255 if v>96 else 0))
    solid.putalpha(a)
    solid.save(folder/'Shrubs.png')


if __name__=='__main__':
    main(Path(sys.argv[1]))
