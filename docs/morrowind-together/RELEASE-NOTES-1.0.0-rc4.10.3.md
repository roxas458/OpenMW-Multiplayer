# OpenMW Multiplayer 1.0.0 RC4.10.3 — Native Trade Settlement & Inventory Recovery (foundation)

Source candidate; no automatic build. RC4.9.4 is the last verified Windows package.

- On persistent servers, record both confirmed trade terms and exact before/planned inventories in a separate world-specific .trade-agreements directory before returning Agreed. Each original sender GUID/nonce gets a non-reusable directory; interrupted writes and duplicates refuse further publication for that key. Bounded to 4096 entries; no automatic removal. No disk record is a settlement receipt. Temporary files are kept for administrator review, not replayed. Verification and rename protect against ordinary partial writes, not power-loss durability; this is a single-writer diagnostic journal, not durable escrow.
- Native preflight before console offers and confirmations checks the actual inventory against the acknowledged snapshot, exact canonical item-instance keys, native records and unequipped quantity. Supports existing representable enchantment charge, condition and soul keys, not arbitrary scripted or dynamically enchanted items. No actual debit or grant.
- /mt tradeview displays terms and status using the native game message box; confirmation and cancellation remain console commands. No interactive trade window yet.
- Reconnect starts a new negotiation; unfinished proposals are cancelled rather than restored. Agreement records preserve evidence only. No pending settlement may be inferred or replayed from them.
- New journal regression covers variant keys, expected bytes, duplicate keys, interrupted reservation, stale revisions and missing confirmation. Full native/game tests not run.
- Existing protocol 71, save v38, archive MTW v20 unchanged. Optional negotiation still requires updated clients and server.

Remaining: persistent authenticated character identity, two-party escrow with verified save fingerprints, durable commit/abort receipts, power-loss guarantees, recovery of both native inventories, UI with actual selection and confirmation, real two-client tests. Settlement remains disabled to avoid duplication or item loss.
