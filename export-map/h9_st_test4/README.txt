h9_st_test4: A PLAIN TEST MAP WITH FOUR BASES (Strategy, four sides)
====================================================================

A flat square of 6144 x 6144, walls, sky, a few boxes. Bases 1 and 2 stand on one
diagonal, 3 and 4 on the other. Each base has a zone and a well; the middle has
one of each. With the game playing two sides, bases 3 and 4, their zones and
their wells are left out of the match.

  node build.mjs          builds everything into files\ (our own sdhlt, hidden,
                          one heavy job at a time; needs the SMAK submodule)

files\ is laid out as the game folder is. To try it, copy what is in files\ into
a game folder (maps\ goes into ts\maps\). The build does not do that, and the map
is in no map cycle.

Not there: a drive net (AI does not drive on it), an overview picture, guards.
