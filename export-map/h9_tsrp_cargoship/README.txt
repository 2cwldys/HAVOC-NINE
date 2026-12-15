The cargo ship (H9XASH\ts\maps\ships\cargoship.bsp) and open space (h9_tsrp_space.bsp).

  node hivetex.mjs      the hive's own textures, taken out of h9_tsrp_hive.bsp: out\hive.wad, and sheets of them to choose from
  python gen_space.py   the ship's window, the star streaks and the space sky (needs Pillow): out\space
  node mkwad.mjs        h9ship.wad from those pictures and the transporter pad's (padtex.mjs); without out\space it keeps the three it has
  node ship.mjs         the ship: checked (every part can be walked to), compiled, its hull's light measured, pictures in out\previews.
                        "node ship.mjs check" stops before the compile
  node space.mjs        open space, with the place where a ship stands

SMAK is the submodule of this repository, or the folder in the environment variable SMAK. The compilers are export-map\sdhlt-goldsrc-net\tools.
The compiled files are in out\: copy cargoship.bsp to H9XASH\ts\maps\ships and h9_tsrp_space.bsp to H9XASH\ts\maps.
How a ship works in the game, and what a new one needs: docs\ARP_SHIPS.txt. Its sounds: modelling\make-ship-sounds.py.
