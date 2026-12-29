// The game server's start scripts, h9xash_server.sh and h9xash_server(_debug).bat: the engine starts the first +map of its command line and
// ignores the others, so a +map given to a script has to come before the script's own, or replace it. The scripts run here with a stand-in
// for the engine that prints its arguments.
import test from 'node:test';
import assert from 'node:assert';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { spawnSync } from 'node:child_process';

const HERE = path.dirname(fileURLToPath(import.meta.url));
const ROOT = path.join(HERE, '..', '..');
const DEFAULT_MAP = 'h9_te_neuropolis';

function folder(t) {
  const dir = fs.mkdtempSync(path.join(HERE, '.launch-'));
  t.after(() => fs.rmSync(dir, { recursive: true, force: true }));
  return dir;
}
function firstMap(args) {
  const i = args.findIndex((a) => a.toLowerCase() === '+map');
  return i < 0 ? null : args[i + 1];
}
function lastOf(args, name) { return args[args.lastIndexOf(name) + 1]; }

const CASES = [
  { give: [], map: DEFAULT_MAP, players: '64' },
  { give: ['+map', 'ts_dojo', '+maxplayers', '12'], map: 'ts_dojo', players: '12' },
  { give: ['-port', '27099', '+MAP', 'h9_tsrp_hive'], map: 'h9_tsrp_hive', players: '64' },
  { give: ['+maxplayers', '32', '+map', 'ts_lobby', '+hostname', 'My server'], map: 'ts_lobby', players: '32' }
];

const SH = path.join(ROOT, 'linux', 'h9xash_server.sh');
test('h9xash_server.sh starts the map it is given', { skip: process.platform === 'win32' || !fs.existsSync(SH) }, (t) => {
  const dir = folder(t);
  fs.copyFileSync(SH, path.join(dir, 'h9xash_server.sh'));
  fs.writeFileSync(path.join(dir, 'xashds'), '#!/bin/sh\nfor a in "$@"; do printf "ARG:%s\\n" "$a"; done\n', { mode: 0o755 });
  fs.mkdirSync(path.join(dir, 'ts'));
  for (const c of CASES) {
    const r = spawnSync('bash', ['./h9xash_server.sh', ...c.give], { cwd: dir, encoding: 'utf8', timeout: 30000 });
    const args = r.stdout.split('\n').filter((l) => l.startsWith('ARG:')).map((l) => l.slice(4));
    assert.ok(args.length, 'the script did not start the server: ' + r.stdout + r.stderr);
    assert.strictEqual(firstMap(args), c.map, c.give.join(' '));
    assert.strictEqual(args.filter((a) => a.toLowerCase() === '+map').length, 1);
    assert.strictEqual(lastOf(args, '+maxplayers'), c.players);
  }
});

for (const name of ['h9xash_server.bat', 'h9xash_server_debug.bat']) {
  const bat = path.join(ROOT, 'H9XASH', name);
  test(name + ' starts the map it is given', { skip: !fs.existsSync(bat) }, (t) => {
    const text = fs.readFileSync(bat, 'latin1');
    const line = text.split(/\r?\n/).find((l) => l.startsWith('start ') && l.includes('-dedicated'));
    assert.ok(line, 'no launch line');
    // vps/windows/update-game.ps1 finds and keeps a server's map and name on this line
    assert.match(line, /-dedicated.*%H9MAPARG%.*\+map [^\s"]+.*\+hostname "[^"]*".*%\*$/);
    if (process.platform !== 'win32') return;
    const dir = folder(t);
    // the launch line prints what it would start; the helpers around it are left out
    const stub = text.split(/\r?\n/).map((l) => {
      if (l === line) return 'echo LINE:' + l.slice(l.indexOf('-dedicated'));
      return /^(powershell |start )/.test(l) ? 'rem' : l;
    }).join('\r\n');
    fs.writeFileSync(path.join(dir, 'server.bat'), stub, 'latin1');
    for (const c of CASES) {
      const r = spawnSync('cmd.exe', ['/d', '/c', '.\\server.bat', ...c.give], { cwd: dir, encoding: 'latin1', timeout: 30000, windowsHide: true, stdio: ['ignore', 'pipe', 'pipe'] });
      const out = r.stdout.split(/\r?\n/).find((l) => l.startsWith('LINE:'));
      assert.ok(out, 'the script did not reach its launch line: ' + r.stdout + r.stderr);
      const args = (out.slice(5).match(/"[^"]*"|\S+/g) || []).map((a) => a.replace(/"/g, ''));
      assert.strictEqual(firstMap(args), c.map, c.give.join(' '));
      assert.strictEqual(lastOf(args, '+maxplayers'), c.players);
    }
  });
}
