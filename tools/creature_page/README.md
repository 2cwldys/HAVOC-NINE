# creature_page

Makes one web page that shows a creature from every side: its 3D model with each of its parts, every movement, every voice line and every noise.
For any new monster of HAVOC 9.

    python make.py <description.json> <models folder> <moves.json> <sounds folder> <out folder>

- `<description.json>`: the page's title, the kinds with their parts and movements, the strains, the words of the lines. `heavy_mutants.json` is an example.
- `<models folder>`: per part `<part>.json` (points, triangles, bones, picture places) and `<part>.jpg`, with `<part>_m.jpg` where a strain colours it.
- `<moves.json>`: the movements, a turn and a place per bone and picture. `gunpage.py` in `export-weapons/strategy/mutants/blender` writes both.
- `<sounds folder>`: the .wav files the description names.

The out folder holds `index.html` and the data beside it; it needs a web server or a published page, as a browser does not read data files from a disk.
