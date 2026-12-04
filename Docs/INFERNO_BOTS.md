# Inferno rival behaviour — 0.3.7

Progressed rivals now use the post-Descent Inferno Map Room and all eight operational Inferno monster types. This is NXT's bot policy, built on the original game's paid progression and combat rules; the original Flash game did not have NXT's player-like rival population.

## Progression and army composition

Rivals retain the five-stage Cavern emergence and thirteen Descent victories before owning an Inferno yard. Permanent beginner rivals remain excluded from this progression, preserving the configured weak Pokey population for new players. Loading an older progressed rival into the beginner cohort removes its Inferno progression and personal camp metadata through the existing beginner migration.

Once a rival owns an Inferno yard, every third ordinary decision can perform Inferno work. Collection, repair, construction, upgrades, Strongbox unlocks, Academy research and Incubator training execute the same server commands and validation as player actions. Resources are deducted from the owned Inferno economy; jobs use their real completion timers. There are no free species, instant research levels or injected attack armies.

The policy rotates progression, construction, upgrades and raids. Unlocks are considered before repeated research so the initial Spurtz does not monopolise every progression turn. Training compares the housing occupied by ready monsters and queued monsters, then buys small batches of an underrepresented available species. It respects the owned Compound capacity, existing queues and source prerequisites. An empty wallet or insufficient Academy level remains a real blocker. Ordinary mission claims keep their established decision priority.

## Raids and defenses

A ready progressed rival first considers its personal Moloch camps, then eligible neighbours through the same map admission rules. It spends its owned Inferno army, confirms its own Inferno shield loss and respects battle, target, level and Flinger capacity checks. Active Inferno attacks continue deploying available stock through the ordinary server placement command; surface armies are not substituted or spent.

Deployment cycles through available species instead of exhausting the first large stack. The starting species changes across later raid turns, allowing expensive monsters to take part despite limited Flinger capacity. A bounded set of normal perimeter cells is attempted; the server still rejects illegal placement. Defending Compounds use their owner's trained stock and the shared combat rules.

Completed personal bot camps are unloaded after their mutable state and battle result have been captured. Human previews use a bounded cache sized from Max Players, with active battles and brief result presentation protected from eviction. Sparse damage and remaining stock survive unloading and host save/reload; the host does not keep seven fully instantiated camp yards for every rival.

## Verification and limits

`BYMInfernoBotProgressionTests.cpp` exercises paid discovery/research, queued-plus-ready composition, funded source level gates, empty wallets, permanent beginner exclusion, mixed paid deployment, Flinger capacity, rotation and restart. The Inferno map tests separately exercise personal-camp ownership, damage persistence, cache eviction and bot camp unloading.

These tests run against the production simulation with explicit portable Unreal substitutes. Actual UE5.8 multiplayer sessions, target-platform compilation and large-population performance still require engine testing. The policy aims for a varied legal population; it does not guarantee a fixed progression speed, a particular raid frequency or a measured 1,000-bot server throughput.
