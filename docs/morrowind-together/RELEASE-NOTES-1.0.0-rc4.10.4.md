# RC4.10.4 — Persistent Character Identity & Atomic Trade Transactions (foundation)

Source candidate, no automatic build. RC4.9.4 remains the last verified Windows package.

- Multi-stack negotiation (up to 8 distinct stacks per side), including one-way gifts. Both clients and server need the new build for gift/basket extensions. Existing single-stack encoding retained; protocol 71, save v38, MTW v20 unchanged.
- /mt tradebasket <slot> <count> <id> ... / [<count> <id> ...]. Empty receiving side means gift. /mt tradeview offers native modal confirmation/cancel of exact terms, with session and inventory revalidation. Both sides still confirm.
- Pure atomic plan validates both inventories, debits all offered stacks before adding any credits. Actual inventory untouched. Native preflight validates all selected stacks, quantities and unequipped status.
- Agreement journal v2 includes full baskets and both before/planned inventories, retains old records. No settlement receipt or automatic recovery grant.
- Added regression coverage for baskets, duplicate keys, gift conservation and encoding.

Persistent authenticated character identity, native reservation, durable two-party commit/abort and automatic inventory recovery remain unimplemented. No live transfer; no claim of anti-duplication across saves. UI is a native message box, not yet integrated into inventory selection. No compilation or tests run.
