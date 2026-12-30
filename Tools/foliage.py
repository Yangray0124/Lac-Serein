"""Compile the CC0 source maps into mip-friendly cutout textures."""
from pathlib import Path
import sys
import numpy as np
from PIL import Image
from scipy.ndimage import label, find_objects, distance_transform_edt


def pack(src: Path, dst: Path, name: str, ids: list[int]) -> None:
    mask = np.asarray(Image.open(src / f"{name}Alpha.png"))
    if mask.ndim == 3:
        mask = mask[:,:,0]
    alpha = mask.astype(np.float32)/mask.max()
    components, _ = label(alpha > .25)
    boxes = find_objects(components)
    color = np.asarray(Image.open(src / f"{name}.jpg"))
    normal = np.asarray(Image.open(src / f"{name}Normal.jpg"))
    tiles: list[np.ndarray] = []
    normals: list[np.ndarray] = []
    for index in ids:
        bounds = boxes[index-1]
        valid = components[bounds] == index
        if valid.sum() < 2000:
            raise ValueError("Missing foliage silhouette")
        # Dilate RGB and normals under transparent texels for clean mip edges.
        nearest = tuple(distance_transform_edt(~valid,return_distances=False,return_indices=True))
        rgba = np.dstack((color[bounds][nearest],np.where(valid,alpha[bounds]*255,0).astype(np.uint8)))
        size = (244,500) if name=="Pine" else (116,500)
        tile = np.asarray(Image.fromarray(rgba).resize(size,Image.Resampling.BILINEAR)).copy()
        padded = np.pad(tile,((6,6),(6,6),(0,0)),mode="edge")
        padded[:6,:,3]=padded[-6:,:,3]=0
        padded[:,:6,3]=padded[:,-6:,3]=0
        tiles.append(padded)
        nm = Image.fromarray(normal[bounds][nearest]).resize(size,Image.Resampling.BILINEAR)
        normals.append(np.pad(np.asarray(nm),((6,6),(6,6),(0,0)),mode="edge"))
    Image.fromarray(np.hstack(tiles)).save(dst / f"{name}.png")
    Image.fromarray(np.hstack(normals)).save(dst / f"{name}Normal.png")


if __name__=="__main__":
    source, target = map(Path,sys.argv[1:])
    target.mkdir(exist_ok=True)
    pack(source,target,"Pine",[2])
    pack(source,target,"Grass",[1,7,9,11])
    for stem in ("Bark","BarkNormal"):
        with Image.open(source / (stem+".jpg")) as tex:
            tex.save(target / (stem+".png"))

    # Isolate the large central fir spray and dilate edges before mip generation.
    root=source.parent/'Serein'
    alpha=np.asarray(Image.open(root/'fir_tree_01_twig_alpha.png').convert('L'))
    labels,_=label(alpha>60)
    bounds=(slice(402,802),slice(306,667))
    mask=labels[bounds]==43
    if mask.sum()<5000:
        raise ValueError("Fir atlas layout changed")
    coords=tuple(distance_transform_edt(~mask,return_distances=False,return_indices=True))
    for suffix,stem in [('diff','Fir'),('nor_gl','FirNormal'),('arm','FirARM')]:
        pix=np.asarray(Image.open(root/('fir_tree_01_twig_'+suffix+'.jpg')).convert('RGB'))[bounds][coords]
        img=Image.fromarray(pix).resize((512,512))
        if stem=='Fir':
            img.putalpha(Image.fromarray(np.where(mask,alpha[bounds],0).astype('u1')).resize((512,512)))
        img.save(target/(stem+'.png'))
