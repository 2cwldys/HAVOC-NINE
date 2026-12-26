// The mods' tables. A migration that has shipped is never edited, the next one is added.
//
//   mods_items      a listing: its author, texts, the address its release is at, and whether it is shown, hidden (gone from the list, kept
//                   by who has it) or gone (taken down: also removed from every player's game). state_by says whose word that is: what
//                   'staff' hid or took down its author cannot bring back. author_* is what a person approved: the key and the manifest
//                   name that releases of this mod must carry, and the signed AUTHOR text. owner_id has no foreign key: when the account
//                   is deleted the module hides the mod and forgets the author (index.js)
//   mods_releases   each release, numbered 1, 2, 3 ... for its mod: the exact manifest.json (deflated) and its signature, and what became
//                   of it. 'waiting': the first one, or one with a new key or name, which a person looks at; 'out'; 'returned' with a
//                   reason; 'blocked' by the staff; 'withdrawn' before it was looked at
//   mods_pictures   up to five for each mod: the large one and the small one (always a PNG, which the game shows too)
//   mods_installs   what is counted: one row for each account, mod and release that was installed. who is a keyed hash of the three
//                   (lib/datakey.js index), so the table does not say which account has which mod; no address is kept
//   mods_reports    a report by somebody signed in; mods_claims: a takedown request, which needs no account
//   mods_events     every hide, show, take-down, release and decision: who, when and why. Kept for as long as the mod, unlike the audit
//                   log's 90 days
//   mods_barred     accounts that may send in nothing more
//   (which version of the terms an account said yes to is core's: account_terms, lib/terms.js)
//   mods_goldmine   goldmine.js: the models an account picked, as a deflated list of their names; version is when, in unix seconds
//   mods_removed    one row: the signed list of taken-down mods as it is served, and its rising number

export const MIGRATIONS = [
  {
    version: 1,
    description: "mods, their releases, pictures, installs, reports, takedown requests and history",
    up(db) {
      db.exec(`
        CREATE TABLE mods_items (
          id INTEGER PRIMARY KEY AUTOINCREMENT,
          owner_id INTEGER,
          title TEXT NOT NULL,
          summary TEXT NOT NULL,
          description TEXT NOT NULL,
          credits TEXT NOT NULL,
          type TEXT NOT NULL,
          shelf TEXT NOT NULL,
          page TEXT,
          store TEXT NOT NULL,
          made_for TEXT,
          works_to TEXT,
          author_key TEXT,
          author_name TEXT,
          author_serial INTEGER NOT NULL DEFAULT 0,
          author_text TEXT,
          state TEXT NOT NULL DEFAULT 'shown' CHECK (state IN ('shown', 'hidden', 'gone')),
          state_by TEXT CHECK (state_by IN ('maker', 'staff')),
          state_why TEXT,
          state_at INTEGER,
          created_at INTEGER NOT NULL,
          listed_at INTEGER,
          updated_at INTEGER NOT NULL
        );
        CREATE INDEX mods_items_owner ON mods_items(owner_id);
        CREATE TABLE mods_releases (
          id INTEGER PRIMARY KEY AUTOINCREMENT,
          mod_id INTEGER NOT NULL REFERENCES mods_items(id) ON DELETE CASCADE,
          n INTEGER NOT NULL,
          label TEXT NOT NULL,
          name TEXT NOT NULL,
          published INTEGER NOT NULL,
          notes TEXT NOT NULL,
          manifest BLOB NOT NULL,
          manifest_sha256 TEXT NOT NULL,
          signature TEXT NOT NULL,
          key TEXT NOT NULL,
          files INTEGER NOT NULL,
          bytes INTEGER NOT NULL,
          replaces INTEGER NOT NULL,
          state TEXT NOT NULL CHECK (state IN ('waiting', 'out', 'returned', 'blocked', 'withdrawn')),
          reason TEXT,
          decided_by INTEGER REFERENCES accounts(id) ON DELETE SET NULL,
          decided_at INTEGER,
          created_at INTEGER NOT NULL,
          UNIQUE (mod_id, n)
        );
        CREATE INDEX mods_releases_state ON mods_releases(state);
        CREATE TABLE mods_pictures (
          mod_id INTEGER NOT NULL REFERENCES mods_items(id) ON DELETE CASCADE,
          pos INTEGER NOT NULL,
          hash TEXT NOT NULL,
          type TEXT NOT NULL,
          width INTEGER NOT NULL,
          height INTEGER NOT NULL,
          data BLOB NOT NULL,
          small BLOB NOT NULL,
          PRIMARY KEY (mod_id, pos)
        );
        CREATE TABLE mods_installs (
          who TEXT PRIMARY KEY,
          mod_id INTEGER NOT NULL REFERENCES mods_items(id) ON DELETE CASCADE,
          n INTEGER NOT NULL,
          at INTEGER NOT NULL
        );
        CREATE INDEX mods_installs_mod ON mods_installs(mod_id, at);
        CREATE TABLE mods_reports (
          id INTEGER PRIMARY KEY AUTOINCREMENT,
          mod_id INTEGER NOT NULL REFERENCES mods_items(id) ON DELETE CASCADE,
          n INTEGER,
          account_id INTEGER REFERENCES accounts(id) ON DELETE SET NULL,
          kind TEXT NOT NULL,
          text TEXT NOT NULL,
          created_at INTEGER NOT NULL,
          closed_at INTEGER,
          closed_by INTEGER REFERENCES accounts(id) ON DELETE SET NULL,
          outcome TEXT
        );
        CREATE TABLE mods_claims (
          id INTEGER PRIMARY KEY AUTOINCREMENT,
          mod_id INTEGER REFERENCES mods_items(id) ON DELETE SET NULL,
          about TEXT NOT NULL,
          work TEXT NOT NULL,
          contact TEXT NOT NULL,
          created_at INTEGER NOT NULL,
          closed_at INTEGER,
          closed_by INTEGER REFERENCES accounts(id) ON DELETE SET NULL,
          outcome TEXT
        );
        CREATE TABLE mods_events (
          id INTEGER PRIMARY KEY AUTOINCREMENT,
          mod_id INTEGER NOT NULL REFERENCES mods_items(id) ON DELETE CASCADE,
          n INTEGER,
          at INTEGER NOT NULL,
          account_id INTEGER REFERENCES accounts(id) ON DELETE SET NULL,
          who TEXT NOT NULL CHECK (who IN ('maker', 'staff', 'site')),
          action TEXT NOT NULL,
          why TEXT
        );
        CREATE INDEX mods_events_mod ON mods_events(mod_id);
        CREATE TABLE mods_barred (
          account_id INTEGER PRIMARY KEY REFERENCES accounts(id) ON DELETE CASCADE,
          at INTEGER NOT NULL,
          by_id INTEGER REFERENCES accounts(id) ON DELETE SET NULL,
          why TEXT NOT NULL
        );
        CREATE TABLE mods_removed (
          id INTEGER PRIMARY KEY CHECK (id = 1),
          serial INTEGER NOT NULL,
          issued INTEGER NOT NULL,
          key_id TEXT NOT NULL,
          body TEXT NOT NULL,
          signed TEXT NOT NULL
        );
      `);
    },
  },
  {
    version: 2,
    description: "the models an account picked from the goldmine",
    up(db) {
      db.exec(`
        CREATE TABLE mods_goldmine (
          account_id INTEGER NOT NULL REFERENCES accounts(id) ON DELETE CASCADE,
          version INTEGER NOT NULL,
          picks BLOB NOT NULL,
          PRIMARY KEY (account_id, version)
        );
      `);
    },
  },
];
