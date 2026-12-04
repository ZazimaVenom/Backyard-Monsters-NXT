# Backyard Monsters NXT 0.3.4 — champion presentation and admin grants

This full-source update continues from the user-tested 0.3.3 Champion Cage and Chamber build. It fills in visible home-yard champion transitions using the retained original assets.

## What changes

- **Feed with trained monsters:** selected food monsters walk to the active champion and produce the original sacrifice effect at arrival. Matching visible residents are reused; remaining food starts from Housing. Feeding with Shiny does not invent food monsters.
- **Freeze:** the champion travels from its Cage position to the Champion Chamber and disappears at arrival. Its frozen state and paused food timer are already stored by the successful host action.
- **Thaw:** the champion emerges at the Chamber and returns to the Cage, then resumes its local pen movement.
- **Release through the Monster Juicer:** the champion travels to the Juicer and uses its original blending effects. Release remains irreversible and has no invented resource payout.
- **Local animation:** compact notifications describe successful actions. Movement and effects advance on the viewing client without per-frame position updates or changes to the existing snapshot intervals.

These visuals do not determine costs, ownership, feeding progress, health, storage or save state. The host continues to validate and commit each action once. A new session starts with current champion state rather than replaying historical ceremonies. See `CHAMPION_LIFECYCLE_PRESENTATION.md` for timing, source evidence and explicit presentation adaptations.

## Host-only admin grants

The existing World Server console gains account grants alongside the champion update:

```text
giveshiny PlayerName 500
giveresource PlayerName twigs 1000
giveresources PlayerName 500
givemonster PlayerName C1 5
givexp PlayerName 100
giverp PlayerName 25
```

`giveresources` requests the amount for each of the four resource types. Use `help` in **Menu → Server Admin** for the exact accepted names, limits and persistence behavior. Targets use exact case-insensitive account lookup, including offline accounts. These commands remain behind the existing local-host authorization boundary and log accepted grants in server activity. They are not available as ordinary player RPCs.

## Preserved

The full previous source and original media are included. Native account `.sav`, existing separate world/bot persistence, host administration, ordinary/beginner rivals, quests, Map Room, previously implemented combat, compressed state updates, automatic 60 FPS defaults and original UI remain. No new service, external database or cryptography dependency is introduced.

Gorgo, Drull and Fomor remain the normally obtainable champions. Korath and Krallen retain their original event locks; those separate game modes are not implemented by this presentation update.

## Validation

All 29 final checks pass, including 298 portable production-C++ test bodies / 279,548 assertions, 205 Python tests and 2,023 exact codec snapshot comparisons. `VALIDATION.md` and the included receipts record the executed scope. Unreal Engine is unavailable here: native UE5.8 Windows compilation, UHT/UBT, rendered animation/audio, cooking/packaging and live multiplayer cannot be certified by portable checks.

## Opening and upgrading

Extract the complete `BackyardMonstersNXT-v0.3.4` folder and open `BackyardMonstersNXT.uproject` normally. Rebuild host and clients from this same version. To keep an existing server, stop it first and copy its complete `Saved` folder into the new project; keep a backup and do not copy old compiled `Binaries` or `Intermediate` files. No setup command script is required.

In a home yard with a Cage and Chamber, use the existing champion controls to test unpaid food, paid food, freeze, thaw and Juicer release. Also verify rapid successive actions, switching to a rival yard mid-sequence, returning home, reconnecting and host restart. The included native editor fixtures are optional developer checks; they are not a prerequisite to opening the project.
