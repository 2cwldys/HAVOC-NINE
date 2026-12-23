// amxvm.mjs -- runs one compiled AMX Mod X plugin (.amxx) offline, with the natives a test gives it: no server, no game, no window.
//
//   import { Plugin, natives } from "./amxvm.mjs";
//   const p = new Plugin("ARP_NPCs.amxx", { ...natives, ARP_GetUserWallet: (vm, id) => money[id] });
//   p.call("EdekaHandle", 1, 60);
//
// A native is a function (vm, ...cells) that returns a cell (or nothing: 0). An argument is a cell: a number, or the address of a string, an array or a number by reference:
// vm.str(address), vm.setStr(address, text, length), vm.get(address), vm.set(address, value), vm.f(cell) a float's value, vm.c(value) a float as a cell. A native nobody
// gives answers 0 and is counted in vm.missing. The interpreter knows every instruction the AMX Mod X compiler writes; the file format is amxmodx's (one 32-bit section).
import fs from "node:fs";
import zlib from "node:zlib";

const conv = new DataView(new ArrayBuffer(4));
const f2c = (v) => (conv.setFloat32(0, v), conv.getInt32(0)), c2f = (c) => (conv.setInt32(0, c), conv.getFloat32(0));

export class Plugin {
  constructor(file, table = natives, max = 20000000) {
    const b = fs.readFileSync(file);
    if (b.readUInt32LE(0) !== 0x414d5858) throw new Error(`${file} is no .amxx`);
    const n = b[6];
    let img;
    for (let i = 0; i < n; i++) if (b[7 + i * 17] === 4) img = zlib.inflateSync(b.subarray(b.readUInt32LE(7 + i * 17 + 13)));
    const at = (o) => img.readInt32LE(o), def = img.readUInt16LE(10), cod = at(12), dat = at(16), hea = at(20), stp = at(24);
    const names = (from, to) => Array.from({ length: (to - from) / def }, (_, i) => { const e = from + i * def, o = at(e + 4); return { address: at(e), name: img.toString("latin1", o, img.indexOf(0, o)) }; });
    this.code = new Int32Array((dat - cod) / 4);
    for (let i = 0; i < this.code.length; i++) this.code[i] = at(cod + i * 4);
    this.mem = new Int32Array((stp - dat) / 4 + 4);
    for (let i = 0; i < (hea - dat) / 4; i++) this.mem[i] = at(dat + i * 4);
    this.hea = hea - dat;
    this.stk = this.frm = stp - dat - 4;
    this.stp = stp - dat;
    this.publics = new Map(names(at(32), at(36)).map((p) => [p.name, p.address]));
    this.natives = names(at(36), at(40)).map((p) => p.name);
    this.table = table;
    this.missing = new Map();
    this.max = max;
  }
  get(a) { return this.mem[a >> 2]; }
  set(a, v) { this.mem[a >> 2] = v; }
  f(c) { return c2f(c); }
  c(v) { return f2c(v); }
  str(a) { let s = "", i = a >> 2; while (this.mem[i]) s += String.fromCharCode(this.mem[i++] & 255); return s; }
  setStr(a, s, len = s.length) { const n = Math.min(s.length, len); for (let i = 0; i < n; i++) this.mem[(a >> 2) + i] = s.charCodeAt(i); this.mem[(a >> 2) + n] = 0; return n; }
  /** Calls a public function by its name (or an address): numbers go as cells, strings and arrays by address. */
  call(name, ...args) {
    const address = typeof name === "number" ? name : this.publics.get(name);
    if (address === undefined) throw new Error(`no public ${name}`);
    const { hea, stk, frm } = this, cells = args.map((v) => {
      if (typeof v === "number") return v;
      const a = this.hea;
      if (typeof v === "string") { this.setStr(a, v); this.hea += (v.length + 1) * 4; } else { v.forEach((x, i) => this.set(a + i * 4, x)); this.hea += v.length * 4; }
      return a;
    });
    for (const v of cells.reverse()) this.set((this.stk -= 4), v);
    this.set((this.stk -= 4), cells.length * 4);
    this.set((this.stk -= 4), 0);
    const r = this.run(address);
    if (this.stk !== stk) throw new Error(`${name}: the stack is ${stk - this.stk} off`);
    this.hea = hea; this.frm = frm;
    return r;
  }
  run(cip) {
    const { code, mem } = this;
    let pri = 0, alt = 0, i = cip >> 2, { stk, frm, hea } = this, steps = 0, t;
    const div = (a, d) => { if (!d) throw new Error("division by zero"); const q = Math.floor(a / d); return [q | 0, (a - q * d) | 0]; }, u = (v) => v >>> 0;
    const native = (n) => {
      const argc = mem[stk >> 2] >> 2, args = Array.from({ length: argc }, (_, k) => mem[(stk >> 2) + 1 + k]), name = this.natives[n], fn = this.table[name];
      this.stk = stk; this.frm = frm; this.hea = hea;
      if (!fn) this.missing.set(name, (this.missing.get(name) ?? 0) + 1);
      pri = fn ? fn(this, ...args) | 0 : 0;
    };
    for (;;) {
      if (++steps > this.max) throw new Error("it does not end");
      const op = code[i++];
      switch (op) {
        case 1: pri = mem[code[i++] >> 2]; break; case 2: alt = mem[code[i++] >> 2]; break;
        case 3: pri = mem[(frm + code[i++]) >> 2]; break; case 4: alt = mem[(frm + code[i++]) >> 2]; break;
        case 5: pri = mem[mem[code[i++] >> 2] >> 2]; break; case 6: alt = mem[mem[code[i++] >> 2] >> 2]; break;
        case 7: pri = mem[mem[(frm + code[i++]) >> 2] >> 2]; break; case 8: alt = mem[mem[(frm + code[i++]) >> 2] >> 2]; break;
        case 9: pri = mem[pri >> 2]; break;
        case 10: t = code[i++]; pri = (mem[pri >> 2] >>> ((pri & 3) * 8)) & (t === 1 ? 255 : t === 2 ? 65535 : -1); break;
        case 11: pri = code[i++]; break; case 12: alt = code[i++]; break;
        case 13: pri = frm + code[i++]; break; case 14: alt = frm + code[i++]; break;
        case 15: mem[code[i++] >> 2] = pri; break; case 16: mem[code[i++] >> 2] = alt; break;
        case 17: mem[(frm + code[i++]) >> 2] = pri; break; case 18: mem[(frm + code[i++]) >> 2] = alt; break;
        case 19: mem[mem[code[i++] >> 2] >> 2] = pri; break; case 20: mem[mem[code[i++] >> 2] >> 2] = alt; break;
        case 21: mem[mem[(frm + code[i++]) >> 2] >> 2] = pri; break; case 22: mem[mem[(frm + code[i++]) >> 2] >> 2] = alt; break;
        case 23: mem[alt >> 2] = pri; break;
        case 24: { const w = code[i++], s = (alt & 3) * 8, m = (w === 1 ? 255 : w === 2 ? 65535 : -1) << s; mem[alt >> 2] = (mem[alt >> 2] & ~m) | ((pri << s) & m); break; }
        case 25: pri = mem[(alt + pri * 4) >> 2]; break; case 26: pri = mem[(alt + (pri << code[i++])) >> 2]; break;
        case 27: pri = alt + pri * 4; break; case 28: pri = alt + (pri << code[i++]); break;
        case 29: i++; break; case 30: i++; break;
        case 31: t = code[i++]; pri = t === 2 ? hea : t === 3 ? this.stp : t === 4 ? stk : t === 5 ? frm : t === 6 ? i * 4 : 0; break;
        case 32: t = code[i++]; if (t === 2) hea = pri; else if (t === 4) stk = pri; else if (t === 5) frm = pri; else if (t === 6) i = pri >> 2; break;
        case 33: pri = alt; break; case 34: alt = pri; break; case 35: t = pri; pri = alt; alt = t; break;
        case 36: mem[(stk -= 4) >> 2] = pri; break; case 37: mem[(stk -= 4) >> 2] = alt; break;
        case 38: for (t = code[i++]; t > 0; t--) mem[(stk -= 4) >> 2] = pri; break;
        case 39: mem[(stk -= 4) >> 2] = code[i++]; break; case 40: t = mem[code[i++] >> 2]; mem[(stk -= 4) >> 2] = t; break; case 41: t = mem[(frm + code[i++]) >> 2]; mem[(stk -= 4) >> 2] = t; break;
        case 42: pri = mem[stk >> 2]; stk += 4; break; case 43: alt = mem[stk >> 2]; stk += 4; break;
        case 44: alt = stk; stk += code[i++]; if (stk < hea) throw new Error("stack and heap meet"); break;
        case 45: alt = hea; hea += code[i++]; if (stk < hea) throw new Error("stack and heap meet"); break;
        case 46: mem[(stk -= 4) >> 2] = frm; frm = stk; break;
        case 47: case 48: frm = mem[stk >> 2]; stk += 4; i = mem[stk >> 2] >> 2; stk += 4; stk += mem[stk >> 2] + 4;
          if (i === 0) { this.stk = stk; this.hea = hea; this.frm = frm; return pri; } break;
        case 49: mem[(stk -= 4) >> 2] = (i + 1) * 4; i = code[i] >> 2; break;
        case 50: mem[(stk -= 4) >> 2] = i * 4; i = pri >> 2; break;
        case 51: i = code[i] >> 2; break; case 52: i += 1 + (code[i] >> 2); break;
        case 53: i = pri === 0 ? code[i] >> 2 : i + 1; break; case 54: i = pri !== 0 ? code[i] >> 2 : i + 1; break;
        case 55: i = pri === alt ? code[i] >> 2 : i + 1; break; case 56: i = pri !== alt ? code[i] >> 2 : i + 1; break;
        case 57: i = u(pri) < u(alt) ? code[i] >> 2 : i + 1; break; case 58: i = u(pri) <= u(alt) ? code[i] >> 2 : i + 1; break;
        case 59: i = u(pri) > u(alt) ? code[i] >> 2 : i + 1; break; case 60: i = u(pri) >= u(alt) ? code[i] >> 2 : i + 1; break;
        case 61: i = pri < alt ? code[i] >> 2 : i + 1; break; case 62: i = pri <= alt ? code[i] >> 2 : i + 1; break;
        case 63: i = pri > alt ? code[i] >> 2 : i + 1; break; case 64: i = pri >= alt ? code[i] >> 2 : i + 1; break;
        case 65: pri <<= alt; break; case 66: pri = (pri >>> alt) | 0; break; case 67: pri >>= alt; break;
        case 68: pri <<= code[i++]; break; case 69: alt <<= code[i++]; break; case 70: pri = (pri >>> code[i++]) | 0; break; case 71: alt = (alt >>> code[i++]) | 0; break;
        case 72: case 75: pri = Math.imul(pri, alt); break;
        case 73: [pri, alt] = div(pri, alt); break; case 74: [pri, alt] = div(alt, pri); break;
        case 76: [pri, alt] = div(u(pri), u(alt)); break; case 77: [pri, alt] = div(u(alt), u(pri)); break;
        case 78: pri = (pri + alt) | 0; break; case 79: pri = (pri - alt) | 0; break; case 80: pri = (alt - pri) | 0; break;
        case 81: pri &= alt; break; case 82: pri |= alt; break; case 83: pri ^= alt; break; case 84: pri = pri ? 0 : 1; break; case 85: pri = -pri | 0; break; case 86: pri = ~pri; break;
        case 87: pri = (pri + code[i++]) | 0; break; case 88: pri = Math.imul(pri, code[i++]); break;
        case 89: pri = 0; break; case 90: alt = 0; break; case 91: mem[code[i++] >> 2] = 0; break; case 92: mem[(frm + code[i++]) >> 2] = 0; break;
        case 93: pri = (pri << 24) >> 24; break; case 94: alt = (alt << 24) >> 24; break;
        case 95: pri = +(pri === alt); break; case 96: pri = +(pri !== alt); break;
        case 97: pri = +(u(pri) < u(alt)); break; case 98: pri = +(u(pri) <= u(alt)); break; case 99: pri = +(u(pri) > u(alt)); break; case 100: pri = +(u(pri) >= u(alt)); break;
        case 101: pri = +(pri < alt); break; case 102: pri = +(pri <= alt); break; case 103: pri = +(pri > alt); break; case 104: pri = +(pri >= alt); break;
        case 105: pri = +(pri === code[i++]); break; case 106: pri = +(alt === code[i++]); break;
        case 107: pri = (pri + 1) | 0; break; case 108: alt = (alt + 1) | 0; break; case 109: mem[code[i++] >> 2]++; break; case 110: mem[(frm + code[i++]) >> 2]++; break; case 111: mem[pri >> 2]++; break;
        case 112: pri = (pri - 1) | 0; break; case 113: alt = (alt - 1) | 0; break; case 114: mem[code[i++] >> 2]--; break; case 115: mem[(frm + code[i++]) >> 2]--; break; case 116: mem[pri >> 2]--; break;
        case 117: t = code[i++] >> 2; mem.copyWithin(alt >> 2, pri >> 2, (pri >> 2) + t); break;
        case 118: { const n = code[i++] >> 2; let r = 0; for (let k = 0; k < n && !r; k++) r = mem[(alt >> 2) + k] - mem[(pri >> 2) + k]; pri = r; break; }
        case 119: t = code[i++] >> 2; mem.fill(pri, alt >> 2, (alt >> 2) + t); break;
        case 120: throw new Error(`halt ${code[i]}`);
        case 121: if (u(pri) > u(code[i++])) throw new Error(`index ${pri} is out of bounds (${code[i - 1]})`); break;
        case 122: native(pri); break; case 123: native(code[i++]); break;
        case 128: i = pri >> 2; break;
        case 129: { const c = code[i] >> 2, n = code[c + 1]; let to = code[c + 2]; for (let k = 0; k < n; k++) if (code[c + 3 + k * 2] === pri) { to = code[c + 4 + k * 2]; break; } i = to >> 2; break; }
        case 131: t = mem[stk >> 2]; mem[stk >> 2] = pri; pri = t; break; case 132: t = mem[stk >> 2]; mem[stk >> 2] = alt; alt = t; break;
        case 133: t = frm + code[i++]; mem[(stk -= 4) >> 2] = t; break;
        case 134: case 137: break;
        default: throw new Error(`instruction ${op} at ${(i - 1) * 4}`);
      }
    }
  }
}

/** The text of a format string at an address with its arguments (all by reference, as Pawn passes them). */
export function format(vm, address, args) {
  let k = 0;
  return vm.str(address).replace(/%([-0 ]*)(\d*)(?:\.(\d+))?([sdiufcxX%])/g, (_, flags, width, prec, kind) => {
    if (kind === "%") return "%";
    const a = args[k++];
    if (a === undefined) throw new Error("a format has too few arguments");
    let s = kind === "s" ? vm.str(a) : kind === "f" ? vm.f(vm.get(a)).toFixed(prec ?? 6) : kind === "c" ? String.fromCharCode(vm.get(a)) : kind === "x" ? (vm.get(a) >>> 0).toString(16) : kind === "X" ? (vm.get(a) >>> 0).toString(16).toUpperCase() : String(vm.get(a));
    if (kind === "s" && prec !== undefined) s = s.slice(0, +prec);
    return flags.includes("-") ? s.padEnd(+width) : s.padStart(+width, flags.includes("0") ? "0" : " ");
  });
}
/** ... with the arguments of the calling function from number first on (vformat). */
const vargs = (vm, first) => Array.from({ length: Math.max(0, (vm.get(vm.frm + 8) >> 2) - first + 1) }, (_, i) => vm.get(vm.frm + 12 + (first - 1 + i) * 4));
const words = (s) => { const out = []; let i = 0; while (i < s.length) { while (/\s/.test(s[i] ?? "x")) i++; if (i >= s.length) break; let w = ""; if (s[i] === '"') { i++; while (i < s.length && s[i] !== '"') w += s[i++]; i++; } else while (i < s.length && !/\s/.test(s[i])) w += s[i++]; out.push(w); } return out; };
const round = [Math.round, Math.floor, Math.ceil, Math.trunc];
const cut = (s, n) => (n > 0 ? s.slice(0, n) : s);

/** The natives of the language and the strings: what every plugin needs. */
export const natives = {
  float: (vm, a) => vm.c(a), floatadd: (vm, a, b) => vm.c(vm.f(a) + vm.f(b)), floatsub: (vm, a, b) => vm.c(vm.f(a) - vm.f(b)), floatmul: (vm, a, b) => vm.c(vm.f(a) * vm.f(b)), floatdiv: (vm, a, b) => vm.c(vm.f(a) / vm.f(b)),
  floatcmp: (vm, a, b) => Math.sign(vm.f(a) - vm.f(b)), floatabs: (vm, a) => vm.c(Math.abs(vm.f(a))), floatround: (vm, a, how = 0) => (how ? round[how](vm.f(a)) : Math.floor(vm.f(a) + 0.5)), floatstr: (vm, a) => vm.c(parseFloat(vm.str(a)) || 0), str_to_float: (vm, a) => vm.c(parseFloat(vm.str(a)) || 0),
  min: (vm, a, b) => Math.min(a, b), max: (vm, a, b) => Math.max(a, b), clamp: (vm, a, lo, hi) => Math.min(Math.max(a, lo), hi), random_num: (vm, a) => a, random_float: (vm, a) => a, random: () => 0,
  strlen: (vm, a) => vm.str(a).length, copy: (vm, to, len, from) => vm.setStr(to, vm.str(from), len), add: (vm, to, len, from) => vm.setStr(to, vm.str(to) + vm.str(from), len),
  format: (vm, to, len, f, ...a) => vm.setStr(to, format(vm, f, a), len), formatex: (vm, to, len, f, ...a) => vm.setStr(to, format(vm, f, a), len), vformat: (vm, to, len, f, first) => vm.setStr(to, format(vm, f, vargs(vm, first)), len),
  equal: (vm, a, b, n = 0) => +(cut(vm.str(a), n) === cut(vm.str(b), n)), equali: (vm, a, b, n = 0) => +(cut(vm.str(a), n).toLowerCase() === cut(vm.str(b), n).toLowerCase()),
  contain: (vm, a, b) => vm.str(a).indexOf(vm.str(b)), containi: (vm, a, b) => vm.str(a).toLowerCase().indexOf(vm.str(b).toLowerCase()),
  replace: (vm, a, len, b, c) => { const s = vm.str(a), w = vm.str(b), i = s.indexOf(w); if (i < 0) return 0; vm.setStr(a, s.replace(w, () => vm.str(c)), len); return i + 1; },
  num_to_str: (vm, n, to, len) => vm.setStr(to, String(n), len), str_to_num: (vm, a) => parseInt(vm.str(a), 10) || 0, strtol: (vm, a, end, base = 10) => parseInt(vm.str(a), base || 10) || 0, is_str_num: (vm, a) => +/^\d+$/.test(vm.str(a)),
  isalnum: (vm, c) => +/[0-9A-Za-z]/.test(String.fromCharCode(c)), isdigit: (vm, c) => +/\d/.test(String.fromCharCode(c)), trim: (vm, a) => { const s = vm.str(a); vm.setStr(a, s.trim()); return s.length - s.trim().length; }, remove_quotes: (vm, a) => { vm.setStr(a, vm.str(a).replace(/^"|"$/g, "")); },
  parse: (vm, text, ...out) => { const w = words(vm.str(text)); for (let i = 0; i < out.length; i += 2) vm.setStr(out[i], w[i / 2] ?? "", vm.get(out[i + 1])); return Math.min(w.length, out.length / 2); },
  strtok: (vm, text, left, l, right, r, sep = 32) => { const s = vm.str(text), i = s.indexOf(String.fromCharCode(sep)); vm.setStr(left, i < 0 ? s : s.slice(0, i), l); vm.setStr(right, i < 0 ? "" : s.slice(i + 1), r); },
  arrayset: (vm, a, v, n) => { for (let i = 0; i < n; i++) vm.set(a + i * 4, v); },
};
