"""Topographic circuit diagram from the compiled heightfield, without a GPU."""
from pathlib import Path
import numpy as np
import transit
from PIL import Image, ImageDraw, ImageFont


def diagram(folder: Path) -> None:
    h=np.fromfile(folder/'AlpineLake.bin','<f4',1024**2,offset=12).reshape(1024,1024)
    route=np.fromfile(folder/'Circuit.bin','<f4').reshape(-1,3)
    north,east=np.gradient(h,5000/1023)
    slope=np.hypot(north,east)
    ink=np.array([[128,154,97],[92,128,86],[65,95,73],[135,138,124],[215,221,209],[251,251,244]])
    rgb=np.stack([np.interp(h,[0,45,170,420,690,900],c) for c in ink.T],axis=2)
    shade=(.73+.5*(.68*east+.46*north+.59)/np.sqrt(1+slope*slope))
    rgb*=shade[:,:,None]
    rgb[(h%50<np.maximum(.25,1.65*slope))&(h>4)]*=.84
    rgb[h<=0]=[17,77,100]
    rgb[(h<=0)&(h>-3)]=[43,126,137]
    chart=Image.fromarray(np.clip(rgb,0,255).astype('u1'))
    draw=ImageDraw.Draw(chart)
    path=[tuple(map(int,q)) for q in ((route[:,[0,2]]*[1,-1]+2500)*1023/5000).round()]
    path.append(path[0])
    arc=np.r_[0,np.cumsum(np.linalg.norm(np.diff(route[:,::2],axis=0),axis=1))]
    draw.line(path,'#182d37',10,joint='curve')
    draw.line(path,'#fff6d8',6,joint='curve')
    draw.line(path[np.searchsorted(arc,arc[-1]-154.5):]+path[:np.searchsorted(arc,154.5)+1],'#ff973e',6)
    draw.line(path[np.searchsorted(arc,3840):np.searchsorted(arc,4070)+1],'#ff973e',6)
    for x,_,z in np.fromfile(folder/'Forest.bin','<f4').reshape(-1,3)[::4]:
        draw.point((round((2500+x)*1023/5000),round((2500-z)*1023/5000)),fill='#214738')
    for x,z,_,dx,dz in np.fromfile(folder/'Piers.bin','<f4').reshape(-1,5):
        u,v=round((2500+x)*1023/5000),round((2500-z)*1023/5000)
        draw.line((u,v,u+dx*10,v-dz*10),'#8de2e2',3)
    sites=np.vstack([np.fromfile(folder/(name+'.bin'),'<f4').reshape(-1,5) for name in ('Houses','Village')])
    for x,z,*_ in sites:
        u,v=round((2500+x)*1023/5000),round((2500-z)*1023/5000)
        draw.polygon([(u-4,v-1),(u,v-5),(u+4,v-1),(u+4,v+4),(u-4,v+4)],fill='#c75e38',outline='#fff6d8')
    def label(x: int,y: int,msg: str,size: int) -> None:
        font=ImageFont.truetype('C:/Windows/Fonts/'+('arialbd.ttf' if msg.isascii() else 'msjhbd.ttc'),size)
        draw.text((x,y),msg,font=font,fill='white',anchor='mm',stroke_width=2,stroke_fill='#193742')
    def marker(x: int,y: int,tx: int,ty: int,msg: str) -> None:
        for col,w in [('#173744',5),('#f8eee2',2)]:
            draw.line((x,y,tx,ty+(14 if y>ty else -14)),col,w)
        draw.ellipse((x-5,y-5,x+5,y+5),'#ffae51','#193742',2)
        label(tx,ty,msg,18)
    label(512,440,'LAC SEREIN',35)
    label(512,479,'環湖 9.57 公里    /    路寬 12 公尺',18)
    for dist,tx,ty,msg in [
        (900,775,766,'遊客中心'),(980,638,615,'湖畔咖啡座'),
        (2170,929,495,'東岸候車亭'),(3955,706,222,'防雪棚洞 230 m'),
        (6130,332,398,'西北觀景台'),(7735,244,560,'湖畔咖啡座'),
        (8970,300,770,'商店街'),(0,512,799,'跨湖橋 309 m')]:
        marker(*path[np.searchsorted(arc,dist)],tx,ty,msg)
    def place(q: np.ndarray) -> list[tuple[int,int]]:
        return [(int(u),int(v)) for u,v in ((q*[1,-1]+2500)*1023/5000).round()]
    rail=transit.railway()
    track=place(rail[:,::2])
    under=transit.tunnels(rail)
    # Dashed below ground.
    for i in range(0,len(track)-6,6):
        if not under[i]:
            draw.line(track[i:i+7],'#fc8167',4)
        elif i//6%2:
            draw.line(track[i:i+7],'#fc8167',2)
    gates=[i for i,_ in transit.mouths(rail)]
    marker(*track[(gates[0]+gates[1])//2],99,655,'鐵路拱橋')
    marker(*track[(gates[1]+gates[2])//2],150,470,'山洞')
    start,ahead,size=transit.axis()
    ends=place(np.array([start,start+ahead*size]))
    draw.line(ends,'#fac067',3)
    marker(*ends[0],792,630,'纜車山腳站')
    marker(*ends[1],960,624,'纜車山頂站')
    for a in range(0,360,15):
        draw.arc((440,515,583,585),a,a+8,'#78d0d9',2)
    label(512,550,'遊船',17)
    draw.polygon([(543,736),(556,743),(543,750)],fill='#193742',outline='white')
    label(959,48,'N',25)
    draw.polygon([(959,66),(950,100),(959,94),(968,100)],fill='white')
    draw.line([(54,963),(259,963)],'white',5)
    label(154,938,'1 KM',17)
    row,col=np.unravel_index(h.argmax(),h.shape)
    draw.polygon([(col,row-9),(col-9,row+7),(col+9,row+7)],fill='#f99138',outline='#163849')
    label(int(col),int(row)+26,'1000 M',17)
    chart.save(folder/'Circuit.png')


if __name__=='__main__':
    diagram(Path(__file__).resolve().parents[1]/'Build/Serein')
