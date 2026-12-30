"""Colour helpers and compressed DDS files whose smaller copies keep the gaps between twigs.

The engine takes the largest opacity of every four texels, which closes all gaps and turns distant trees into smooth cones.
"""
from pathlib import Path
import struct
import numpy as np
from numpy.typing import NDArray
from scipy.ndimage import distance_transform_edt

Floats=NDArray[np.float32]
Bytes=NDArray[np.uint8]


def linear(v: Floats) -> Floats:
    return np.where(v<.04045,v/12.92,((v+.055)/1.055)**2.4).astype('f4')


def encoded(v: Floats) -> Floats:
    v=np.clip(v,0,1)
    return np.where(v<.0031308,v*12.92,1.055*v**(1/2.4)-.055).astype('f4')


def bleed(colour: Floats, solid: NDArray[np.bool_]) -> Floats:
    """Fill see-through texels with the nearest solid colour, so filtering finds no dark rim."""
    if not solid.any():
        return colour
    near=distance_transform_edt(~solid,return_distances=False,return_indices=True)
    return colour[tuple(near)]


def halve(v: Floats) -> Floats:
    h,w=v.shape[:2]
    return v.reshape(h//2,2,w//2,2,-1).mean((1,3))


def crisp(alpha: Floats, gain: float=1., edge: float=2.) -> Floats:
    """Sharpen filtered opacity and keep its mean, so thin twigs neither fade nor swell."""
    goal=min(.95,float(alpha.mean())*gain)
    if goal<=0:
        return alpha
    low, high=-edge, edge
    for _ in range(18):
        middle=(low+high)/2
        if np.clip((alpha-.5)*edge+.5+middle,0,1).mean()<goal:
            low=middle
        else:
            high=middle
    return np.clip((alpha-.5)*edge+.5+high,0,1).astype('f4')


def pyramid(rgb: Floats, normal: Floats, alpha: Floats, levels: int, denser: float=0.) -> list[tuple[Bytes,Bytes]]:
    """Smaller copies of one tile. Colour is linear and normals run from -1 to 1.

    denser adds opacity per level. Needles on crossing cards hide more of the trunk than one flat picture does.
    """
    out: list[tuple[Bytes,Bytes]]=[]
    alpha=alpha[...,None]
    for level in range(levels):
        if level:
            weight=np.maximum(halve(alpha),1e-5)
            rgb, normal, alpha=halve(rgb*alpha)/weight, halve(normal*alpha)/weight, halve(alpha)
        shown=alpha[...,0] if level==0 else crisp(alpha[...,0],1+denser*level,2+.5*level)
        solid=alpha[...,0]>.02
        # Averaging also flattens light and shade. Bring some of it back, or distant leaves look airbrushed.
        middle=(rgb*alpha).sum((0,1))/max(1e-6,float(alpha.sum()))
        vivid=np.clip(middle+(rgb-middle)*(1+.16*level),middle*.12,None)
        # Shorter normals mark places where needles point everywhere.
        picture=np.dstack((encoded(bleed(vivid,solid)),shown))
        flat=np.dstack((bleed(normal,solid)*.5+.5,np.ones(shown.shape,'f4')))
        out.append(((np.clip(picture,0,1)*255+.5).astype('u1'),(np.clip(flat,0,1)*255+.5).astype('u1')))
    return out


def blocks(v: Bytes) -> Bytes:
    h,w,c=v.shape
    return v.reshape(h//4,4,w//4,4,c).transpose(0,2,1,3,4).reshape(-1,16,c)


def pack_colour(v: Floats) -> Bytes:
    """BC1: two end colours along the main axis of each 4x4 block, and two bits per texel."""
    middle=v.mean(1,keepdims=True)
    d=v-middle
    spread=np.einsum('nij,nik->njk',d,d)
    axis=np.ones((len(v),3),'f4')
    for _ in range(5):
        axis=np.einsum('njk,nk->nj',spread,axis)+1e-6
        axis/=np.linalg.norm(axis,axis=1,keepdims=True)
    along=np.einsum('nij,nj->ni',d,axis)
    ends=middle+np.stack((along.max(1),along.min(1)),1)[...,None]*axis[:,None]*np.float32(.97)
    fine=np.array([31,63,31],'f4')
    q=np.clip(np.rint(ends/255*fine),0,fine).astype('<u4')
    word=q[...,0]<<11|q[...,1]<<5|q[...,2]
    # The larger word goes first, which selects the mode with four colours.
    turn=word[:,0]<word[:,1]
    word[turn]=word[turn][:,::-1]
    q[turn]=q[turn][:,::-1]
    a, b=(q[:,k].astype('f4')*255/fine for k in (0,1))
    palette=np.stack((a,b,(2*a+b)/3,(a+2*b)/3),1)
    index=((v[:,:,None]-palette[:,None])**2).sum(3).argmin(2).astype('<u4')
    index[word[:,0]==word[:,1]]=0
    bits=(index<<(2*np.arange(16,dtype='<u4'))).sum(1).astype('<u4')
    out=np.empty((len(v),2),'<u4')
    out[:,0]=word[:,0]|word[:,1]<<16
    out[:,1]=bits
    return out.view('u1').reshape(-1,8)


def pack_alpha(v: Floats) -> Bytes:
    """Opacity half of BC3: two ends and three bits per texel."""
    high, low=v.max(1), v.min(1)
    step=np.maximum(high-low,1)[:,None]
    level=np.clip(np.rint((high[:,None]-v)/step*7),0,7).astype('<u8')
    code=np.where(level==0,0,np.where(level==7,1,level+1)).astype('<u8')
    code[high==low]=0
    bits=(code<<(3*np.arange(16,dtype='<u8'))).sum(1).astype('<u8')
    return (bits<<np.uint64(16)|low.astype('<u8')<<np.uint64(8)|high.astype('<u8')).astype('<u8').view('u1').reshape(-1,8)


def write_dds(path: Path, mips: list[Bytes], opaque: bool=False) -> None:
    """Block compressed with a full set of given mips: BC1 without opacity, BC3 with it."""
    height,width=mips[0].shape[:2]
    header=struct.pack('<4s7I44x',b'DDS ',124,0xA1007,height,width,width*height//(2 if opaque else 1),0,len(mips))
    header+=struct.pack('<2I4s5I',32,4,b'DX10',0,0,0,0,0)+struct.pack('<5I',0x401008,0,0,0,0)
    header+=struct.pack('<5I',71 if opaque else 77,3,0,1,0)
    with path.open('wb') as out:
        out.write(header)
        for mip in mips:
            cells=blocks(mip).astype('f4')
            colour=pack_colour(cells[...,:3])
            (colour if opaque else np.hstack((pack_alpha(cells[...,3]),colour))).tofile(out)


def sheet(tiles: list[list[tuple[Bytes,Bytes]]], columns: int) -> tuple[list[Bytes],list[Bytes]]:
    """Lay tiles out in rows, one sheet per mip."""
    rows=-(-len(tiles)//columns)
    both: tuple[list[Bytes],list[Bytes]]=([],[])
    for level in range(len(tiles[0])):
        h,w=tiles[0][level][0].shape[:2]
        for kind in range(2):
            page=np.zeros((rows*h,columns*w,4),'u1')
            for i,tile in enumerate(tiles):
                y,x=i//columns*h,i%columns*w
                page[y:y+h,x:x+w]=tile[level][kind]
            both[kind].append(page)
    return both
