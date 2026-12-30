"""Measure the static vertices of the original vehicle after glTF node transforms."""
from pathlib import Path
import json
import struct
import numpy as np
from numpy.typing import NDArray
from scipy.spatial.transform import Rotation


def dimensions(path: Path) -> NDArray[np.float64]:
    with path.open("rb") as f:
        magic,version,_=struct.unpack("<4sII",f.read(12))
        assert magic==b"glTF" and version==2
        size,chunk=struct.unpack("<I4s",f.read(8))
        assert chunk==b"JSON"
        data=json.loads(f.read(size))
        size,chunk=struct.unpack("<I4s",f.read(8))
        assert chunk==b"BIN\0"
        raw=f.read(size)
    bounds: list[NDArray[np.float64]]=[]
    def walk(index: int, parent: NDArray[np.float64]) -> None:
        node=data["nodes"][index]
        if "matrix" in node:
            local=np.asarray(node["matrix"]).reshape(4,4).T
        else:
            local=np.eye(4)
            local[:3,:3]=Rotation.from_quat(node.get("rotation",[0,0,0,1])).as_matrix()@np.diag(node.get("scale",[1]*3))
            local[:3,3]=node.get("translation",[0]*3)
        world=parent@local
        if "mesh" in node:
            for primitive in data["meshes"][node["mesh"]]["primitives"]:
                acc=data["accessors"][primitive["attributes"]["POSITION"]]
                view=data["bufferViews"][acc["bufferView"]]
                assert acc["componentType"]==5126 and "sparse" not in acc
                offset=view.get("byteOffset",0)+acc.get("byteOffset",0)
                vertices=np.ndarray((acc["count"],3),dtype="<f4",buffer=raw,offset=offset,strides=(view.get("byteStride",12),4))
                pos=vertices@world[:3,:3].T+world[:3,3]
                bounds.extend([pos.min(0),pos.max(0)])
        for child in node.get("children",[]):
            walk(child,world)
    for root in data["scenes"][data.get("scene",0)]["nodes"]:
        walk(root,np.eye(4))
    return np.ptp(np.asarray(bounds),axis=0)


if __name__=="__main__":
    print("Vehicle XYZ (m)", dimensions(Path(__file__).resolve().parents[1]/"V27-Twin.glb"))
