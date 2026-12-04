# Backyard Monsters NXT 0.3.2 — World Server administration

This full source update continues from the user-tested Railgun build. It adds a native host-only World Server window using the existing original artwork.

Open **Menu → Server Admin** on the hosting player. The window includes a live authenticated-player count against the server cap, separate rival-bot count, online roster, server status, timestamped activity, filters and typed commands. The counter and roster remain live when the activity feed is paused. Gameplay updates preserve typed command text, and the modal window prevents typing from moving the camera or placing units/buildings.

The host can look up accounts, kick players, issue permanent or timed account bans, unban accounts, send announcements, save, close/reopen new remote sign-ins and perform a saved shutdown. Moderation uses exact account names and cannot target the active host. Ban changes are committed immediately to the native account `.sav`; failed commits roll back. Existing schema 1 accounts remain readable, while new commits use schema 2 for ban metadata. Bots, yards and normal logout/autosave handling retain their established behavior.

Player activity includes accepted actions, construction/research/hatching completions, invasions and outcomes. Bot-only events are aggregated, and the host log is bounded. No admin log or command stream is replicated to remote players. The backend independently checks the current local host's authenticated identity before every admin read or command.

All prior source assets and gameplay, the default 15% beginner-rival cohort, compressed transport and automatic 60 FPS defaults remain included. The Railgun implementation is retained.

See `HOST_ADMIN.md` for commands, examples, persistence and upgrade details. Open the `.uproject` normally; rebuild host and clients from this source. When moving to a new folder, stop the host and copy its complete `Saved` folder.

All 26 final checks passed, including 269 portable production-C++ test bodies/278,611 assertions, 1,652 focused backend assertions, controller/UI checks and 193 Python tests. Detailed results and limits are recorded in `VALIDATION.md`. Unreal Engine is unavailable here: native UE5.8 Windows compilation, rendering, cooking/packaging, actual native account serialization and live multiplayer remain target-engine acceptance steps.
