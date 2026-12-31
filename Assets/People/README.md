## Spectators, mechanics and guests

Fourteen made-up people, built from the body, skins, clothes, hair and poses of [MakeHuman](http://www.makehumancommunity.org), whose core assets are [CC0](https://creativecommons.org/publicdomain/zero/1.0/). None of them shows a real person.

- `figures.npz` holds every person in every pose with four levels of detail.
- `name.png` holds skin, hair and clothes of one person on one sheet, `name_bump.jpg` the folds and seams as normals. The shader dyes shirt and cap.

Tools/figures.py made these files once from the MakeHuman sources, which are not part of the project. Tools/models.py packs them into Build/Serein/Kit.bin.
