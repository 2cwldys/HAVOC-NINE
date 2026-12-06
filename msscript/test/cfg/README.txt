Dedicated-server checks of the strike maps, kept as fixtures. Each is a console script of msscript_after lines that
fires strike entities, prints msscript_strike status and quits. Copy one into a test game's ts/ folder (never a
player's) and run a dedicated server with it, e.g.
    "HAVOC 9.exe" -dedicated -game ts -port 27015 +map adv_mars +exec g3d_relay.cfg
then read the console for the strike's lines.

  st2_signal.cfg    adv_signal_test: encounters fired from the console and through reTS's CMSSignal (ST2)
  st2_signal2.cfg   adv_signal_test: a spawn run to its end, its target firing a cache (ST2)
  g3_relay.cfg      adv_mars: every strike entity read, a few chains fired (G3, G3b)
  g3d_relay.cfg     adv_mars: the objective line through the route (G3d)
  mu_music.cfg      adv_mars: the music through the strike's states, with a bot as the member (MU; needs RCBot)
