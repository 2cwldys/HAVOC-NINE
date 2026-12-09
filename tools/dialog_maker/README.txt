H9 DIALOG MAKER
===============

Makes NPCs to talk to, their dialogue, and quests and missions for HAVOC 9's roleplay and adventure maps. A person uses its window
or the console, an AI its MCP server: all three use the same files and the same checks. It needs Python 3.10 or newer and no packages, and it works
offline.

    run.cmd                        the window (run.sh on Linux, where Python needs tkinter)

    h9dialog guide                 how a story is written: read this first
    h9dialog check sample          what is wrong with a story
    h9dialog tree sample           the story in short
    h9dialog talk sample           play it in the console with a pretend character
    h9dialog build sample          make the game's files, in stories\built\sample
    h9dialog --game D:\Games\H9XASH install sample

CLI.txt is the manual, with how to hook up the MCP server. (h9dialog.sh on Linux.)


THE WINDOW
----------
Left: the story as a tree. Click a part to edit it, a triangle to fold it. The buttons under the tree add parts and delete the selected one; + Line adds
a line to the selected NPC. "title and note" above it opens the story's own.
Middle: the selected part. Conditions ("shown when") and effects ("then do") are sentences with ; between them, as in the guide. Pick writes them for you.
Right: the line as the game shows it to the pretend character, and the story played through. Click an answer to give it. After a change Again plays
the new story.
Below: what check says, as it changes. Click a row to go there. Build and Install stay shut while there is an error, and save the story first.
Ctrl+S saves. When the command line or an AI changes the story's file, the window reads it again, or asks first when you have changes of your own.
Short names (ids) cannot be changed in the window: change them in the .json file, everywhere they stand.


WHAT A STORY IS
---------------
One .json file in the stories folder, which a person can read and edit: its NPCs (name, model, voice, where they stand on which map), what they say
and what a player can answer, places to reach, chest stores, and quests with steps and rewards.

A line may name a recorded sound (a mono .wav). The game plays it from the NPC; a line without one, or whose file the game does not have, is
spoken live by text to speech. Put the file into the stories folder under sound\, at the path the line names, and build and install copy it.

build turns it into what the game reads, plain text too:
    scripts\stories\STORY\NPC.script     the conversation, in the script language of msscript (talk.* commands: msscript\src\monsters\talk.h)
    stories\STORY.txt                    who stands where, the places, the quests (msscript\src\monsters\storybook.h)
    sound\...                            the recorded sounds that lie beside the story
install writes the same files below the game's ts\msscript (the sounds below ts\sound) and adds the story's name to ts\msscript\stories.txt, the list of what the server plays.
A made file may be changed by hand. The maker sees that and does not write over it unless --over is given.


IN THE GAME
-----------
A player looks at the NPC and presses the use key. The NPC's line and the answers stand in a window; keys 1 to 9 answer. The line also stands in
the event log at the bottom left. It is heard as its recorded sound, or spoken live when the voices are on. The running steps stand in the objective panel, and /quests lists them in words. What a character has begun and done is kept
with that character: it survives death, a map change and leaving the server.
The server decides everything. NPCs of stories cannot be hurt.

    msscript_stories 1       0: no NPCs and no quests of stories. 0 and 1 work at once, also on a running server
    arp_h9_stories 0         1: stories may ask for a player's job, team and faction and give and take Apollo RP's own items (ARP_H9Stories)
    msscript_story           on the server's console: the stories, quests and NPCs of the map
    msscript_story here P    where player P stands, for the "at" of an NPC or a place


THE CHECK
---------
Before any file of the game is written the story is checked: names of items, monsters, maps, jobs, teams and models that there are none of (read
from this repository and its H9XASH folder), text that does not fit the window or is not plain ASCII, answers that lead nowhere. Then it is played
through in every order: a line nobody can get to, an answer that can never be given, a quest that cannot be finished or in which a player can be
left with no way on is an error. Names of the players' own factions cannot be checked.


THE SAMPLE
----------
stories\sample.json is a short mission that shows reaching a place, using a thing, bringing items, killing and talking, on h9_tsrp_hive and on
adv_test. It is a sample only and in no game until somebody installs it.


TESTS
-----
    py -3 -m unittest discover -s tests
tests\test_window.py drives the window from inside when H9_WINDOW_TEST is 1 (it opens one).
tests\test_game.py plays the same commands in msscript's harness (node build.mjs harness in msscript) and compares each row with the dry run.

Licence: GPLv3, as the repository (tools\LICENSE-GPLV3.txt).
