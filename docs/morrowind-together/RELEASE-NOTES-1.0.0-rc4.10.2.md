# OpenMW Multiplayer 1.0.0 RC4.10.2 — Advanced Player Interaction & Cooperative Inventory

Source candidate; no automatic build requested. RC4.9.4 remains the last validated Windows package.

## Player trade negotiation (experimental, no item transfer)

Use /mt players to find a slot; /mt trade <slot> <giveCount> <giveId> <receiveCount> <receiveId> to propose a two-stack exchange (canonical item keys without spaces); both players check /mt tradestatus, then independently /mt tradeconfirm or /mt tradecancel. Agreed means advisory agreement, not a completed transaction. Requires two updated clients and updated server. No settlement, payment, equip mutation, or native inventory change.

The server checks authenticated identity, replay readiness, same cell and within 512 units, living players, current acknowledged inventory revisions, item counts and bounded totals. Pure planning stages both debits and credits without touching either original. One proposal per participant, monotonically increasing offer nonce, exact immutable terms, 30-second expiration, cancellation on lost presence, inventory revision mismatch, movement or disconnect. A periodic sweep checks pending offers. Client clears local notice on reconnect. Request throttling may require retry. Console status must be checked manually; no trade UI popup yet.

Optional packet appended to existing protocol 71, existing packet IDs and persistent save/archive formats unchanged; older clients cannot negotiate. Full interoperability not tested. No guarantee against malicious clients inventing local inventory snapshots; durable server ownership and two-sided native escrow/receipt/recovery required before enabling settlement.

Added transport tests for conservation, revision mismatch, forged participant, duplicate proposal/confirmation, timeout, disconnect and packet round-trip. Tests written but not executed. Native actor, equipment and real two-client gameplay work remains pending. No new automated run.

Follow-up: cancel pending proposals immediately on cell change, stale presence resumption and new inventory publication; preserve sender nonce across cancellation. Client refuses confirmation if remote presence is stale or no longer nearby. Equipment replacement requests animation reinitialization. No transfer or native actor spawning change.
