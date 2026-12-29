// The presence module's tables. Every one is named presence_..., and every row that belongs to an
// account points at accounts(id) with ON DELETE CASCADE, so deleting an account deletes its
// presence with it. Never edit a migration that has shipped; add the next one.
//
//   presence_settings   an account's privacy switches (show_game, show_where, show_web, show_site,
//                       show_playtime, show_last_seen): 1 show, 0 hide, NULL the default in
//                       moduleSettings.presence.privacy, so a changed default reaches everyone
//                       who never chose
//   presence_servers    per game server: what its last accepted report said (map, mode, detail),
//                       when it came (h9web's clock) and its own timestamp (the replay guard:
//                       a report must carry a later ts than the last accepted one)
//   presence_online     an account's open session on a server. since: when it started; last_at:
//                       when its time was last counted; plugin_at: the last report that listed it
//                       (NULL when the plugin does not); away_at: when the plugin stopped listing
//                       it (back within rejoinSeconds, the same session goes on); relay: 1 while
//                       the web client's relay says it is in game there; proven: 1 when the
//                       plugin's last sighting carried a valid proof of the player id; held: 1
//                       while the account is counted on another server at the same time;
//                       credited: 1 once any of its time has been counted; device and net: the
//                       hashes of the proven device and of the coarse network; seen_by: 1 the
//                       plugin, 2 the relay, 3 both; name: the in-game name; seconds: counted.
//                       In game now: plugin_at set or relay 1. Verified: proven or relay. Counted:
//                       in game, verified and not held
//   presence_sessions   finished sessions that counted time, kept sessionRetentionDays
//   presence_playtime   per account and server: seconds counted, first and last seen. An account
//                       with a row has been seen in game, verified (the badge)
//   presence_devices    the devices an account's proofs came from (hashes of the per-install
//                       device id): the first one binds ("bound"), an admin may allow more
//                       ("allowed"); a proof from any other device is refused and flagged
//   presence_flags      what admins should look at: a second device, a proof that does not check
//                       out or is too old, the account in game in two places. One open flag per
//                       account, kind and device or server, counting repeats
//   presence_nets       per account, the coarse networks (a keyed hash of an IPv4 /24 or an IPv6
//                       /48) its verified sightings came from, kept netRetentionDays, so a flag can
//                       say whether a network was the account's usual one

// v2 (enrollment and communities, H9_COMMUNITIES.txt):
//   presence_online.slot, presence_servers.name/humans/max   from the plugin's reports
//   presence_enrolled   per game server address: its public server_id; the live key's salt (the key
//                       is HMAC(<module data>/enroll-key, address + salt), never stored), whether an
//                       admin approved it, a pending enrollment (salt, a hash of its code, when), the
//                       last A2S_RULES probe, blocked, the last report
//   presence_server_flags   per server, for admins: re_enrolled, pending_approval
//   presence_nonces     the nonces of signed server calls other than reports, for 10 minutes
//   presence_communities, _community_staff, _community_servers   communities, their admins and
//                       their servers (each server in one community, with a chat tag)
//   presence_claims     one-time codes a server shows in its console, to link it to a community
//   presence_sanctions  bans and mutes per account: one community's, or H9-wide (community NULL)
//   presence_kicks      one-off kicks waiting for the account's server to report
//   presence_messages   community chat and announcements (H9-wide: community NULL), kept
//                       chatRetentionDays
//   presence_data, presence_data_log   the h9_community.inc store per community and account, and
//                       every change to it, kept dataLogRetentionDays, for rollback

// v3 (membership, H9_COMMUNITIES.txt section 3):
//   presence_communities.join_mode   open (anyone signed in joins), request (staff approve), invite
//   presence_communities.visibility  listed, unlisted (by link only), private (members only)
//   presence_communities.whitelist, whitelist_proof   members-only servers, and whether a member's
//                       game has to prove its player id to get in
//   presence_community_members    who belongs: the owner and every admin as well, added as they
//                       become one (and here for every community that had them before v3)
//   presence_community_requests   requests to join a request-mode community, until decided
//   presence_community_invites    invitations, until accepted, declined or withdrawn

// v4 (the ID proof, H9_PRESENCE.txt section 8):
//   presence_proof_nonces   the nonces h9web gave each server for its challenges, and when; a proof
//                       counts only while its nonce is younger than proofMaxAgeSeconds

// v6 (open chat, the Discord relay, game pictures):
//   presence_communities.chat_open   1: the web chat is open to every signed-in account, not only
//                       to members (the owner's switch; a private community's stays members-only)
//   presence_communities.discord_channel, discord_by, discord_at, discord_last   the Discord
//                       channel an H9 site admin bridged the community's chat with, who did and
//                       when, and the last Discord message relayed from it (H9_COMMUNITIES.txt
//                       section 4a)
//   presence_messages   rebuilt as it was, with 'discord' among the sources
//   presence_game_pictures   per account, the 64 x 64 PNG its owner's browser made of a JPEG or WebP
//                       profile picture, for the scoreboard, and the picture version it was made
//                       from (H9_PRESENCE.txt section 4b)

// v12 (the official preset and the server browser's chain, preset.js, H9_PRESENCE.txt section 4c):
//   presence_preset      the allowlist: one row per file an authenticated server may run (kind amxx, module or
//                       meta; the file's name; the SHA-256 of its bytes); optional 1 for what an admin added beside
//                       the official build's files (a "replace" import keeps it); who added it and when
//   presence_servers.plugins, plugins_at   what the server's last plugin list said (JSON, or "!" for a list
//                       that could not be read) and when it came
//   presence_servers.opted_out   1 while the server's last report said authenticated: false (its operator set
//                       h9_authenticated 0): it asked not to be authenticated or rated

// v13 (the day's limits on experience and on H9 ladder points, compete.js, H9_COMPETITIVE.txt section 9a):
//   compete_deltas_account, compete_matches_started   indexes, so what an account has been given since a UTC
//                       day began is read from its own rows and the day's matches, not from every table's

// v7 (Create Game servers, H9_PRESENCE.txt section 8a):
//   presence_enrolled.listen, pend_listen, owner_id   a listen server enrolled by its own player's ID
//                       proof (no A2S_RULES probe, no admin approval): its reports count proven
//                       players only and its address is never shown; pend_listen marks such an
//                       enrollment while it waits for the proof; owner_id is the account that proved it

// v14 (chat and shared data for proven players, community.js, H9_COMMUNITIES.txt section 2):
//   presence_communities.chat_proof, data_proof   1 unless the community's owner switched it off: a line
//                       relayed from a game, and a value read or written for a player, need a game that
//                       proved the player id (an announced h9_clientid can be copied by any player on the
//                       server). The columns hold 0 or 1 and nothing else, so they cannot tell a community
//                       whose owner chose 0 from one that never chose; every community that exists when
//                       this runs gets 1, and an owner who wants the announced id accepted switches the
//                       setting off on the community's page again. A new community is made with 1 and 1
//                       (community.js); the columns' own DEFAULT stays 0, as SQLite changes a default
//                       only by rebuilding the table, and dropping a table that others point at ON DELETE CASCADE deletes their rows

// v15 (the official preset per game mode, preset.js, H9_PRESENCE.txt section 4d):
//   presence_preset.game_mode   '*' for an entry every game mode accepts (every row that exists when this
//                       runs), else the preset tag of one mode (Assault, Siege, TeamElimination), compared
//                       without regard to case. The key is kind, file, sha256 and game_mode
//   presence_servers.preset     the preset tag the server's last report named, NULL when it named none

// v48 (the Strategy rating, compete.js, H9_COMPETITIVE.txt section 5a, STRATEGY.txt section 17):
//   compete_ratings      rebuilt as it was, its ladder taking 'strategy' beside 'match' and 'dm': Strategy's own table
//                       per scope and account. Nothing points at it, so every row is copied as it is (as v15 did)
//   compete_matches.track      'strategy' for a Strategy match (its ladder stays 'match': it is on the MATCH ladder, and
//                       rates in the 'strategy' table); NULL for every other match, which rates in its ladder's own
//   compete_matches.proven1, proven2   a Strategy match's proven players on each side as it went live (its rule needs
//                       st_rank_min_humans a side at the start and at the end); NULL elsewhere
//   compete_matches.bots1, bots2       the most bots seen on each side at once, from the end report (shown as not rated);
//                       NULL where the server did not say
//   compete_players.st_captures, st_buildings, st_command   a Strategy player's zones captured, enemy buildings destroyed
//                       and seconds as his side's commander; NULL outside Strategy, or where the server counted none

export const MIGRATIONS = [
  {
    version: 1,
    description: "presence: switch, servers, sessions, playtime, devices, flags, networks",
    up(db) {
      db.exec(`
        CREATE TABLE presence_settings (
          account_id INTEGER PRIMARY KEY REFERENCES accounts(id) ON DELETE CASCADE,
          show_game INTEGER CHECK (show_game IN (0, 1)),
          show_where INTEGER CHECK (show_where IN (0, 1)),
          show_web INTEGER CHECK (show_web IN (0, 1)),
          show_site INTEGER CHECK (show_site IN (0, 1)),
          show_playtime INTEGER CHECK (show_playtime IN (0, 1)),
          show_last_seen INTEGER CHECK (show_last_seen IN (0, 1)),
          updated_at INTEGER NOT NULL
        );
        CREATE TABLE presence_servers (
          server TEXT PRIMARY KEY,
          map TEXT,
          mode TEXT,
          detail TEXT,
          last_report INTEGER NOT NULL,
          last_ts INTEGER NOT NULL
        );
        CREATE TABLE presence_online (
          account_id INTEGER NOT NULL REFERENCES accounts(id) ON DELETE CASCADE,
          server TEXT NOT NULL,
          since INTEGER NOT NULL,
          last_at INTEGER NOT NULL,
          plugin_at INTEGER,
          away_at INTEGER,
          relay INTEGER NOT NULL DEFAULT 0 CHECK (relay IN (0, 1)),
          proven INTEGER NOT NULL DEFAULT 0 CHECK (proven IN (0, 1)),
          held INTEGER NOT NULL DEFAULT 0 CHECK (held IN (0, 1)),
          credited INTEGER NOT NULL DEFAULT 0 CHECK (credited IN (0, 1)),
          device TEXT,
          net TEXT,
          seen_by INTEGER NOT NULL DEFAULT 0,
          name TEXT,
          seconds INTEGER NOT NULL DEFAULT 0,
          PRIMARY KEY (account_id, server)
        );
        CREATE INDEX presence_online_server ON presence_online(server);
        CREATE TABLE presence_sessions (
          id INTEGER PRIMARY KEY AUTOINCREMENT,
          account_id INTEGER NOT NULL REFERENCES accounts(id) ON DELETE CASCADE,
          server TEXT NOT NULL,
          started_at INTEGER NOT NULL,
          ended_at INTEGER NOT NULL,
          seconds INTEGER NOT NULL,
          seen_by INTEGER NOT NULL,
          name TEXT
        );
        CREATE INDEX presence_sessions_account ON presence_sessions(account_id, ended_at);
        CREATE INDEX presence_sessions_ended ON presence_sessions(ended_at);
        CREATE TABLE presence_playtime (
          account_id INTEGER NOT NULL REFERENCES accounts(id) ON DELETE CASCADE,
          server TEXT NOT NULL,
          seconds INTEGER NOT NULL DEFAULT 0,
          first_seen INTEGER NOT NULL,
          last_seen INTEGER NOT NULL,
          PRIMARY KEY (account_id, server)
        );
        CREATE TABLE presence_devices (
          account_id INTEGER NOT NULL REFERENCES accounts(id) ON DELETE CASCADE,
          device TEXT NOT NULL,
          status TEXT NOT NULL CHECK (status IN ('bound', 'allowed')),
          first_seen INTEGER NOT NULL,
          last_seen INTEGER NOT NULL,
          set_by INTEGER REFERENCES accounts(id) ON DELETE SET NULL,
          PRIMARY KEY (account_id, device)
        );
        CREATE TABLE presence_flags (
          id INTEGER PRIMARY KEY AUTOINCREMENT,
          account_id INTEGER NOT NULL REFERENCES accounts(id) ON DELETE CASCADE,
          kind TEXT NOT NULL CHECK (kind IN ('second_device', 'bad_proof', 'stale_proof', 'concurrent')),
          about TEXT NOT NULL,
          server TEXT,
          other_server TEXT,
          device TEXT,
          net_known INTEGER,
          detail TEXT,
          first_at INTEGER NOT NULL,
          last_at INTEGER NOT NULL,
          count INTEGER NOT NULL DEFAULT 1,
          status TEXT NOT NULL DEFAULT 'open' CHECK (status IN ('open', 'resolved')),
          resolved_at INTEGER,
          resolved_by INTEGER REFERENCES accounts(id) ON DELETE SET NULL,
          note TEXT
        );
        CREATE UNIQUE INDEX presence_flags_one_open ON presence_flags(account_id, kind, about) WHERE status = 'open';
        CREATE INDEX presence_flags_list ON presence_flags(status, last_at);
        CREATE TABLE presence_nets (
          account_id INTEGER NOT NULL REFERENCES accounts(id) ON DELETE CASCADE,
          net TEXT NOT NULL,
          first_seen INTEGER NOT NULL,
          last_seen INTEGER NOT NULL,
          PRIMARY KEY (account_id, net)
        );
        CREATE INDEX presence_nets_seen ON presence_nets(last_seen);
      `);
    },
  },
  {
    version: 2,
    description: "presence: enrollment, communities, sanctions, messages, shared data",
    up(db) {
      db.exec(`
        ALTER TABLE presence_online ADD COLUMN slot INTEGER;
        ALTER TABLE presence_servers ADD COLUMN name TEXT;
        ALTER TABLE presence_servers ADD COLUMN humans INTEGER;
        ALTER TABLE presence_servers ADD COLUMN max INTEGER;
        CREATE TABLE presence_enrolled (
          server TEXT PRIMARY KEY,
          server_id TEXT NOT NULL UNIQUE,
          live_salt TEXT,
          live_since INTEGER,
          approved INTEGER NOT NULL DEFAULT 0 CHECK (approved IN (0, 1)),
          approved_by INTEGER REFERENCES accounts(id) ON DELETE SET NULL,
          pend_salt TEXT,
          pend_code TEXT,
          pend_at INTEGER,
          probe_at INTEGER,
          blocked INTEGER NOT NULL DEFAULT 0 CHECK (blocked IN (0, 1)),
          created_at INTEGER NOT NULL,
          last_report INTEGER
        );
        CREATE TABLE presence_server_flags (
          id INTEGER PRIMARY KEY AUTOINCREMENT,
          server TEXT NOT NULL,
          kind TEXT NOT NULL CHECK (kind IN ('re_enrolled', 'pending_approval')),
          detail TEXT,
          first_at INTEGER NOT NULL,
          last_at INTEGER NOT NULL,
          count INTEGER NOT NULL DEFAULT 1,
          status TEXT NOT NULL DEFAULT 'open' CHECK (status IN ('open', 'resolved')),
          resolved_at INTEGER,
          resolved_by INTEGER REFERENCES accounts(id) ON DELETE SET NULL
        );
        CREATE UNIQUE INDEX presence_server_flags_one_open ON presence_server_flags(server, kind) WHERE status = 'open';
        CREATE TABLE presence_nonces (
          server TEXT NOT NULL,
          nonce TEXT NOT NULL,
          at INTEGER NOT NULL,
          PRIMARY KEY (server, nonce)
        );
        CREATE INDEX presence_nonces_at ON presence_nonces(at);
        CREATE TABLE presence_communities (
          id INTEGER PRIMARY KEY AUTOINCREMENT,
          slug TEXT NOT NULL UNIQUE,
          name TEXT NOT NULL,
          owner_id INTEGER REFERENCES accounts(id) ON DELETE SET NULL,
          chat INTEGER NOT NULL DEFAULT 1 CHECK (chat IN (0, 1)),
          chat_proof INTEGER NOT NULL DEFAULT 0 CHECK (chat_proof IN (0, 1)),
          data_proof INTEGER NOT NULL DEFAULT 0 CHECK (data_proof IN (0, 1)),
          created_at INTEGER NOT NULL
        );
        CREATE TABLE presence_community_staff (
          community_id INTEGER NOT NULL REFERENCES presence_communities(id) ON DELETE CASCADE,
          account_id INTEGER NOT NULL REFERENCES accounts(id) ON DELETE CASCADE,
          added_by INTEGER REFERENCES accounts(id) ON DELETE SET NULL,
          added_at INTEGER NOT NULL,
          PRIMARY KEY (community_id, account_id)
        );
        CREATE TABLE presence_community_servers (
          server TEXT PRIMARY KEY,
          community_id INTEGER NOT NULL REFERENCES presence_communities(id) ON DELETE CASCADE,
          tag TEXT NOT NULL,
          read_only INTEGER NOT NULL DEFAULT 0 CHECK (read_only IN (0, 1)),
          linked_at INTEGER NOT NULL,
          linked_by INTEGER REFERENCES accounts(id) ON DELETE SET NULL
        );
        CREATE INDEX presence_community_servers_c ON presence_community_servers(community_id);
        CREATE TABLE presence_claims (
          code_hash TEXT PRIMARY KEY,
          server TEXT NOT NULL,
          expires_at INTEGER NOT NULL
        );
        CREATE TABLE presence_sanctions (
          id INTEGER PRIMARY KEY AUTOINCREMENT,
          community_id INTEGER REFERENCES presence_communities(id) ON DELETE CASCADE,
          account_id INTEGER NOT NULL REFERENCES accounts(id) ON DELETE CASCADE,
          kind TEXT NOT NULL CHECK (kind IN ('ban', 'mute')),
          reason TEXT,
          created_by INTEGER REFERENCES accounts(id) ON DELETE SET NULL,
          created_at INTEGER NOT NULL,
          until INTEGER,
          revoked_at INTEGER,
          revoked_by INTEGER REFERENCES accounts(id) ON DELETE SET NULL
        );
        CREATE INDEX presence_sanctions_account ON presence_sanctions(account_id, kind);
        CREATE TABLE presence_kicks (
          id INTEGER PRIMARY KEY AUTOINCREMENT,
          community_id INTEGER REFERENCES presence_communities(id) ON DELETE CASCADE,
          account_id INTEGER NOT NULL REFERENCES accounts(id) ON DELETE CASCADE,
          reason TEXT,
          created_at INTEGER NOT NULL,
          done_at INTEGER
        );
        CREATE TABLE presence_messages (
          id INTEGER PRIMARY KEY AUTOINCREMENT,
          community_id INTEGER REFERENCES presence_communities(id) ON DELETE CASCADE,
          kind TEXT NOT NULL CHECK (kind IN ('chat', 'announce')),
          source TEXT NOT NULL CHECK (source IN ('game', 'web', 'admin')),
          server TEXT,
          tag TEXT NOT NULL,
          account_id INTEGER REFERENCES accounts(id) ON DELETE SET NULL,
          name TEXT NOT NULL,
          text TEXT NOT NULL,
          created_at INTEGER NOT NULL,
          deleted_at INTEGER,
          deleted_by INTEGER REFERENCES accounts(id) ON DELETE SET NULL
        );
        CREATE INDEX presence_messages_c ON presence_messages(community_id, id);
        CREATE TABLE presence_data (
          community_id INTEGER NOT NULL REFERENCES presence_communities(id) ON DELETE CASCADE,
          account_id INTEGER NOT NULL REFERENCES accounts(id) ON DELETE CASCADE,
          key TEXT NOT NULL,
          value TEXT NOT NULL,
          version INTEGER NOT NULL,
          updated_at INTEGER NOT NULL,
          updated_by TEXT NOT NULL,
          PRIMARY KEY (community_id, account_id, key)
        );
        CREATE TABLE presence_data_log (
          id INTEGER PRIMARY KEY AUTOINCREMENT,
          community_id INTEGER NOT NULL REFERENCES presence_communities(id) ON DELETE CASCADE,
          account_id INTEGER NOT NULL REFERENCES accounts(id) ON DELETE CASCADE,
          key TEXT NOT NULL,
          old_value TEXT,
          new_value TEXT,
          old_version INTEGER NOT NULL,
          new_version INTEGER NOT NULL,
          server TEXT NOT NULL,
          at INTEGER NOT NULL
        );
        CREATE INDEX presence_data_log_c ON presence_data_log(community_id, at);
      `);
    },
  },
  {
    version: 3,
    description: "presence: community membership, visibility, members-only servers",
    up(db) {
      db.exec(`
        ALTER TABLE presence_communities ADD COLUMN join_mode TEXT NOT NULL DEFAULT 'open' CHECK (join_mode IN ('open', 'request', 'invite'));
        ALTER TABLE presence_communities ADD COLUMN visibility TEXT NOT NULL DEFAULT 'listed' CHECK (visibility IN ('listed', 'unlisted', 'private'));
        ALTER TABLE presence_communities ADD COLUMN whitelist INTEGER NOT NULL DEFAULT 0 CHECK (whitelist IN (0, 1));
        ALTER TABLE presence_communities ADD COLUMN whitelist_proof INTEGER NOT NULL DEFAULT 0 CHECK (whitelist_proof IN (0, 1));
        CREATE TABLE presence_community_members (
          community_id INTEGER NOT NULL REFERENCES presence_communities(id) ON DELETE CASCADE,
          account_id INTEGER NOT NULL REFERENCES accounts(id) ON DELETE CASCADE,
          joined_at INTEGER NOT NULL,
          added_by INTEGER REFERENCES accounts(id) ON DELETE SET NULL,
          PRIMARY KEY (community_id, account_id)
        );
        CREATE INDEX presence_community_members_a ON presence_community_members(account_id);
        CREATE TABLE presence_community_requests (
          community_id INTEGER NOT NULL REFERENCES presence_communities(id) ON DELETE CASCADE,
          account_id INTEGER NOT NULL REFERENCES accounts(id) ON DELETE CASCADE,
          created_at INTEGER NOT NULL,
          PRIMARY KEY (community_id, account_id)
        );
        CREATE TABLE presence_community_invites (
          community_id INTEGER NOT NULL REFERENCES presence_communities(id) ON DELETE CASCADE,
          account_id INTEGER NOT NULL REFERENCES accounts(id) ON DELETE CASCADE,
          invited_by INTEGER REFERENCES accounts(id) ON DELETE SET NULL,
          created_at INTEGER NOT NULL,
          PRIMARY KEY (community_id, account_id)
        );
        CREATE INDEX presence_community_invites_a ON presence_community_invites(account_id);
        INSERT OR IGNORE INTO presence_community_members (community_id, account_id, joined_at, added_by)
          SELECT id, owner_id, created_at, NULL FROM presence_communities WHERE owner_id IS NOT NULL;
        INSERT OR IGNORE INTO presence_community_members (community_id, account_id, joined_at, added_by)
          SELECT community_id, account_id, added_at, added_by FROM presence_community_staff;
      `);
    },
  },
  {
    version: 4,
    description: "presence: the ID proof's nonces, issued by h9web",
    up(db) {
      db.exec(`
        CREATE TABLE presence_proof_nonces (
          nonce TEXT PRIMARY KEY,
          server TEXT NOT NULL,
          issued_at INTEGER NOT NULL
        );
        CREATE INDEX presence_proof_nonces_at ON presence_proof_nonces(issued_at);
      `);
    },
  },
  {
    version: 5,
    description: "presence: rated play (compete.js): flags, matches, players, ratings, deltas",
    up(db) {
      // compete_servers      a rated server's flags: network (NETWORK LADDER, an H9 site admin's)
      //                      and ladder_community (COUNTS FOR THE LADDER: the community it counts
      //                      for, while it is linked there); last_match, when its last one began
      // compete_communities  ladder: the community's staff turned its ladder on
      // compete_matches      one per match: scopes is the space-separated scopes it counts in
      //                      ("s:<address>", "c:<community id>", "n"), fixed at its start and
      //                      emptied by a void; seq, the last batch of kills taken; kills and
      //                      unrated_kills, how many moved ratings and how many could not; rated,
      //                      whether its result did; why, why not
      // compete_players      a proven account's part in a match (nobody else gets a row); NULL
      //                      account_id once the account is deleted ("a deleted player")
      // compete_ratings      per scope, ladder and account; decayed_at, the day (unix days) the
      //                      last decay was taken up to, NULL while the player is active
      // compete_deltas       what each match gave and took per scope and account, for a void
      // compete_pairs        kills one account scored on another per day, for pairKillsPerDay
      // compete_disputes     a player's DISPUTE of a match, until an H9 admin resolves it
      db.exec(`
        CREATE TABLE compete_servers (
          server TEXT PRIMARY KEY,
          network INTEGER NOT NULL DEFAULT 0 CHECK (network IN (0, 1)),
          network_by INTEGER REFERENCES accounts(id) ON DELETE SET NULL,
          network_at INTEGER,
          ladder_community INTEGER REFERENCES presence_communities(id) ON DELETE SET NULL,
          last_match INTEGER
        );
        CREATE TABLE compete_communities (
          community_id INTEGER PRIMARY KEY REFERENCES presence_communities(id) ON DELETE CASCADE,
          ladder INTEGER NOT NULL DEFAULT 0 CHECK (ladder IN (0, 1)),
          set_by INTEGER REFERENCES accounts(id) ON DELETE SET NULL,
          set_at INTEGER
        );
        CREATE TABLE compete_matches (
          id INTEGER PRIMARY KEY AUTOINCREMENT,
          server TEXT NOT NULL,
          community_id INTEGER REFERENCES presence_communities(id) ON DELETE SET NULL,
          scopes TEXT NOT NULL,
          ladder TEXT NOT NULL CHECK (ladder IN ('match', 'dm')),
          map TEXT,
          mode TEXT,
          started_at INTEGER NOT NULL,
          last_at INTEGER NOT NULL,
          ended_at INTEGER,
          status TEXT NOT NULL DEFAULT 'open' CHECK (status IN ('open', 'over', 'voided')),
          how TEXT CHECK (how IN ('finished', 'forfeit', 'cancelled', 'abandoned')),
          winner INTEGER,
          score1 INTEGER,
          score2 INTEGER,
          rounds INTEGER,
          rated INTEGER NOT NULL DEFAULT 0 CHECK (rated IN (0, 1)),
          why TEXT,
          seq INTEGER NOT NULL DEFAULT 0,
          kills INTEGER NOT NULL DEFAULT 0,
          unrated_kills INTEGER NOT NULL DEFAULT 0,
          humans INTEGER,
          bots INTEGER,
          voided_by INTEGER REFERENCES accounts(id) ON DELETE SET NULL,
          voided_at INTEGER,
          void_note TEXT
        );
        CREATE INDEX compete_matches_server ON compete_matches(server, started_at);
        CREATE INDEX compete_matches_open ON compete_matches(status, last_at);
        CREATE TABLE compete_players (
          id INTEGER PRIMARY KEY AUTOINCREMENT,
          match_id INTEGER NOT NULL REFERENCES compete_matches(id) ON DELETE CASCADE,
          account_id INTEGER REFERENCES accounts(id) ON DELETE SET NULL,
          side INTEGER NOT NULL DEFAULT 0,
          kills INTEGER NOT NULL DEFAULT 0,
          deaths INTEGER NOT NULL DEFAULT 0,
          headshots INTEGER NOT NULL DEFAULT 0,
          teamkills INTEGER NOT NULL DEFAULT 0,
          rounds INTEGER NOT NULL DEFAULT 0,
          seconds INTEGER NOT NULL DEFAULT 0,
          left_early INTEGER NOT NULL DEFAULT 0 CHECK (left_early IN (0, 1)),
          result TEXT CHECK (result IN ('win', 'loss', 'left')),
          place INTEGER
        );
        CREATE UNIQUE INDEX compete_players_one ON compete_players(match_id, account_id);
        CREATE INDEX compete_players_account ON compete_players(account_id, match_id);
        CREATE TABLE compete_ratings (
          scope TEXT NOT NULL,
          ladder TEXT NOT NULL CHECK (ladder IN ('match', 'dm')),
          account_id INTEGER NOT NULL REFERENCES accounts(id) ON DELETE CASCADE,
          elo INTEGER NOT NULL,
          kills INTEGER NOT NULL DEFAULT 0,
          deaths INTEGER NOT NULL DEFAULT 0,
          headshots INTEGER NOT NULL DEFAULT 0,
          wins INTEGER NOT NULL DEFAULT 0,
          losses INTEGER NOT NULL DEFAULT 0,
          matches INTEGER NOT NULL DEFAULT 0,
          last_at INTEGER NOT NULL,
          decayed_at INTEGER,
          PRIMARY KEY (scope, ladder, account_id)
        );
        CREATE INDEX compete_ratings_board ON compete_ratings(scope, ladder, elo);
        CREATE INDEX compete_ratings_account ON compete_ratings(account_id);
        CREATE TABLE compete_deltas (
          match_id INTEGER NOT NULL REFERENCES compete_matches(id) ON DELETE CASCADE,
          scope TEXT NOT NULL,
          account_id INTEGER NOT NULL REFERENCES accounts(id) ON DELETE CASCADE,
          delta INTEGER NOT NULL DEFAULT 0,
          kills INTEGER NOT NULL DEFAULT 0,
          deaths INTEGER NOT NULL DEFAULT 0,
          headshots INTEGER NOT NULL DEFAULT 0,
          wins INTEGER NOT NULL DEFAULT 0,
          losses INTEGER NOT NULL DEFAULT 0,
          matches INTEGER NOT NULL DEFAULT 0,
          PRIMARY KEY (match_id, scope, account_id)
        );
        CREATE TABLE compete_pairs (
          day INTEGER NOT NULL,
          killer INTEGER NOT NULL,
          victim INTEGER NOT NULL,
          n INTEGER NOT NULL,
          PRIMARY KEY (day, killer, victim)
        );
        CREATE TABLE compete_disputes (
          id INTEGER PRIMARY KEY AUTOINCREMENT,
          match_id INTEGER NOT NULL REFERENCES compete_matches(id) ON DELETE CASCADE,
          account_id INTEGER REFERENCES accounts(id) ON DELETE SET NULL,
          reason TEXT,
          at INTEGER NOT NULL,
          status TEXT NOT NULL DEFAULT 'open' CHECK (status IN ('open', 'resolved')),
          resolved_by INTEGER REFERENCES accounts(id) ON DELETE SET NULL,
          resolved_at INTEGER,
          note TEXT
        );
      `);
    },
  },
  {
    version: 6,
    description: "presence: open community chat, the Discord relay, game copies of JPEG and WebP pictures",
    up(db) {
      // presence_messages takes a fourth source; SQLite changes a CHECK only by a new table. The
      // ids and the AUTOINCREMENT counter go across, so no server's "since" ever sees an id twice.
      db.exec(`
        ALTER TABLE presence_communities ADD COLUMN chat_open INTEGER NOT NULL DEFAULT 0 CHECK (chat_open IN (0, 1));
        ALTER TABLE presence_communities ADD COLUMN discord_channel TEXT;
        ALTER TABLE presence_communities ADD COLUMN discord_by INTEGER REFERENCES accounts(id) ON DELETE SET NULL;
        ALTER TABLE presence_communities ADD COLUMN discord_at INTEGER;
        ALTER TABLE presence_communities ADD COLUMN discord_last TEXT;
        CREATE TABLE presence_messages_v6 (
          id INTEGER PRIMARY KEY AUTOINCREMENT,
          community_id INTEGER REFERENCES presence_communities(id) ON DELETE CASCADE,
          kind TEXT NOT NULL CHECK (kind IN ('chat', 'announce')),
          source TEXT NOT NULL CHECK (source IN ('game', 'web', 'admin', 'discord')),
          server TEXT,
          tag TEXT NOT NULL,
          account_id INTEGER REFERENCES accounts(id) ON DELETE SET NULL,
          name TEXT NOT NULL,
          text TEXT NOT NULL,
          created_at INTEGER NOT NULL,
          deleted_at INTEGER,
          deleted_by INTEGER REFERENCES accounts(id) ON DELETE SET NULL
        );
        INSERT INTO presence_messages_v6 (id, community_id, kind, source, server, tag, account_id, name, text, created_at, deleted_at, deleted_by)
          SELECT id, community_id, kind, source, server, tag, account_id, name, text, created_at, deleted_at, deleted_by FROM presence_messages;
        DELETE FROM sqlite_sequence WHERE name = 'presence_messages_v6';
        INSERT INTO sqlite_sequence (name, seq) SELECT 'presence_messages_v6', seq FROM sqlite_sequence WHERE name = 'presence_messages';
        DROP TABLE presence_messages;
        ALTER TABLE presence_messages_v6 RENAME TO presence_messages;
        CREATE INDEX presence_messages_c ON presence_messages(community_id, id);
        CREATE TABLE presence_game_pictures (
          account_id INTEGER PRIMARY KEY REFERENCES accounts(id) ON DELETE CASCADE,
          version INTEGER NOT NULL,
          png BLOB NOT NULL,
          made_at INTEGER NOT NULL
        );
      `);
    },
  },
  {
    version: 7,
    description: "presence: Create Game servers enrolled by their own player's ID proof",
    up(db) {
      db.exec(`
        ALTER TABLE presence_enrolled ADD COLUMN listen INTEGER NOT NULL DEFAULT 0 CHECK (listen IN (0, 1));
        ALTER TABLE presence_enrolled ADD COLUMN pend_listen INTEGER NOT NULL DEFAULT 0 CHECK (pend_listen IN (0, 1));
        ALTER TABLE presence_enrolled ADD COLUMN owner_id INTEGER REFERENCES accounts(id) ON DELETE SET NULL;
      `);
    },
  },
  {
    version: 8,
    description: "presence: account levels Lv 0-99 from the H9 ladder (compete.js)",
    up(db) {
      // compete_config   the site admins' settings for levels: key and value as text (the rule,
      //                  "elo" or "career", and each rule's tuning); a key not there takes its default
      // compete_xp       a career's experience: what each match counted on the H9 ladder gave each
      //                  player, so a void takes back exactly that match's
      // compete_levels   each account's level, worked out again whenever its H9 ladder rating, its
      //                  experience or the settings change: what the report answer and the site show
      db.exec(`
        CREATE TABLE compete_config (
          key TEXT PRIMARY KEY,
          value TEXT NOT NULL,
          set_by INTEGER REFERENCES accounts(id) ON DELETE SET NULL,
          set_at INTEGER
        );
        CREATE TABLE compete_xp (
          match_id INTEGER NOT NULL REFERENCES compete_matches(id) ON DELETE CASCADE,
          account_id INTEGER NOT NULL REFERENCES accounts(id) ON DELETE CASCADE,
          xp INTEGER NOT NULL,
          PRIMARY KEY (match_id, account_id)
        );
        CREATE INDEX compete_xp_account ON compete_xp(account_id);
        CREATE TABLE compete_levels (
          account_id INTEGER PRIMARY KEY REFERENCES accounts(id) ON DELETE CASCADE,
          level INTEGER NOT NULL,
          xp INTEGER NOT NULL DEFAULT 0,
          rule TEXT NOT NULL,
          updated_at INTEGER NOT NULL
        );
      `);
    },
  },
  {
    version: 9,
    description: "presence: competitive seasons (compete.js): the season under way and the ones archived",
    up(db) {
      // compete_seasons            one row a season, numbered from 1; ended_at and ended_by once a
      //                            site admin reset it, backup: the database copy made right before
      // compete_season_standings   a season's final standings, per scope and ladder, as the reset
      //                            found them; account_id NULL once the account is deleted
      // compete_matches.season     the season a match was played in
      db.exec(`
        CREATE TABLE compete_seasons (
          id INTEGER PRIMARY KEY,
          started_at INTEGER NOT NULL,
          ended_at INTEGER,
          ended_by INTEGER REFERENCES accounts(id) ON DELETE SET NULL,
          backup TEXT
        );
        INSERT INTO compete_seasons (id, started_at)
          VALUES (1, COALESCE((SELECT MIN(started_at) FROM compete_matches), CAST(strftime('%s', 'now') AS INTEGER)));
        CREATE TABLE compete_season_standings (
          season_id INTEGER NOT NULL REFERENCES compete_seasons(id) ON DELETE CASCADE,
          scope TEXT NOT NULL,
          ladder TEXT NOT NULL,
          rank INTEGER NOT NULL,
          account_id INTEGER REFERENCES accounts(id) ON DELETE SET NULL,
          elo INTEGER NOT NULL,
          kills INTEGER NOT NULL DEFAULT 0,
          deaths INTEGER NOT NULL DEFAULT 0,
          headshots INTEGER NOT NULL DEFAULT 0,
          wins INTEGER NOT NULL DEFAULT 0,
          losses INTEGER NOT NULL DEFAULT 0,
          matches INTEGER NOT NULL DEFAULT 0,
          level INTEGER NOT NULL DEFAULT 0,
          PRIMARY KEY (season_id, scope, ladder, rank)
        );
        ALTER TABLE compete_matches ADD COLUMN season INTEGER NOT NULL DEFAULT 1;
      `);
    },
  },
  {
    version: 10,
    description: "presence: assists in rated play (compete.js): each player's in a match, each table's sum, a match's share for a void",
    up(db) {
      // compete_players.assists           the player's assists in the match, as the server's end
      //                                   report counts them (ts_matchmode's); NULL when it counts none
      // compete_ratings.assists           the table's sum over its matches; NULL until a match brings one
      // compete_deltas.assists            what a match added to the table, so a void takes it back
      // compete_season_standings.assists  the archived sum
      db.exec(`
        ALTER TABLE compete_players ADD COLUMN assists INTEGER;
        ALTER TABLE compete_ratings ADD COLUMN assists INTEGER;
        ALTER TABLE compete_deltas ADD COLUMN assists INTEGER NOT NULL DEFAULT 0;
        ALTER TABLE compete_season_standings ADD COLUMN assists INTEGER;
      `);
    },
  },
  {
    version: 11,
    description: "presence: ranked play on every server (compete.js): UNRANKED servers, and admins' rank adjustments",
    up(db) {
      // compete_servers.unranked   1: an H9 site admin marked the server UNRANKED, and it feeds no
      //                            table from then on; every other enrolled server counts, for the
      //                            H9 ladder too (network, the old NETWORK LADDER flag, is not read)
      // compete_adjustments        an admin's change to an account's rank: a table's rating set or
      //                            moved (field elo, with its scope and ladder), or the career
      //                            experience (field xp, which adds after - before to the career's
      //                            sum); the note, who and when
      db.exec(`
        ALTER TABLE compete_servers ADD COLUMN unranked INTEGER NOT NULL DEFAULT 0;
        ALTER TABLE compete_servers ADD COLUMN unranked_by INTEGER REFERENCES accounts(id) ON DELETE SET NULL;
        ALTER TABLE compete_servers ADD COLUMN unranked_at INTEGER;
        CREATE TABLE compete_adjustments (
          id INTEGER PRIMARY KEY,
          account_id INTEGER NOT NULL REFERENCES accounts(id) ON DELETE CASCADE,
          field TEXT NOT NULL,
          scope TEXT,
          ladder TEXT,
          before INTEGER NOT NULL,
          after INTEGER NOT NULL,
          note TEXT NOT NULL,
          by_id INTEGER REFERENCES accounts(id) ON DELETE SET NULL,
          at INTEGER NOT NULL,
          season INTEGER NOT NULL DEFAULT 1
        );
        CREATE INDEX compete_adjustments_account ON compete_adjustments(account_id, at);
      `);
    },
  },
  {
    version: 12,
    description: "presence: the official preset (preset.js): the allowlist, and the plugin list each server reports",
    up(db) {
      db.exec(`
        CREATE TABLE presence_preset (
          kind TEXT NOT NULL CHECK (kind IN ('amxx', 'module', 'meta')),
          file TEXT NOT NULL,
          sha256 TEXT NOT NULL,
          version TEXT,
          optional INTEGER NOT NULL DEFAULT 0 CHECK (optional IN (0, 1)),
          note TEXT,
          added_by INTEGER REFERENCES accounts(id) ON DELETE SET NULL,
          added_at INTEGER NOT NULL,
          PRIMARY KEY (kind, file, sha256)
        );
        ALTER TABLE presence_servers ADD COLUMN plugins TEXT;
        ALTER TABLE presence_servers ADD COLUMN plugins_at INTEGER;
        ALTER TABLE presence_servers ADD COLUMN opted_out INTEGER NOT NULL DEFAULT 0 CHECK (opted_out IN (0, 1));
      `);
    },
  },
  {
    version: 13,
    description: "compete: indexes for the day's limits on experience and on H9 ladder points (compete.js)",
    up(db) {
      db.exec(`
        CREATE INDEX compete_deltas_account ON compete_deltas(account_id, scope);
        CREATE INDEX compete_matches_started ON compete_matches(started_at);
      `);
    },
  },
  {
    version: 14,
    description: "presence: community chat and shared data need proven players unless the owner switches that off (community.js)",
    up(db) {
      db.exec("UPDATE presence_communities SET chat_proof = 1, data_proof = 1");
    },
  },
  {
    version: 15,
    description: "presence: the official preset per game mode (preset.js)",
    up(db) {
      // presence_preset's key gains a column, which SQLite does by a new table; nothing points at this one
      db.exec(`
        CREATE TABLE presence_preset_v15 (
          kind TEXT NOT NULL CHECK (kind IN ('amxx', 'module', 'meta')),
          file TEXT NOT NULL,
          sha256 TEXT NOT NULL,
          game_mode TEXT NOT NULL DEFAULT '*' COLLATE NOCASE,
          version TEXT,
          optional INTEGER NOT NULL DEFAULT 0 CHECK (optional IN (0, 1)),
          note TEXT,
          added_by INTEGER REFERENCES accounts(id) ON DELETE SET NULL,
          added_at INTEGER NOT NULL,
          PRIMARY KEY (kind, file, sha256, game_mode)
        );
        INSERT INTO presence_preset_v15 (kind, file, sha256, game_mode, version, optional, note, added_by, added_at)
          SELECT kind, file, sha256, '*', version, optional, note, added_by, added_at FROM presence_preset;
        DROP TABLE presence_preset;
        ALTER TABLE presence_preset_v15 RENAME TO presence_preset;
        ALTER TABLE presence_servers ADD COLUMN preset TEXT;
      `);
    },
  },
  {
    version: 16,
    description: "arp: the central roleplay store, one for all of HAVOC 9: characters, containers and their items, central admins, the log (arp.js)",
    up(db) {
      // One store for every authenticated HAVOC 9 server that has not opted out. A character is leased to one
      // server at a time (lease_server, lease_until); rev counts its saves, and a save names the rev it
      // read. A container is one place items are kept (a character's inventory or bank, a house stash,
      // later a ship's hold or a crate); its items are rows, and a move between two containers is one
      // transaction.
      db.exec(`
        CREATE TABLE arp_characters (
          id INTEGER PRIMARY KEY AUTOINCREMENT,
          account_id INTEGER NOT NULL REFERENCES accounts(id) ON DELETE CASCADE,
          slot INTEGER NOT NULL CHECK (slot >= 1 AND slot <= 8),
          name TEXT NOT NULL,
          money INTEGER NOT NULL DEFAULT 0 CHECK (money >= 0),
          bank INTEGER NOT NULL DEFAULT 0,
          data TEXT NOT NULL DEFAULT '{}',
          rev INTEGER NOT NULL DEFAULT 1,
          lease_server TEXT,
          lease_until INTEGER,
          last_server TEXT,
          created_at INTEGER NOT NULL,
          updated_at INTEGER NOT NULL,
          UNIQUE (account_id, slot)
        );
        CREATE INDEX arp_characters_lease ON arp_characters(lease_server);
        CREATE TABLE arp_containers (
          id INTEGER PRIMARY KEY AUTOINCREMENT,
          kind TEXT NOT NULL CHECK (kind IN ('inventory', 'bank', 'stash', 'hold', 'crate')),
          character_id INTEGER REFERENCES arp_characters(id) ON DELETE CASCADE,
          label TEXT NOT NULL DEFAULT '',
          rev INTEGER NOT NULL DEFAULT 1,
          created_at INTEGER NOT NULL
        );
        CREATE INDEX arp_containers_character ON arp_containers(character_id);
        CREATE TABLE arp_items (
          container_id INTEGER NOT NULL REFERENCES arp_containers(id) ON DELETE CASCADE,
          item TEXT NOT NULL,
          num INTEGER NOT NULL CHECK (num > 0),
          PRIMARY KEY (container_id, item)
        );
        CREATE TABLE arp_admins (
          account_id INTEGER NOT NULL REFERENCES accounts(id) ON DELETE CASCADE,
          flags TEXT NOT NULL,
          added_by INTEGER REFERENCES accounts(id) ON DELETE SET NULL,
          added_at INTEGER NOT NULL,
          PRIMARY KEY (account_id)
        );
        CREATE TABLE arp_log (
          id INTEGER PRIMARY KEY AUTOINCREMENT,
          account_id INTEGER,
          character_id INTEGER,
          server TEXT,
          action TEXT NOT NULL,
          detail TEXT,
          at INTEGER NOT NULL
        );
        CREATE INDEX arp_log_character ON arp_log(character_id, at);
        CREATE TABLE arp_servers (
          server TEXT PRIMARY KEY,
          blocked INTEGER NOT NULL DEFAULT 0 CHECK (blocked IN (0, 1)),
          reason TEXT,
          by_id INTEGER REFERENCES accounts(id) ON DELETE SET NULL,
          at INTEGER NOT NULL
        );
        CREATE TABLE arp_flow (
          server TEXT NOT NULL,
          at INTEGER NOT NULL,
          money INTEGER NOT NULL,
          items INTEGER NOT NULL
        );
        CREATE INDEX arp_flow_server ON arp_flow(server, at);
      `);
    },
  },
  {
    // the career experience of the adventure's and roleplay's characters (compete.js): each level of a character once an account
    version: 17,
    up(db) {
      db.exec(`
        CREATE TABLE compete_character_xp (
          account_id INTEGER NOT NULL REFERENCES accounts(id) ON DELETE CASCADE,
          character TEXT NOT NULL,
          level INTEGER NOT NULL,
          xp INTEGER NOT NULL,
          server TEXT NOT NULL,
          at INTEGER NOT NULL,
          PRIMARY KEY (account_id, character, level)
        );
        CREATE INDEX compete_character_xp_server ON compete_character_xp(server, at);
      `);
    },
  },
  {
    version: 18,
    description: "arp: the adventure levels a server's saves gain, counted as its money and items are (arp.js)",
    up(db) {
      db.exec("ALTER TABLE arp_flow ADD COLUMN levels INTEGER NOT NULL DEFAULT 0");
    },
  },
  {
    version: 19,
    description: "arp: ships, their crew, deeds and cargo, the same on every server (arpships.js)",
    up(db) {
      // state: 0 stashed, 1 docked at server, map and bay, 2 recalled until due, 8 a number a server may use for its next
      // ship, 9 scuttled (the row stays, so a number is never used again). owner and member: c<character>, a<account>, or
      // empty. custody: the server that had the deed in its game last. lease_rev: the rev as its holder last read it.
      db.exec("ALTER TABLE arp_characters ADD COLUMN lease_rev INTEGER NOT NULL DEFAULT 1");
      db.exec(`
        CREATE TABLE arp_ships (
          id INTEGER PRIMARY KEY AUTOINCREMENT,
          kind TEXT NOT NULL DEFAULT '',
          name TEXT NOT NULL DEFAULT '',
          owner TEXT NOT NULL DEFAULT '',
          owner_name TEXT NOT NULL DEFAULT '',
          deed INTEGER,
          state INTEGER NOT NULL DEFAULT 8,
          server TEXT,
          map TEXT NOT NULL DEFAULT '',
          bay INTEGER NOT NULL DEFAULT 0,
          fuel INTEGER NOT NULL DEFAULT 0,
          due INTEGER NOT NULL DEFAULT 0,
          price INTEGER NOT NULL DEFAULT 0,
          empty INTEGER NOT NULL DEFAULT 0,
          guns TEXT NOT NULL DEFAULT '',
          rev INTEGER NOT NULL DEFAULT 1,
          lease_server TEXT,
          lease_until INTEGER,
          lease_rev INTEGER NOT NULL DEFAULT 1,
          wanted_by TEXT,
          wanted_until INTEGER,
          created_at INTEGER NOT NULL,
          updated_at INTEGER NOT NULL
        );
        CREATE INDEX arp_ships_owner ON arp_ships(owner);
        CREATE INDEX arp_ships_server ON arp_ships(server);
        CREATE INDEX arp_ships_lease ON arp_ships(lease_server);
        CREATE TABLE arp_ship_deeds (
          num INTEGER PRIMARY KEY AUTOINCREMENT,
          ship_id INTEGER REFERENCES arp_ships(id) ON DELETE CASCADE,
          valid INTEGER NOT NULL DEFAULT 0 CHECK (valid IN (0, 1)),
          custody TEXT
        );
        CREATE INDEX arp_ship_deeds_ship ON arp_ship_deeds(ship_id);
        CREATE TABLE arp_ship_crew (
          ship_id INTEGER NOT NULL REFERENCES arp_ships(id) ON DELETE CASCADE,
          member TEXT NOT NULL,
          name TEXT NOT NULL,
          rights INTEGER NOT NULL,
          PRIMARY KEY (ship_id, member)
        );
        CREATE INDEX arp_ship_crew_member ON arp_ship_crew(member);
        CREATE TABLE arp_ship_cargo (
          ship_id INTEGER NOT NULL REFERENCES arp_ships(id) ON DELETE CASCADE,
          box INTEGER NOT NULL,
          cell INTEGER NOT NULL,
          item TEXT NOT NULL,
          num INTEGER NOT NULL CHECK (num > 0),
          PRIMARY KEY (ship_id, box, cell)
        );
        CREATE TABLE arp_owed (
          id INTEGER PRIMARY KEY AUTOINCREMENT,
          member TEXT NOT NULL,
          amount INTEGER NOT NULL CHECK (amount > 0),
          why TEXT NOT NULL,
          at INTEGER NOT NULL
        );
        CREATE INDEX arp_owed_member ON arp_owed(member);
      `);
    },
  },
  {
    version: 20,
    description: "arp: the factions that players make, the same on every server (arpfactions.js)",
    up(db) {
      // op_n: the last change to a faction this character made, with its answer; op_delta: what that put into its bank
      // account and its game server has not confirmed yet. gone: the row stays, so a number is never used again.
      db.exec(`
        ALTER TABLE arp_characters ADD COLUMN op_n INTEGER NOT NULL DEFAULT 0;
        ALTER TABLE arp_characters ADD COLUMN op_delta INTEGER NOT NULL DEFAULT 0;
        ALTER TABLE arp_characters ADD COLUMN op_answer TEXT;
        CREATE TABLE arp_factions (
          id INTEGER PRIMARY KEY AUTOINCREMENT,
          name TEXT NOT NULL,
          bank INTEGER NOT NULL DEFAULT 0 CHECK (bank >= 0),
          gone INTEGER NOT NULL DEFAULT 0 CHECK (gone IN (0, 1)),
          rev INTEGER NOT NULL DEFAULT 1,
          created_at INTEGER NOT NULL,
          updated_at INTEGER NOT NULL
        );
        CREATE UNIQUE INDEX arp_factions_name ON arp_factions(name COLLATE NOCASE) WHERE gone = 0;
        INSERT INTO sqlite_sequence (name, seq) VALUES ('arp_factions', 100000);
        CREATE TABLE arp_faction_ranks (
          faction_id INTEGER NOT NULL REFERENCES arp_factions(id) ON DELETE CASCADE,
          pos INTEGER NOT NULL,
          name TEXT NOT NULL,
          rights INTEGER NOT NULL,
          PRIMARY KEY (faction_id, pos)
        );
        CREATE TABLE arp_faction_members (
          character_id INTEGER PRIMARY KEY REFERENCES arp_characters(id) ON DELETE CASCADE,
          faction_id INTEGER NOT NULL REFERENCES arp_factions(id) ON DELETE CASCADE,
          rank INTEGER NOT NULL,
          joined_at INTEGER NOT NULL
        );
        CREATE INDEX arp_faction_members_faction ON arp_faction_members(faction_id, rank);
        CREATE TABLE arp_faction_invites (
          faction_id INTEGER NOT NULL REFERENCES arp_factions(id) ON DELETE CASCADE,
          character_id INTEGER NOT NULL REFERENCES arp_characters(id) ON DELETE CASCADE,
          until INTEGER NOT NULL,
          PRIMARY KEY (faction_id, character_id)
        );
      `);
    },
  },
  {
    version: 21,
    description: "arp: ships fly from one server to another with the people aboard (arptravel.js)",
    up(db) {
      // a server's map as a port; place: 1 for a place aboard, then x, y, z from the ship's origin, pitch and yaw
      db.exec(`
        CREATE TABLE arp_ports (
          server TEXT PRIMARY KEY,
          map TEXT NOT NULL,
          kinds TEXT NOT NULL,
          bays TEXT NOT NULL,
          closed INTEGER NOT NULL DEFAULT 0 CHECK (closed IN (0, 1)),
          at INTEGER NOT NULL
        );
        CREATE TABLE arp_trips (
          ship_id INTEGER PRIMARY KEY REFERENCES arp_ships(id) ON DELETE CASCADE,
          from_server TEXT NOT NULL,
          to_server TEXT NOT NULL,
          until INTEGER NOT NULL
        );
        CREATE INDEX arp_trips_to ON arp_trips(to_server);
        CREATE TABLE arp_trip_riders (
          character_id INTEGER PRIMARY KEY REFERENCES arp_characters(id) ON DELETE CASCADE,
          ship_id INTEGER NOT NULL REFERENCES arp_trips(ship_id) ON DELETE CASCADE,
          place TEXT NOT NULL
        );
        CREATE INDEX arp_trip_riders_ship ON arp_trip_riders(ship_id);
      `);
    },
  },
  {
    version: 22,
    description: "arp: ships in open space, guests, and boarding from the game's menu (arpspace.js)",
    up(db) {
      // pilot: the account that flies the trip, and runs the game when it leads to open space
      db.exec(`
        ALTER TABLE arp_trips ADD COLUMN pilot INTEGER NOT NULL DEFAULT 0;
        CREATE TABLE arp_ship_guests (
          ship_id INTEGER NOT NULL REFERENCES arp_ships(id) ON DELETE CASCADE,
          account_id INTEGER NOT NULL REFERENCES accounts(id) ON DELETE CASCADE,
          by_name TEXT NOT NULL,
          until INTEGER NOT NULL,
          told INTEGER NOT NULL DEFAULT 0 CHECK (told IN (0, 1)),
          PRIMARY KEY (ship_id, account_id)
        );
        CREATE INDEX arp_ship_guests_account ON arp_ship_guests(account_id);
        CREATE TABLE arp_boarding (
          account_id INTEGER PRIMARY KEY REFERENCES accounts(id) ON DELETE CASCADE,
          character_id INTEGER REFERENCES arp_characters(id) ON DELETE CASCADE,
          ship_id INTEGER NOT NULL REFERENCES arp_ships(id) ON DELETE CASCADE,
          server TEXT NOT NULL,
          until INTEGER NOT NULL
        );
      `);
    },
  },
  {
    version: 23,
    description: "arp: permanent death, and the ships of the dead (arpdeaths.js)",
    up(db) {
      // kept: the character as it was buried, as JSON. claim_until: the ship's owner is dead, and its crew can claim it until then
      db.exec(`
        CREATE TABLE arp_graves (
          id INTEGER PRIMARY KEY AUTOINCREMENT,
          character_id INTEGER NOT NULL,
          account_id INTEGER NOT NULL REFERENCES accounts(id) ON DELETE CASCADE,
          name TEXT NOT NULL,
          server TEXT,
          at INTEGER NOT NULL,
          kept TEXT NOT NULL,
          restored_at INTEGER
        );
        CREATE INDEX arp_graves_character ON arp_graves(character_id);
        CREATE INDEX arp_graves_account ON arp_graves(account_id);
        ALTER TABLE arp_ships ADD COLUMN claim_until INTEGER;
      `);
    },
  },
  {
    version: 24,
    description: "arp: a faction's ranks are paid out of its bank (arpfactions.js)",
    up(db) {
      // pay: what the rank gets on a payday. wage_at: when this character was last paid
      db.exec(`
        ALTER TABLE arp_faction_ranks ADD COLUMN pay INTEGER NOT NULL DEFAULT 0 CHECK (pay >= 0);
        ALTER TABLE arp_characters ADD COLUMN wage_at INTEGER NOT NULL DEFAULT 0;
      `);
    },
  },
  {
    version: 25,
    description: "arp: a ship in orbit of a server, and the transporter (arpspace.js); smugglers and the police (arpships.js, law)",
    up(db) {
      // orbit: for a ship in open space, the server it is over
      // law: 1 a smuggler's transponder is installed, 2 it is on, 4 the police have impounded the ship
      db.exec(`
        ALTER TABLE arp_ships ADD COLUMN orbit TEXT;
        ALTER TABLE arp_ships ADD COLUMN law INTEGER NOT NULL DEFAULT 0 CHECK (law BETWEEN 0 AND 7);
      `);
    },
  },
  {
    version: 26,
    description: "arp: a faction can be hidden on its members' plaques (arpfactions.js)",
    up(db) {
      // hidden 1: who is not a member does not see the faction. The faction's is the leader's, a member's is that member's own
      db.exec(`
        ALTER TABLE arp_factions ADD COLUMN hidden INTEGER NOT NULL DEFAULT 0 CHECK (hidden IN (0, 1));
        ALTER TABLE arp_faction_members ADD COLUMN hidden INTEGER NOT NULL DEFAULT 0 CHECK (hidden IN (0, 1));
      `);
    },
  },
  {
    version: 27,
    description: "arp: somebody is taken off the crew of a ship that another server has (arpships.js)",
    up(db) {
      // server: the one that had the ship then, and still has him in its list
      db.exec(`
        CREATE TABLE arp_ship_off (
          ship_id INTEGER NOT NULL REFERENCES arp_ships(id) ON DELETE CASCADE,
          member TEXT NOT NULL,
          server TEXT NOT NULL,
          at INTEGER NOT NULL,
          PRIMARY KEY (ship_id, member)
        );
        CREATE TRIGGER arp_ship_off_moved AFTER UPDATE OF lease_server ON arp_ships WHEN NEW.lease_server IS NOT OLD.lease_server
        BEGIN
          DELETE FROM arp_ship_off WHERE ship_id = NEW.id;
        END;
      `);
    },
  },
  {
    version: 28,
    description: "arp: factions are neutral, friends or at war (arpfactions.js)",
    up(db) {
      // a and b: the two sides, the lower number first: 1 the Middle Sea Republic, 2 the Insurgency, else arp_factions.id. state: 0 neutral, 1 friends, 2 at war.
      // asked: the side that waits for the other's answer (to be friends, or in a war for peace), 0 for none. Two sides without a row are neutral.
      db.exec(`
        CREATE TABLE arp_faction_relations (
          a INTEGER NOT NULL,
          b INTEGER NOT NULL,
          state INTEGER NOT NULL CHECK (state IN (0, 1, 2)),
          asked INTEGER NOT NULL DEFAULT 0 CHECK (asked IN (0, a, b)),
          updated_at INTEGER NOT NULL,
          PRIMARY KEY (a, b),
          CHECK (a >= 1 AND a < b AND b > 2)
        );
        CREATE INDEX arp_faction_relations_b ON arp_faction_relations(b);
      `);
    },
  },
  {
    version: 29,
    description: "arp: a faction's player model (arpfactions.js)",
    up(db) {
      // model: the name of a player model, '' for none
      db.exec("ALTER TABLE arp_factions ADD COLUMN model TEXT NOT NULL DEFAULT '' CHECK (length(model) <= 31)");
    },
  },
  {
    version: 30,
    description: "arp: the maps on which the central database is open (arpmaps.js)",
    up(db) {
      // sums: SHA-256 of the map's file, with spaces between them; '' for any file of that name. stay: a map of a server and when it started, let in while it was listed
      db.exec(`
        CREATE TABLE arp_maps (
          map TEXT PRIMARY KEY,
          sums TEXT NOT NULL DEFAULT '',
          note TEXT,
          by_id INTEGER REFERENCES accounts(id) ON DELETE SET NULL,
          at INTEGER NOT NULL
        );
        CREATE TABLE arp_stays (
          id INTEGER PRIMARY KEY AUTOINCREMENT,
          server TEXT NOT NULL,
          stay TEXT NOT NULL,
          at INTEGER NOT NULL,
          UNIQUE (server, stay)
        );
      `);
      const add = db.prepare("INSERT INTO arp_maps (map, at) VALUES (?, ?)");
      for (const map of ["h9_tsrp_hive", "h9_tsrp_newbyzantium", "h9_tsrp_space", "adv_mars"]) add.run(map, Math.floor(Date.now() / 1000));
    },
  },
  {
    version: 31,
    description: "arp: accounts barred from the Republic or the Insurrection (arpbars.js)",
    up(db) {
      // side: 1 the Republic, 2 the Insurrection. until: when it ends, NULL for good
      db.exec(`
        CREATE TABLE arp_bars (
          account_id INTEGER NOT NULL REFERENCES accounts(id) ON DELETE CASCADE,
          side INTEGER NOT NULL CHECK (side IN (1, 2)),
          reason TEXT NOT NULL,
          until INTEGER,
          by_id INTEGER REFERENCES accounts(id) ON DELETE SET NULL,
          at INTEGER NOT NULL,
          PRIMARY KEY (account_id, side)
        );
      `);
    },
  },
  {
    version: 32,
    description: "arp: the course a ship flies on once it has taken off into open space (arptravel.js)",
    up(db) {
      // course: JSON { kind, to, name }, the place the pilot's own game flies the ship to through open space; NULL none
      db.exec(`ALTER TABLE arp_trips ADD COLUMN course TEXT;`);
    },
  },
  {
    version: 33,
    description: "arp: squads, a leader's character and up to seven others (arpsquads.js)",
    up(db) {
      // a squad's leader is one of its members; a member is in one squad at most
      db.exec(`
        CREATE TABLE arp_squads (
          id INTEGER PRIMARY KEY AUTOINCREMENT,
          leader_id INTEGER NOT NULL UNIQUE REFERENCES arp_characters(id) ON DELETE CASCADE,
          at INTEGER NOT NULL
        );
        CREATE TABLE arp_squad_members (
          character_id INTEGER PRIMARY KEY REFERENCES arp_characters(id) ON DELETE CASCADE,
          squad_id INTEGER NOT NULL REFERENCES arp_squads(id) ON DELETE CASCADE,
          at INTEGER NOT NULL
        );
        CREATE INDEX arp_squad_members_squad ON arp_squad_members(squad_id);
      `);
    },
  },
  {
    version: 34,
    description: "arp: players tagged to a leader follow him into his own game (arpfollow.js)",
    up(db) {
      // one follow for each follower's account: the character he played, the leader's account and character, the server they left
      db.exec(`
        CREATE TABLE arp_follows (
          account_id INTEGER PRIMARY KEY,
          character_id INTEGER NOT NULL REFERENCES arp_characters(id) ON DELETE CASCADE,
          leader_id INTEGER NOT NULL,
          leader_character INTEGER NOT NULL REFERENCES arp_characters(id) ON DELETE CASCADE,
          from_server TEXT NOT NULL,
          until INTEGER NOT NULL
        );
        CREATE INDEX arp_follows_leader ON arp_follows(leader_id);
      `);
    },
  },
  {
    version: 35,
    description: "arp: a squad goes on when its leader's character is gone for good (a CK), and a squad of one is no more",
    up(db) {
      // a character is deleted when it dies for good (arpdeaths.js bury) or an admin deletes it: its own row in a squad goes with it
      // (ON DELETE CASCADE). As leader the squad went too; now the member of longest standing leads it. Whenever a member goes, a
      // squad left with fewer than two is removed.
      db.exec(`
        CREATE TRIGGER arp_squad_leader_gone BEFORE DELETE ON arp_characters
        WHEN EXISTS (SELECT 1 FROM arp_squads WHERE leader_id = OLD.id)
        BEGIN
          UPDATE arp_squads SET leader_id = (SELECT m.character_id FROM arp_squad_members m WHERE m.squad_id = arp_squads.id AND
            m.character_id <> OLD.id ORDER BY m.at, m.character_id LIMIT 1)
          WHERE leader_id = OLD.id AND EXISTS (SELECT 1 FROM arp_squad_members m WHERE m.squad_id = arp_squads.id AND m.character_id <> OLD.id);
        END;
        CREATE TRIGGER arp_squad_one_left AFTER DELETE ON arp_squad_members
        BEGIN
          DELETE FROM arp_squads WHERE id = OLD.squad_id AND (SELECT COUNT(*) FROM arp_squad_members WHERE squad_id = OLD.squad_id) < 2;
        END;
      `);
    },
  },
  {
    version: 36,
    description: "arp: where a ship in open space waits, or the course it is on (arpships.js)",
    up(db) {
      // way: JSON { over, to, name } (it waits over that place) or { course, until, paid, to, name } (it is under way there); NULL none
      db.exec(`ALTER TABLE arp_ships ADD COLUMN way TEXT;`);
    },
  },
  {
    version: 37,
    description: "arp: the cell of each stack in a container, as the game's window shows it (arp.js, ARP_H9Vault's bank storage)",
    up(db) {
      // cells: JSON [[cell, item, count], ...], where each stack lies; NULL not known (the game lays the items out itself)
      db.exec(`ALTER TABLE arp_containers ADD COLUMN cells TEXT;`);
    },
  },
  {
    version: 38,
    description: "arp: the last session of a character ended unsafely, and the next claim says so (arp.js)",
    up(db) {
      // unsafe_exit: 0 no; 1 its last release said it was not left the clean way, or its lease ran out after its server went on without
      // the player; 2 its server went on without the player on the map it was claimed on and has not let it go yet
      db.exec(`ALTER TABLE arp_characters ADD COLUMN unsafe_exit INTEGER NOT NULL DEFAULT 0 CHECK (unsafe_exit IN (0, 1, 2));`);
    },
  },
  {
    version: 39,
    description: "arp: the host of a local game holds his character until he leaves it the clean way (arp.js, the lease)",
    up(db) {
      // host_held: 1 the character was claimed by the host of a local game and not let go the clean way since; the next claim that
      // is not a map change's reload counts it as an unsafe exit (closing the game takes its release down with it)
      db.exec(`ALTER TABLE arp_characters ADD COLUMN host_held INTEGER NOT NULL DEFAULT 0 CHECK (host_held IN (0, 1));`);
    },
  },
  {
    version: 40,
    description: "arp: the crafting benches on the maps, the same on every server (arpbenches.js)",
    up(db) {
      // owner_id: the character whose bench it is, NULL an admin's. It goes with the character. num is never used again
      db.exec(`
        CREATE TABLE arp_benches (
          num INTEGER PRIMARY KEY AUTOINCREMENT,
          map TEXT NOT NULL,
          x INTEGER NOT NULL,
          y INTEGER NOT NULL,
          z INTEGER NOT NULL,
          yaw INTEGER NOT NULL,
          kind TEXT NOT NULL DEFAULT 'craft',
          owner_id INTEGER REFERENCES arp_characters(id) ON DELETE CASCADE,
          server TEXT,
          at INTEGER NOT NULL
        );
        CREATE INDEX arp_benches_map ON arp_benches (map);
        CREATE INDEX arp_benches_owner ON arp_benches (owner_id);
      `);
    },
  },
  {
    version: 41,
    description: "presence: config files on the official preset, for the recipes of the crafting benches (preset.js)",
    up(db) {
      // the kind's CHECK gains 'config', which SQLite does by a new table; nothing points at this one
      db.exec(`
        CREATE TABLE presence_preset_v41 (
          kind TEXT NOT NULL CHECK (kind IN ('amxx', 'module', 'meta', 'config')),
          file TEXT NOT NULL,
          sha256 TEXT NOT NULL,
          game_mode TEXT NOT NULL DEFAULT '*' COLLATE NOCASE,
          version TEXT,
          optional INTEGER NOT NULL DEFAULT 0 CHECK (optional IN (0, 1)),
          note TEXT,
          added_by INTEGER REFERENCES accounts(id) ON DELETE SET NULL,
          added_at INTEGER NOT NULL,
          PRIMARY KEY (kind, file, sha256, game_mode)
        );
        INSERT INTO presence_preset_v41 (kind, file, sha256, game_mode, version, optional, note, added_by, added_at)
          SELECT kind, file, sha256, game_mode, version, optional, note, added_by, added_at FROM presence_preset;
        DROP TABLE presence_preset;
        ALTER TABLE presence_preset_v41 RENAME TO presence_preset;
      `);
    },
  },
  {
    version: 42,
    description: "arp: the market stalls that players set down on the maps, with what is for sale in them (arpstalls.js)",
    up(db) {
      // owner_id: the character whose stall it is; it goes with the character, and its items with it. rev: counts its changes
      db.exec(`
        CREATE TABLE arp_stalls (
          num INTEGER PRIMARY KEY AUTOINCREMENT,
          map TEXT NOT NULL,
          x INTEGER NOT NULL,
          y INTEGER NOT NULL,
          z INTEGER NOT NULL,
          yaw INTEGER NOT NULL,
          owner_id INTEGER NOT NULL REFERENCES arp_characters(id) ON DELETE CASCADE,
          title TEXT NOT NULL DEFAULT '',
          town TEXT NOT NULL DEFAULT '',
          server TEXT,
          at INTEGER NOT NULL,
          rev INTEGER NOT NULL DEFAULT 1
        );
        CREATE INDEX arp_stalls_map ON arp_stalls (map);
        CREATE INDEX arp_stalls_owner ON arp_stalls (owner_id);
        CREATE TABLE arp_stall_items (
          stall INTEGER NOT NULL REFERENCES arp_stalls(num) ON DELETE CASCADE,
          cell INTEGER NOT NULL CHECK (cell >= 0 AND cell < 24),
          item TEXT NOT NULL,
          num INTEGER NOT NULL CHECK (num > 0),
          price INTEGER NOT NULL DEFAULT 0 CHECK (price >= 0),
          PRIMARY KEY (stall, cell)
        );
      `);
    },
  },
  {
    version: 43,
    description: "arp: adv_space_asteroid on the maps the central database is open on (arpmaps.js)",
    up(db) {
      // the mining asteroid: an adventure with a landing deck, where characters bring crystals home from. An admin who took it off keeps it off
      db.prepare("INSERT OR IGNORE INTO arp_maps (map, at) VALUES (?, ?)").run("adv_space_asteroid", Math.floor(Date.now() / 1000));
    },
  },
  {
    version: 44,
    description: "arp: adv_space_derelict_1 on the maps the central database is open on (arpmaps.js)",
    up(db) {
      // the derelict: a dead ship reached by ship alone (space_maps.ini shiponly), its hangar a port with two bays. An admin who took it off keeps it off
      db.prepare("INSERT OR IGNORE INTO arp_maps (map, at) VALUES (?, ?)").run("adv_space_derelict_1", Math.floor(Date.now() / 1000));
    },
  },
  {
    version: 45,
    description: "arp: the crafting benches set down aboard a ship, which go where it goes (arpships.js)",
    up(db) {
      // benches: JSON [[slot, kind, owner, name, x, y, z, yaw]], the place from the ship's origin (ARP_H9Ships, ARP_H9Craft); NULL none
      db.exec(`ALTER TABLE arp_ships ADD COLUMN benches TEXT;`);
    },
  },
  {
    version: 46,
    description: "arp: adv_space_safeasteroid on the maps the central database is open on (arpmaps.js)",
    up(db) {
      // the safe asteroid: the MSR's mining base with air everywhere, reached by the gate and by ship, whose ore is sold at the hive. An admin who took it off keeps it off
      db.prepare("INSERT OR IGNORE INTO arp_maps (map, at) VALUES (?, ?)").run("adv_space_safeasteroid", Math.floor(Date.now() / 1000));
    },
  },
  {
    version: 47,
    description: "arp: the dead for good are off every crew, and nothing is owed to them (arpdeaths.js bury, arpships.js gone)",
    up(db) {
      // before this a CK left the character's places in crews and what was owed to it. Each grave not brought back keeps them now (kept.crew,
      // kept.owed), for a restore. A server that holds one of the ships is told, as crewoff tells it (arp_ship_off)
      const t = Math.floor(Date.now() / 1000);
      const graves = db.prepare("SELECT g.id, g.character_id, g.kept FROM arp_graves g WHERE g.restored_at IS NULL AND NOT EXISTS (SELECT 1 FROM arp_characters c WHERE c.id = g.character_id) ORDER BY g.id").all();
      const crewOf = db.prepare("SELECT w.ship_id, w.name, w.rights, s.lease_server FROM arp_ship_crew w JOIN arp_ships s ON s.id = w.ship_id WHERE w.member = ? AND s.state < 8 ORDER BY w.ship_id");
      const owedOf = db.prepare("SELECT amount, why, at FROM arp_owed WHERE member = ? ORDER BY id");
      const crewDel = db.prepare("DELETE FROM arp_ship_crew WHERE member = ?");
      const owedDel = db.prepare("DELETE FROM arp_owed WHERE member = ?");
      const touch = db.prepare("UPDATE arp_ships SET rev = rev + 1, updated_at = ? WHERE id = ?");
      const off = db.prepare("INSERT OR REPLACE INTO arp_ship_off (ship_id, member, server, at) VALUES (?, ?, ?, ?)");
      const keep = db.prepare("UPDATE arp_graves SET kept = ? WHERE id = ?");
      const done = new Set(); // a character buried twice, the first time brought back: its latest grave only
      for (const g of graves.reverse()) {
        const member = "c" + g.character_id;
        if (done.has(member)) continue;
        done.add(member);
        const crew = crewOf.all(member);
        const owed = owedOf.all(member);
        if (!crew.length && !owed.length) continue;
        let kept;
        try {
          kept = JSON.parse(g.kept);
        } catch {
          continue; // arpcheck.js shows a grave that cannot be read
        }
        kept.crew = [...(Array.isArray(kept.crew) ? kept.crew : []), ...crew.map((w) => [w.ship_id, w.name, w.rights])];
        kept.owed = [...(Array.isArray(kept.owed) ? kept.owed : []), ...owed.map((o) => [o.amount, o.why, o.at])];
        keep.run(JSON.stringify(kept), g.id);
        for (const w of crew) {
          touch.run(t, w.ship_id);
          if (w.lease_server) off.run(w.ship_id, member, w.lease_server, t);
        }
        crewDel.run(member);
        owedDel.run(member);
      }
    },
  },
  {
    version: 48,
    description: "compete: the Strategy rating, its own table beside MATCH and DM, and Strategy's numbers in a match (compete.js)",
    up(db) {
      // compete_ratings' ladder CHECK takes 'strategy', which SQLite changes only by a new table. Nothing points at this one, so
      // it is copied whole and renamed (as v15 did); the migration runs in one transaction after the database is copied to
      // backups. Everything else is new columns.
      db.exec(`
        CREATE TABLE compete_ratings_v48 (
          scope TEXT NOT NULL,
          ladder TEXT NOT NULL CHECK (ladder IN ('match', 'dm', 'strategy')),
          account_id INTEGER NOT NULL REFERENCES accounts(id) ON DELETE CASCADE,
          elo INTEGER NOT NULL,
          kills INTEGER NOT NULL DEFAULT 0,
          deaths INTEGER NOT NULL DEFAULT 0,
          headshots INTEGER NOT NULL DEFAULT 0,
          wins INTEGER NOT NULL DEFAULT 0,
          losses INTEGER NOT NULL DEFAULT 0,
          matches INTEGER NOT NULL DEFAULT 0,
          last_at INTEGER NOT NULL,
          decayed_at INTEGER,
          assists INTEGER,
          PRIMARY KEY (scope, ladder, account_id)
        );
        INSERT INTO compete_ratings_v48 (scope, ladder, account_id, elo, kills, deaths, headshots, wins, losses, matches, last_at, decayed_at, assists)
          SELECT scope, ladder, account_id, elo, kills, deaths, headshots, wins, losses, matches, last_at, decayed_at, assists FROM compete_ratings;
        DROP TABLE compete_ratings;
        ALTER TABLE compete_ratings_v48 RENAME TO compete_ratings;
        CREATE INDEX compete_ratings_board ON compete_ratings(scope, ladder, elo);
        CREATE INDEX compete_ratings_account ON compete_ratings(account_id);
        ALTER TABLE compete_matches ADD COLUMN track TEXT CHECK (track IN ('strategy'));
        ALTER TABLE compete_matches ADD COLUMN proven1 INTEGER;
        ALTER TABLE compete_matches ADD COLUMN proven2 INTEGER;
        ALTER TABLE compete_matches ADD COLUMN bots1 INTEGER;
        ALTER TABLE compete_matches ADD COLUMN bots2 INTEGER;
        ALTER TABLE compete_players ADD COLUMN st_captures INTEGER;
        ALTER TABLE compete_players ADD COLUMN st_buildings INTEGER;
        ALTER TABLE compete_players ADD COLUMN st_command INTEGER;
      `);
    },
  },
  {
    version: 49,
    description: "central ARP: the names of the characters that died for good, which nobody may take (arpdeaths.js)",
    up(db) {
      db.exec(`
        CREATE TABLE arp_dead_names (
          key TEXT PRIMARY KEY,
          name TEXT NOT NULL,
          grave_id INTEGER NOT NULL,
          account_id INTEGER REFERENCES accounts(id) ON DELETE SET NULL,
          at INTEGER NOT NULL
        ) WITHOUT ROWID;
        CREATE INDEX arp_dead_names_at ON arp_dead_names(at);
        CREATE INDEX arp_dead_names_account ON arp_dead_names(account_id);
      `);
      // the graves there are: the latest of a name keeps it; one whose character is back does not
      const add = db.prepare("INSERT OR REPLACE INTO arp_dead_names (key, name, grave_id, account_id, at) VALUES (?, ?, ?, ?, ?)");
      for (const g of db.prepare("SELECT id, account_id, name, at FROM arp_graves WHERE restored_at IS NULL ORDER BY id").all()) {
        add.run(g.name.trim().replace(/\s+/g, " ").toLowerCase(), g.name, g.id, g.account_id, g.at);
      }
    },
  },
];
