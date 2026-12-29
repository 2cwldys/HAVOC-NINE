HAVOC 9 CVAR HELPER
===================

Ask it about a setting in plain words ("how do I turn off fall damage"). It finds the cvar in the game's own documents and
configs, says what it does, where that is written and what your configs set it to now, and can change it for you after you
say yes.

It works two ways:
    by words       needs only Python 3.9 or newer. Nothing is downloaded.
    by meaning     install.cmd adds a small local AI model that also finds a setting when you say it in your own words, or
                   in the middle of a long story. It runs on your computer only and nothing you ask is sent anywhere.


GETTING STARTED
---------------
Windows (double-click, or type in a terminal)        Linux
    chat.cmd        talk to it                           sh chat.sh
    install.cmd     get the local model (optional)       sh install.sh
    start.cmd       model server and a web page          sh start.sh
    status.cmd      what is installed and running        sh status.sh
    stop.cmd        end what start began                 sh stop.sh
    remove.cmd      take out what install made           sh remove.sh

Something wrong or missing? Type report in the chat (or run.cmd report): it opens the project's issues page on GitHub.

After start.cmd the page is at http://127.0.0.1:8178/ . It answers this computer only.

One command at a time:
    run.cmd search fall damage
    run.cmd get h9_realfall
    run.cmd current h9_realfall
    run.cmd set h9_realfall 0
    run.cmd undo


WHICH GAME FOLDER
-----------------
The game folder is the one that holds the ts folder. The helper takes, in this order: --game FOLDER, the H9_GAME_DIR
environment variable, the folder remembered by "run.cmd use FOLDER", the H9XASH of a source checkout, or a game folder
above its own folder. status.cmd says which one it took.

    run.cmd use "D:\Games\H9XASH"

From an installed game without the source files, it reads ts\commands.cfg and the config files. CVARS.md and the docs
folder are not part of the game download, so many engine and client cvars are then unknown to it, and some it takes for
commands and will not set; status.cmd says what is missing. To have everything, copy CVARS.md and the docs folder of the
project into the game folder, or give --docs FOLDER.


CHANGING A SETTING
------------------
    set h9_realfall 0              change it where the game's configs set it
    set tsm_rounds 7 --map h9_x    for one map only (ts\mapconfigs\h9_x.cfg)
    set NAME VALUE --file ts/server.cfg   choose the file yourself
    undo                           take back the last change

It first shows every file and line it would change. Nothing is written until you type yes. It keeps a copy of each file
from before (data\backups in this folder) and shows the console line that makes the change count at once.

Your own settings (client cvars) go to ts\userconfig.d\cvar_agent.cfg, which a game update leaves alone. Server settings
go into the shipped configs that set them; A GAME UPDATE REPLACES THOSE, so note what you changed.

It only writes .cfg files inside the ts folder of the chosen game. It will not set passwords, keys or ids, values the game
sets by itself, or a value holding quotes, semicolons, backslashes, dollar signs or line breaks.


THE LOCAL MODEL
---------------
    runtime   llama.cpp v1.2.0 (build b13368), MIT licence, about 15 to 30 MB download
    model     nomic-embed-text v1.5, GGUF Q8_0, Apache 2.0 licence, 146 MB download
    needs     about 250 MB of disk, about 500 MB of free memory, any recent 64-bit processor. No graphics card.

install.cmd says the sizes and asks before it downloads. Both come from their official release places at a fixed version
and are kept only when their SHA256 is the one written in core\runtime.py. Everything goes into this folder (runtime,
models, data). No administrator rights are needed.

Already have the two files? Put them in one folder and run: install.cmd --from THATFOLDER

Windows also needs the Microsoft Visual C++ Redistributable 2015-2022 (x64) from microsoft.com (most PCs have it; the
game's own redist folder is the 32-bit one and does not serve here).

At the first start the model reads the descriptions of all settings, which can take a few minutes; after that only the new and changed ones.
It writes no text: it only helps to pick entries, and what you read is the documents' own words with file and line. It can pick
the wrong entry, so look through the first few.

start --no-web starts only the model (for chat.cmd); start --no-model only the page. Ports: --port (model, 8177) and
--web-port (page, 8178).


GOOD TO KNOW
------------
* No index to update: it is read again by itself when a document or config changes.
* remove.cmd deletes only what install made. Your settings, logs and config backups stay in the data folder.
* A short question ("turn off fall damage") works best, with and without the model. In a long story it finds the setting less
  often; the model helps most there.
* The terminal shows it in colour. For plain text set the environment variable NO_COLOR to 1; into a file or a pipe it is always plain.
* If a question finds nothing, try the game's own words (round, respawn, renderer, roleplay), or part of a cvar name.
* MCP clients (AI programs) can use the same tools: see AGENTS.md.

TESTS
    py -3 -B -m unittest discover -s tools/cvar_agent/tests -v        (in a source checkout)
