"""Ranks cvars, commands and document passages for a plain question. No model is involved: word matching with weights (BM25),
a short list of everyday words for the game's words, and the joining of words into names ("friendly fire" -> friendlyfire).
ASCII only.
"""
from __future__ import annotations

import math
import re

from core.index import Index

STOP = set("""a about after all also am an and any are as at be been before but by can cant could did do does dont else even every for
from get gets getting give go got has have having how i if im in into is it its just keep like make makes may me mine more much
my need no not now of off on one only or other our out over own please put rid same set should so some someone something stop such
than that the their them then there these they this those to too up us use using very want wanted wants was way
we were what when where which while who why will with without would you your switch change changes disable disabled enable
enabled server game setting settings cvar command console possible instead back completely really look looks looking weird
config option options thing see saw shows showing doesnt didnt isnt wasnt wont arent wouldnt hey every everybody everyone somebody anybody
friends tonight annoying""".split())

# everyday word -> the words the documents use for it (each counts for the same idea, a little less than the word itself)
SYNONYMS = {
    "gun": ["weapon"], "guns": ["weapon"], "graphics": ["renderer"], "teammate": ["friendlyfire", "friendly"],
    "hurt": ["damage", "friendlyfire"], "legs": ["body"], "speech": ["tts"], "tts": ["speech", "voice"], "voice": ["tts"],
    "vote": ["rtv"], "voting": ["rtv", "vote"], "discord": ["richpresence"], "picture": ["avatar", "image"],
    "monster": ["msscript", "creature"], "rated": ["compete", "rank", "rating"], "loud": ["vol", "volume"], "quiet": ["vol", "volume"],
    "siren": ["alarm"], "long": ["time", "seconds", "duration"], "length": ["time", "seconds"], "number": ["count", "many"],
    "many": ["number", "count", "most", "max"], "maximum": ["max", "most"], "hide": ["show", "draw"], "update": ["updatecheck"],
    "harder": ["force", "strength", "difficulty"], "hard": ["difficulty"], "ready": ["ready"], "skip": ["without"],
    "fog": ["weather"], "ragdolls": ["ragdoll"], "bot": ["bots"], "player": ["players"], "win": ["best"], "lives": ["life", "respawns"],
    "spawn": ["come", "respawn"], "die": ["dead", "death"], "kill": ["death", "murder"], "countdown": ["counts", "reinforce"],
    "freeze": ["frozen"], "mouse": ["mouselook"], "intro": ["video"], "panel": ["panels"], "hud": ["hud"],
    "character": ["characters", "char"], "distance": ["range"], "far": ["range", "distance", "reach"], "stay": ["lies", "linger"],
    "health": ["hp"], "speed": ["fast"], "camera": ["cam", "view"], "crosshair": ["xhair"],
    "turn": ["rotate"], "turns": ["rotate"], "spawning": ["come"], "stock": ["custom", "original"], "original": ["custom", "stock"],
    "new": ["custom"], "longer": ["time", "seconds", "duration", "limit"], "shorter": ["time", "seconds", "duration", "limit"],
    "blood": ["gore"], "bloody": ["gore"], "dark": ["brightness", "gamma"], "darker": ["brightness", "gamma"], "brighter": ["brightness", "gamma"],
    "falling": ["fall"], "hurts": ["damage"], "injured": ["damage"],
    "hungry": ["hunger"], "food": ["hunger"], "thirsty": ["thirst"], "stutters": ["fps"], "stutter": ["fps"], "lag": ["fps"], "slow": ["speed", "fps"],
    "mutants": ["mutant"], "monsters": ["mutant", "msscript"], "mute": ["volume"], "songs": ["music"], "song": ["music"], "flashlight": ["light"],
}


# words that say how a thing is asked about: one that an entry lacks does not count against it
ASKING = {"many", "number", "long", "far"}

# several words that the documents write as one
PHRASES = [(r"message of the day", "motd"), (r"text to speech", "tts"), (r"rock the vote", "rtv"), (r"frames? per second", "fps"),
           (r"field of view", "fov")]
# "turn off", "switch the X on": what is wanted, not what it is about
SWITCHING = [r"\b(?:turn|turns|turned|turning|switch|switched)\s+(?:off|on)\b",
             r"\b(?:turn|switch)\s+((?:\w+\s+){1,4})(?:off|on)\b"]
PREFIXES = {"h9", "tsm", "ts", "arp", "cl", "sv", "mp", "st", "msscript", "ms", "amx", "nr"}


# a name part that ties a cvar to one game mode, and the words a question would use for that mode
MODES = {"st": "strategy", "ctf": "capture flag", "assault": "assault", "ws": "wave survival", "mw": "mechwarrior mech warrior",
         "duel": "duel", "siege": "siege", "uplink": "uplink", "race": "race racing", "sv": ""}


def plain_question(text: str) -> str:
    t = text.lower().replace("'", "")
    for pattern, word in PHRASES:
        t = re.sub(pattern, word, t)
    t = re.sub(SWITCHING[0], " ", t)
    return re.sub(SWITCHING[1], r" \1 ", t)


def stem(word: str) -> str:
    w = word
    if len(w) > 4 and w.endswith("ies"):
        return w[:-3] + "y"
    for end in ("ing", "ed", "es", "s"):
        if len(w) - len(end) >= 3 and w.endswith(end) and not w.endswith("ss"):
            w = w[:-len(end)]
            break
    if len(w) > 3 and w[-1] == w[-2] and w[-1] not in "aeiouls":
        w = w[:-1]
    if len(w) > 3 and w.endswith("e"):
        w = w[:-1]
    return w


def words(text: str) -> list:
    return [stem(w) for w in re.findall(r"[a-z0-9]+", text.lower().replace("'", ""))]


def name_parts(name: str) -> list:
    return [p for p in re.split(r"[^a-z0-9]+", name.lower()) if p]


class Query:
    def __init__(self, text: str):
        raw = re.findall(r"[a-z0-9_./]+", plain_question(text))
        self.text = text
        self.said = set(re.findall(r"[a-z]+", plain_question(text)))
        self.names = [r.strip("./") if "_" in r else r.rstrip(".") for r in raw if "_" in r or r[:1] in "./" and len(r) > 2]
        plain = [p for r in raw for p in re.split(r"[_./]+", r) if p]
        self.concepts = []                     # [(the word, {term: weight})]
        for w in plain:
            if w in STOP or (len(w) < 2 and not w.isdigit()) or w in ("h9", "tsm", "arp", "cl", "sv", "mp"):
                continue
            terms = {stem(w): 1.0}
            for syn in SYNONYMS.get(w, []) + SYNONYMS.get(stem(w), []):
                terms.setdefault(stem(syn), 0.6)
            self.concepts.append((w, terms))
        # words next to each other, written as one, as cvar names write them
        self.joined = set()
        for size in (2, 3):
            for i in range(len(plain) - size + 1):
                run = plain[i:i + size]
                j = "".join(run)
                if len(j) >= 6 and not all(x in STOP for x in run):
                    self.joined.add(j)


LONG = 5                                       # a question of more words that mean something than this is long
# words that tell where or with whom, more than what is asked about
SETTING = {stem(w) for w in "match matches host hosted map maps screen enemy enemies team teams people night roleplay player players chat video".split()}
RARE = 2.6                                     # how seldom a word has to be here to say what a long question is about


def is_long(question: str) -> bool:
    return len(Query(question).concepts) > LONG


class Searcher:
    def __init__(self, index: Index):
        self.index = index
        self.built = -1

    def _prepare(self) -> None:
        if self.built == self.index.version:
            return
        self.docs = []                          # (entry, {term: weighted count}, length, name parts, squashed name)
        df: dict = {}
        for e in self.index.entries.values():
            tf: dict = {}
            # the config file's own comment on the cvar is the fuller account: it counts more than the rest
            fields = [(e.name.replace("_", " "), 2.5), (e.summary, 2.2), (e.owner, 0.4),
                      (" ".join(t for lb, _, t in e.details if lb.endswith(".cfg"))[:600], 1.0),
                      (" ".join(t for _, _, t in e.details)[:2500], 0.4)]
            length = 0.0
            for text, weight in fields:
                got = words(text)
                length += len(got) * min(weight, 1.0)
                for w in got:
                    tf[w] = tf.get(w, 0.0) + weight
            for w in tf:
                df[w] = df.get(w, 0) + 1
            self.docs.append((e, tf, length or 1.0, name_parts(e.name), "".join(name_parts(e.name))))
        n = max(1, len(self.docs))
        self.idf = {w: math.log(1 + (n - c + 0.5) / (c + 0.5)) for w, c in df.items()}
        self.avg = sum(d[2] for d in self.docs) / n
        # the least score that counts as found; word weights are smaller in a small index, and so is this
        self.floor = min(2.0, 0.25 * math.log(1 + (n - 0.5) / 1.5))
        self.pdocs = []
        pdf: dict = {}
        for label, line, text in self.index.passages:
            tf = {}
            for w in words(text):
                tf[w] = tf.get(w, 0) + 1
            for w in tf:
                pdf[w] = pdf.get(w, 0) + 1
            self.pdocs.append((label, line, text, tf, sum(tf.values()) or 1))
        m = max(1, len(self.pdocs))
        self.pidf = {w: math.log(1 + (m - c + 0.5) / (c + 0.5)) for w, c in pdf.items()}
        self.pavg = sum(d[4] for d in self.pdocs) / m
        self.built = self.index.version

    def search(self, question: str, limit: int = 6, kind: str = "") -> list:
        """[(score, coverage, entry)], best first; empty when nothing is a reasonable match. A long, chatty question is mostly words that
        are about nothing here: when it finds nothing as a whole, the words in it that name something here are looked for."""
        found = self._search(question, limit, kind)
        return found or self._topics(question, limit, kind)

    def _topics(self, question: str, limit: int, kind: str) -> list:
        if not is_long(question):
            return []
        q = Query(question)
        said: dict = {}                             # a word said twice is more likely what it is about
        for word, terms in q.concepts:
            key = stem(word)
            said[key] = (terms, said[key][1] + 1 if key in said else 1)
        scored = []
        for e, tf, _, parts, _ in self.docs:
            if kind and e.kind != kind or e.internal:
                continue
            own = [p for p in parts if p not in PREFIXES and p not in ("enabled", "enable", "on")] or parts
            letters, score, rare = {p: [False] * len(p) for p in own}, 0.0, 0.0
            for word, (terms, times) in said.items():
                name, text = 0.0, 0.0
                for term, weight in terms.items():
                    value = weight * self.idf.get(term, 6.0) * (0.35 if word in SETTING else 1.0) * (1.0 + 0.6 * (times - 1))
                    for p in own:
                        at = p.find(term) if len(term) >= 4 or term == stem(p) else -1
                        if at >= 0:
                            letters[p][at:at + len(term)] = [True] * len(term)
                            name = max(name, value)
                    if tf.get(term, 0.0) >= 2.0:
                        text = max(text, value)
                score += name + 0.5 * text
                rare = max(rare, name)
            covered = sum(sum(v) for v in letters.values()) / max(1, sum(len(p) for p in own))
            if rare < RARE or covered < 0.5:
                continue
            for part in parts:                      # a cvar of a mode nobody spoke of comes later
                if MODES.get(part) and not any(w in q.said for w in MODES[part].split()):
                    score *= 0.7
            scored.append((score * (0.3 + 0.7 * covered) * (0.8 if e.kind == "command" else 1.0), covered, e))
        scored.sort(key=lambda t: (-t[0], len(t[2].name), t[2].name))
        return scored[:limit]

    def _search(self, question: str, limit: int, kind: str) -> list:
        self._prepare()
        q = Query(question)
        exact = [self.index.entries[n] for n in q.names if n in self.index.entries]
        joined_only = question.strip().lower()
        if joined_only in self.index.entries and self.index.entries[joined_only] not in exact:
            exact.append(self.index.entries[joined_only])
        scored = []
        for e, tf, length, parts, squashed in self.docs:
            if kind and e.kind != kind:
                continue
            score, hit, in_name, lacking = 0.0, 0, 0, 0
            for word, terms in q.concepts:
                best, named = 0.0, False
                for term, weight in terms.items():
                    f = tf.get(term, 0.0)
                    if f:
                        v = weight * self.idf[term] * f * 2.2 / (f + 1.2 * (0.6 + 0.4 * length / self.avg))
                        best = max(best, v)
                    if len(term) >= 3 and any(term == stem(p) or len(term) >= 4 and term in p for p in parts):
                        best = max(best, weight * 0.8) if not f else best
                        named = named or weight > 0.5 or len(term) >= 5
                if best:
                    score += best + (1.4 if named else 0.0)
                    hit += 1
                    in_name += 1 if named else 0
                elif word in ASKING:
                    lacking += 1
            compound = 0.0
            for j in q.joined:
                if j in squashed:
                    compound = max(compound, 3.0 + 6.0 * len(j) / len(squashed))
            score += compound
            # how much of the name itself the question says: "rounds" is all of tsm_rounds
            score += 4.0 * self._named(q, parts)
            if not score:
                continue
            coverage = hit / max(1, len(q.concepts) - lacking) if q.concepts else 1.0
            if compound:
                coverage = min(1.0, coverage + 0.34)
            score *= 0.35 + 0.65 * coverage * coverage
            for part in parts:
                said = MODES.get(part)
                if said:
                    if any(w in q.said for w in said.split()):
                        score *= 1.25
                    else:
                        score *= 0.85
            if in_name:
                score *= 1.0 + 0.12 * in_name / max(1, len(parts) - 1)
            low = e.summary.lower()
            if e.internal:
                score *= 0.4
            if (re.search(r"debug|test|probe|_got$|viewlog", e.name) or low.startswith("a test tool")) and "test" not in question.lower() \
                    and "debug" not in question.lower():
                score *= 0.5
            if parts[-1] == "set" and q.said & {"set", "change", "switch", "pick", "choose", "make"}:
                score *= 2.0                        # asked to set a thing, and this is the command that sets it
            elif e.kind == "command":
                score *= 0.8
            scored.append((score, coverage, e))
        scored.sort(key=lambda t: (-t[0], len(t[2].name), t[2].name))
        # nothing found: too few of the question's ideas are anywhere in the best entry
        if scored and not exact:
            top_cov = max(c for _, c, _ in scored[:3])
            if top_cov <= 0.5 or scored[0][0] < self.floor:
                scored = []
        out = [(100.0, 1.0, e) for e in exact if not kind or e.kind == kind]
        out += [t for t in scored if t[2] not in exact]
        return out[:limit]

    def _named(self, q: Query, parts: list) -> float:
        own = [p for p in parts if p not in PREFIXES] or parts
        total = sum(len(p) for p in own)
        got = 0
        for p in own:
            found = 0
            for _, terms in q.concepts:
                for term in terms:
                    if term == stem(p):
                        found = max(found, len(p) if terms[term] == 1.0 else int(len(p) * 0.6))
                    elif len(term) >= 4 and term in p:
                        found = max(found, len(term) if terms[term] == 1.0 else int(len(term) * 0.6))
            got += found
        return min(1.0, got / total) if total else 0.0

    def passages(self, question: str, limit: int = 2) -> list:
        """[(score, label, first line, text)] from the long documents."""
        self._prepare()
        q = Query(question)
        if not q.concepts:
            return []
        need = max(1, int(len(q.concepts) * 0.6 + 0.5))
        out = []
        for label, line, text, tf, length in self.pdocs:
            score, hit = 0.0, 0
            for word, terms in q.concepts:
                best = 0.0
                for term, weight in terms.items():
                    f = tf.get(term, 0)
                    if f:
                        best = max(best, weight * self.pidf[term] * f * 2.2 / (f + 1.2 * (0.25 + 0.75 * length / self.pavg)))
                if best:
                    score += best
                    hit += 1
            if hit >= need and score > 3.0:
                out.append((score * hit / len(q.concepts), label, line, text))
        out.sort(key=lambda t: (-t[0], t[1], t[2]))
        return out[:limit]

    def nearest_names(self, name: str, limit: int = 5) -> list:
        """Names that look like a mistyped one."""
        import difflib
        return difflib.get_close_matches(name, list(self.index.entries), n=limit, cutoff=0.7)
