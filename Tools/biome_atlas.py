"""Bake an eight-cell cutout atlas for batched meadow and woodland geometry."""
from pathlib import Path
import sys
import math
import random
from PIL import Image,ImageDraw,ImageEnhance


def bake(folder: Path) -> None:
    rng=random.Random(410)
    atlas=Image.new("RGBA",(2048,1024))
    grass=Image.open(folder/"Grass.png").convert("RGBA")
    # Dry source blades. Shift them to the fresh green used by the pasture shader.
    r,g,b,a=grass.split()
    grass=Image.merge("RGBA",(r.point(lambda v:min(255,int(v*.98))),g.point(lambda v:min(255,int(v*1.27))),b.point(lambda v:int(v*.60)),a))
    pine=Image.open(folder/"Pine.png").convert("RGBA")
    fir=Image.open(folder/"Fir.png").convert("RGBA")
    for band in range(8):
        tile=Image.new("RGBA",(512,512))
        draw=ImageDraw.Draw(tile)
        if band<4:
            for _ in range(220):
                x=rng.randrange(38,475)
                i=rng.randrange(4)
                height=rng.randrange(85,405)
                blade=grass.crop((128*i,0,128*(i+1),512)).resize((rng.randrange(24,66),height))
                blade=ImageEnhance.Brightness(blade).enhance(rng.uniform(.82,1.30))
                blade=blade.rotate((235-x)*.068+rng.uniform(-16,16),expand=True)
                tile.alpha_composite(blade,(x-blade.width//2,508-blade.height))
            if band:
                for _ in range(18 if band==2 else 9):
                    x,y=rng.randrange(54,458),rng.randrange(70,313)
                    draw.line((x,y,x+rng.randrange(-36,37),505),fill=(99,118,48),width=3)
                    color=[(248,237,205),(255,194,35),(156,135,226)][band-1]
                    for j in range(5):
                        u=x+6*math.sin(j*1.257)
                        v=y+5*math.cos(j*1.257)
                        draw.ellipse((u-4,v-4,u+4,v+4),fill=color)
                    draw.ellipse((x-3,y-3,x+3,y+3),fill=(223,146,17))
        elif band<6:
            draw.polygon([(242,511),(254,46),(267,511)],fill=(81,58,42))
            for i in range(116):
                t=i/116
                side=(-1)**i
                length=int((196-163*t)*rng.uniform(.69,1.24))
                twig=(fir if (i%3==0 or band==5) else pine).resize((int(length*.68),length)).rotate(side*(100-64*t+rng.uniform(-19,19)),expand=True)
                # Bake interior branch occlusion into the unshadowed distant crown.
                twig=ImageEnhance.Brightness(twig).enhance(.78+.24*t+rng.uniform(-.06,.08))
                tile.alpha_composite(twig,(int(256-side*length*.43-twig.width/2),int(405-363*t+10*math.sin(t*65)-twig.height/2)))
        else:
            tree=band==7
            if tree:
                # Root is supplied by geometry below each crown.
                draw.line((256,400,259,216),fill=(89,65,42),width=9)
            # Shaded clusters of small leaves, darker toward the underside of each cluster.
            for _ in range(46):
                x=rng.randint(68,444)
                y=int((229 if tree else 327)+rng.uniform(-163,140)*math.sqrt(1-((x-256)/202)**2))
                draw.line((256,406 if tree else 500,x,y),fill=(78,65,34),width=6)
                for _ in range(330):
                    dx,dy=rng.gauss(0,19),rng.gauss(0,17)
                    u,v,turn,size=x+dx,y+dy,rng.uniform(0,3.14),rng.uniform(4,8.5)
                    b=(1.12-v/900)*(1-.017*dy-.006*dx)*rng.uniform(.62,1.18)
                    c,s=math.cos(turn)*size,math.sin(turn)*size
                    draw.polygon([(u-c,v-s),(u-s*.42,v+c*.42),(u+c,v+s),(u+s*.42,v-c*.42)],
                                 fill=(max(0,int(82*b)),max(0,int(106*b)),max(0,int(42*b))))
        atlas.paste(tile.crop((6,6,506,508)),(512*(band%4)+6,512*(band//4)+6))
    atlas.save(folder/'Biome.png')
    # Orthogonal projections of the same whorls. Draw rear branches first.
    trees=Image.new('RGBA',(2048,1024))
    for species in range(2):
        for form in range(2):
            branches=[(i/122,2.399963*i+rng.uniform(-.33,.33),rng.uniform(.76,1.19)) for i in range(122)]
            for view in range(2):
                tile=Image.new('RGBA',(512,512))
                ImageDraw.Draw(tile).polygon([(243,511),(256,33),(268,511)],fill=(73,53,39))
                for t,a,scale in sorted(branches,key=lambda item:math.sin(item[1]+view*math.pi/2)):
                    a+=view*math.pi/2
                    u=math.cos(a)
                    reach=(202-166*t)*scale
                    length=int(reach*(.57+.43*abs(u)))
                    twig=(fir if species else pine).resize((int(length*.69),length))
                    twig=twig.rotate(-u*(111-64*t),expand=True)
                    twig=ImageEnhance.Brightness(twig).enhance(.77+.21*t+.1*math.sin(a))
                    tile.alpha_composite(twig,(int(256+u*reach*.44-twig.width/2),int(407-368*t+10*math.sin(t*58)-twig.height/2)))
                trees.paste(tile.crop((5,5,507,508)),((form*2+view)*512+5,species*512+5))
    trees.save(folder/'Conifers.png')


if __name__=='__main__':
    bake(Path(sys.argv[1]))
