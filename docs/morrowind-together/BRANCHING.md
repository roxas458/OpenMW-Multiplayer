# Morrowind Together branch policy

Baseline: 1.0.0 RC4.5, protocol 58, archive v10.
Verified commit: 0dcf5d12c486d3e3b4643096ce2124f58a4e7315.
Windows validation: https://github.com/roxas458/Morrowind-Together/actions/runs/49071618183

- main: default branch; promote reviewed and validated changes only.
- develop: next RC development and integration. Run Windows validation before promotion to main.
- mt-experimental: isolated experiments based on RC4.5; cherry-pick or merge reviewed changes into develop.
- release/1.0.0-rc4.5: preserved snapshot of the verified candidate. Do not move it for future versions.
- upstream: reference snapshot of OpenMW master (14494349d01be8e809ef58c27fb570a9a6d4dd53). Not a multiplayer build. Review upstream changes separately; do not merge wholesale without migration analysis.
- experimental and other historical branches: preserve existing history.

Validation is opt-in via workflow_dispatch or the explicit validation request marker. No automatic release publishing. The workflow on develop also permits the marker trigger on develop and mt-experimental when that workflow is present there. Prefer pull requests from develop into main after successful validation. This is a working convention, not a configured GitHub protection rule. No fork detachment, branch deletion, force-push, or release publication was performed.

RC4.5 is a verified development candidate, not a claim that all native gameplay, dynamic entities and saves are complete.
