# RC4.6.5 stability audit

Static review of recent recovery, mod compatibility, scripting and NPC changes. Fixed null pending receipt handling during startup recovery, stale Lua authority views, invalid corpse observation during throttling, missing confirmation for recovered previously looted NPCs, exact native NPC identity validation, and retry of changed recovery offers. Hardened the recovery parser and regression tests, and excluded non-static generated actor bases.

Protocol 61 and MTW v13 unchanged. Existing unsupported paths (multi-record startup recovery, ambiguous receipts, arbitrary third-party script execution, generated exterior actor persistence) remain unsupported. The Windows validation workflow is explicitly requested; compilation, test execution and real two-client gameplay are not claimed until results are available.
