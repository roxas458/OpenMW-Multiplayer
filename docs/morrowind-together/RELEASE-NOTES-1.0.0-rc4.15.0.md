# RC4.15.0 — Native Cooperative Interface & Gameplay Settings

Source candidate, no automatic build. Last verified RC4.11.2. Protocol 72 replaces the legacy ally message on the native transport; matching client/server required. No world archive schema change.

- Server-created session parties (up to 8 members), leader-only invite, explicit acceptance/decline, leave and leader disband. Membership and independent quest authority registries are ephemeral, not saved across server restarts. One outstanding invitation per player.
- Automatic journal following and manual journal mutation require confirmed same-party authority; entering a party enables simple progress by default, completion remains opt-in. No replay of item grants or arbitrary scripts. Existing global quest archive remains for legacy observational diagnostics/runtime fixtures, not native quest application. Remote journal observations still travel server-wide. Physical world, NPCs and globals remain shared, not instanced.
- Native F6 modal pages: Players, Quests, World, Settings; invitation controls, list of players, party journal, ping, world status, journal mode. Basic English UI, not graphical tabs or a full scrolling list. Existing native key bindings take precedence.
- Regression fixtures cover membership, uninvited acceptance, leader checks, leave, disband and independent quest paths. No compilation or tests run.

Remaining: persistent group IDs/membership/quest archives, localization, configurable F6, scrolling lists, persistent non-consent UI preferences, richer notifications, transport/runtime and real multiplayer validation, full campaign and transactional rewards. No claim of independent story worlds or complete quest compatibility.
