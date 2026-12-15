# 1.0.0 RC4.13.0 — Native Cooperative Dialogue, Quest Items & Rewards

Development candidate. RC4.12.0 has not been built; last verified baseline is RC4.11.2. No build requested for this update.

- Persist known positive reward/item observations from any compatible committed quest path, including partial ledgers, with duplicate suppression and conflict protection. Evidence is not proof of entitlement or actual issuance. Existing world archive and protocol 71 retained.
- Mixed gains and consumption, or ambiguous inventory changes at a quest transition, mark local evidence incomplete. The server persists uncertainty reported by the current owner on the committed path; authority conflicts require investigation rather than automatic repair. Back up profiles and world archives.
- /mt dialogueresults displays only fresh dialogue and journal observations together, including last choice, latest journal record and server reward flag where available. These snapshots are not proof that the dialogue caused the journal result. No remote native dialogue or script execution.
- Regression fixtures cover non-owner evidence, idempotent repeats, persistence, mixed consumption/gains and incomplete authority evidence.

## Compatibility and remaining work
No new item grants or transfers, exact-once reward payout, arbitrary MWScript/Lua replay, or automatic story-world changes are implemented. The existing native dialogue lease, shared globals and object transactions remain intact. Tribunal, Bloodmoon and mods require real two-player validation; no compatibility certification is claimed. Journal limits, dynamic actors, native script side effects and reward ambiguity remain constraints. Use matching binaries and back up saves. Windows compilation and tests have not been run.
