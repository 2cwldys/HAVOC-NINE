PUBLISH A MOD: your maps, models and sounds in Browse Content
=============================================================

  publish_a_mod.bat     Windows: double-click it, or drop your mod's folder on it
  publish_a_mod.sh      Linux and macOS: ./publish_a_mod.sh in a terminal

It checks your folder, asks for a name and a version, signs the mod with your key, puts it on your own server or web space, and opens
havoc9.org with the address copied. For an update, change your files, start it again and choose your mod: it remembers your answers.

FROM ANOTHER PC: bring your mod's folder and your signing key (below), start it there and choose "Update a mod I published from another PC".

HIDE OR REMOVE A MOD: "Hide, show or take down a mod" opens My mods on havoc9.org. Hidden, nobody new can get it and who has it keeps it.
Taken down, players' games delete it the next time they are online.

FIRST: link the game to your havoc9.org account ("Link your Account" in the main menu). The Windows script does not go on without it.
On Linux and macOS you sign in on havoc9.org at the last step.

ANTIVIRUS: some programs stop scripts and small programs they have not seen before. If it does not start, or the deltapatcher
program is gone, turn yours off for as long as this takes, or allow this folder in it, and turn it on again afterwards. Repair Game in the main
menu brings a missing file back.

KEEP A COPY of your signing key, and remember its passphrase. Without them you cannot update your mods. We never ask for them.
  Windows             %APPDATA%\DeltaPatcher\signing-key.pem
  Linux and macOS     ~/.config/deltapatcher/signing-key.pem

The other files: vps_setup.sh prepares an Ubuntu or Debian server (publish_a_mod sends it there when you say yes), gamenames.txt lists the
names the game uses, and the two deltapatcher-0.4.0-cli files are DeltaPatcher (https://github.com/2cwldys/deltapatcher) for Windows and for
Linux. On macOS the script fetches its own.

The guide, with every step by hand too: https://github.com/2cwldys/HAVOC-NINE/wiki/MODS_PUBLISHING
