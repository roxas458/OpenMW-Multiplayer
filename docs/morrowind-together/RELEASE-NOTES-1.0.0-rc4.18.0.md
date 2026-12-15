# RC4.18.0 — Advanced Native MyGUI Interface & Party Management

Source candidate, unbuilt. Protocol 74 and MTW v22 unchanged. Use matching RC4.18.0 binaries.

- A real native MyGUI WindowModal layout uses the existing Morrowind skins, five tab buttons, scrollable ListBox and contextual action buttons. The window is integrated with WindowManager, GUI mode and modal lifecycle; F6 retains the existing rebindable action. It is not a screenshot or Lua mockup.
- Player and quest pages no longer truncate at eight rows. Party members display fresh cell/region-grid snapshots and last known level, health, magicka, fatigue, death flag. No additional telemetry packets. Pages refresh at 500 ms intervals; stale presence is labelled and private profile credentials are never displayed. Settings shows the non-secret stable profile ID and existing synchronization preferences. Russian/English captions use preferred locales.
- Actions remain server-validated. Session/character/party/leader/invitation changes invalidate open UI choices. Identity responses cannot silently replace an already bound identity, and invites/accept/leader transfer require a currently available peer.
- Suppress identical party snapshots per recipient after successful reliable send, including acknowledgements, membership and quest revision in comparison. Clear cache at disconnect.
- Add regression fixtures for state equality, acknowledgement fencing and wrong identity/recipient. Layout registered in data CMake file.

Remaining: compile and play-test the GUI, test Cyrillic and small screens, improve controller navigation, actual graphical status bars and full attributes/skills, identity credential rotation/revocation and encrypted authentication. No full secure public account system. Current transport is unencrypted; keep identity and world files private and use trusted servers. No build or test run; no measured bandwidth improvement yet.
