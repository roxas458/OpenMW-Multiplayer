# OpenMW Multiplayer branch policy

Active development: main only. All new RC changes are committed directly to main.
Current development candidate: RC4.8.2 experimental native dynamic NPC recovery (validation pending), protocol 61, archive v14.
Last verified candidate: RC4.7.2, commit dedcbf47c7a24ee9487317ac64832460899d1a7f.
Windows validation: https://github.com/roxas458/OpenMW-Multiplayer/actions/runs/49134529432

- main: default and sole active development/integration branch; its head may contain unvalidated changes.
- develop: historical development branch retained at the RC4.6 integration commit; no new work planned.
- mt-experimental and other historical branches: preserve existing history; not active development branches.
- release/1.0.0-rc4.5: preserved verified snapshot; do not move it.
- upstream: reference snapshot of OpenMW master (14494349d01be8e809ef58c27fb570a9a6d4dd53). Review upstream changes separately; never merge wholesale without migration analysis.

Windows validation remains opt-in via workflow_dispatch or the explicit validation request marker on main. Do not publish unverified builds as releases. Preserve verified candidates via immutable release references and GitHub Releases after successful validation. No branch deletion, force-push or release publication is required by this policy.
