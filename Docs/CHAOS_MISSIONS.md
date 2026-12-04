# Original Chaos weapon quests

The nine original `SW4`–`SW12` missions now extend the 58 existing surface quests. The separate 31 Inferno quests are unchanged. These are ordinary research milestones, not scheduled events.

Collect the Town Hall level-five quest (`C16`) to reveal the three initial weapon missions. Research Marilyn Monstroe, Loot-O-Tron 5000 and Candy Jars in the Chaos Lab. Each weapon has quests at researched levels **1, 5 and 10**. Collecting each milestone reveals that weapon's next milestone.

Every quest grants **one completed weapon at its currently researched level**, directly into the Chaos Factory. Rewards cost no resources or Shiny and grant no XP, exactly as the supplied `QUESTS.as` specifies. A level-one milestone collected after researching level ten therefore grants a level-ten weapon. It deploys through the normal Chaos invasion controls.

The Factory must be empty and have no active production. Existing stock and paid production are never overwritten or silently discarded. Use the existing weapon in an invasion, or complete/cancel current production, then collect the reward. Independent Chaos Lab research and damage to a completed Factory do not block collection. The existing host saved-stock invariant additionally requires a completed Factory; original Flash collection did not explicitly check construction state.

Native quest details show research progress, current reward level and the Factory's actual blocked reason. They provide direct shortcuts to the selected weapon's Lab and Factory screens. The original mission icons are used unchanged. The supplied source lacks the three named quest JPG portraits, so the existing original 120–150-pixel `siege_icon` portraits are used as a documented fallback. No generated replacement artwork is introduced.

The host derives progress from actual completed research, validates prerequisites, Factory identity and revision, and commits a single once-only reward. Old researched accounts qualify without receiving automatic gifts: they still collect the source quest chain. Tokens from a previous level or Factory state are rejected. Rewards are private to the surface account, blocked during any of that account's battles and unavailable to permanent beginner rivals. Ordinary rivals claim eligible rewards through their existing bounded mission decision schedule and use the same Factory limits.

Mission claims persist in the existing host world save and use the existing Chaos stock identity. Account `.sav` storage is unchanged. Keep a pre-update `Saved` backup: older versions do not recognize the new quest identifiers, so rollback requires restoring that backup.

`Tools/prepare_chaos_missions.py` reproduces all nine normalized definitions and source/art evidence from the supplied Flash source. `Tools/test_chaos_missions.py` checks the source graph, localization, rewards and original asset hashes. Native automation bodies in `BYMChaosMissionTests.cpp` exercise migrations, all nine rewards, real research/deployment, Factory capacity, unrelated research, stale consent, cross-realm battles, strict reload and ordinary rival claims. See the release validation report for which checks were actually executed; native UE rendering and Windows builds require an engine environment.
