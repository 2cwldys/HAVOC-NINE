SSH FROM THIS PC TO THE VPS, IN THREE STEPS (docs\ADD_AN_SSH_KEY.txt has the why)
==================================================================================

1. On this PC: double-click scripts\ssh\setup-pc.cmd
   It makes the key pair in keys\ (git ignores that folder), asks for the VPS address the first time, writes the
   havoc9-vps shortcut into %USERPROFILE%\.ssh\config and copies the PUBLIC key line to the clipboard.

2. On the VPS (Remote Desktop; the clipboard comes along):
   Windows: right-click scripts\ssh\vps\add-key.cmd, Run as administrator.
            No repo on the VPS? Copy the scripts\ssh\vps folder over (add-key.cmd and add-key.ps1) and run it from there.
   Linux:   bash scripts/ssh/vps/add-key.sh   (it asks for the line: paste it)
   It adds the key (once), sets up and opens the SSH server, and prints the server's fingerprint.

3. On this PC: double-click scripts\ssh\test.cmd
   The first time it asks to trust the server: answer yes if the fingerprint is the one step 2 printed. It must say ok.

Other uses:
   setup-pc.cmd -Address 1.2.3.4     change the address
   setup-pc.cmd -New                 a new key (then step 2 again; take the old line out of the VPS's file by hand)
   setup-pc.cmd -User someone        log in as someone else than Administrator

Nothing here holds a key, an address or a password: the key stays in keys\ (ignored by git), the address in your own
%USERPROFILE%\.ssh\config. Never paste keys\havoc9_vps (the file without .pub) anywhere.
