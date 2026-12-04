# World Server administration

Open **Menu → Server Admin** while signed in as the player hosting the game. The native window uses the existing original frame and buttons. It is available only to the local host, including when hosting and playing from the same game package. Remote players do not get the button, admin data or an admin command RPC.

## Live server view

- **Players online / capacity** counts authenticated human accounts, including the host. Rival bots are shown separately. Connections still at sign-in are not counted as in-game players.
- The roster shows the online account names and connection duration. It updates once per second while the window is open, including when activity scrolling is paused.
- Server status shows uptime, registered accounts, the next autosave, save errors and whether new remote sign-ins are open.
- The activity feed includes joins, departures, accepted gameplay actions, construction/research/hatching completions, invasions and outcomes, saves and moderation. Bot-only activity is summarized to avoid flooding the feed; bot attacks involving human yards retain individual events.
- Filter by All, Players, Server or Bots. Pause freezes the displayed activity, not the server or live player counter. Follow controls scrolling. Clear clears the current view only.

The feed is session history: the host keeps at most 1,000 entries, with the newest 200 supplied to the window. The simulation's intermediate observer queue is independently capped at 512 entries. Restarting the host clears this transient history. Activity timestamps use UTC. Passwords, password hashes, salts, connection keys and raw gameplay request payloads are not logged or exposed in the admin view.

## Commands

Type a command and press Enter or Run. Up/Down recalls recent commands; history is bounded to 64 entries. Help, Players, Bans and Save shortcuts use the same guarded command route.

| Command | Effect |
| --- | --- |
| `help` | Show the command reference inside the window. |
| `status` | Show current human/bot counts, server cap, account count, battles, login state and uptime. |
| `players` | List authenticated online humans, marking the host. |
| `accounts` | List registered accounts, 25 per page. |
| `accounts part_of_name 2` | Search names and display the second matching page. Use `accounts * 2` for page 2 without a search. |
| `account PlayerName` | Show one exact account's online and ban status. |
| `bans` or `bans 2` | List active bans, with optional page number. |
| `kick PlayerName reason` | Disconnect an online remote account. It may reconnect normally. |
| `ban PlayerName reason` | Save a permanent account ban and disconnect the account if online. |
| `tempban PlayerName 60 reason` | Ban an account for 60 minutes. Accepted duration: 1–525,600 whole minutes. |
| `unban PlayerName` | Persist removal of that account's ban. |
| `giveshiny PlayerName 500` | Grant 500 Shiny to that account. |
| `giveresource PlayerName twigs 1000` | Grant one original resource: `twigs`, `pebbles`, `putty` or `goo`. |
| `giveresources PlayerName 1000` | Grant 1,000 **of each** of the four original resources. The whole batch must fit. |
| `givemonster PlayerName C1 5` | Grant five already-unlocked Pokeys into the account's available Housing. Accepts ordinary `C1`–`C15` IDs and `C16` once Vorg is available and unlocked. |
| `givexp PlayerName 1000` | Grant earned player experience; the source experience table determines player level. |
| `giverp PlayerName 100` | Grant ranking points without changing wins, losses or experience. |
| `save` | Commit the current world now using the established host save path. |
| `announce Server maintenance in ten minutes` | Send a notice through the existing status-message UI to online players. |
| `lock` | Close new remote sign-ins and registrations for this host session. Current players remain online. |
| `unlock` | Reopen remote sign-ins. A host restart also clears this session lock. |
| `shutdown confirm` | Save successfully, stop hosting and return to the main menu. A failed save keeps the host running. |

Account names for moderation are exact and case-insensitive. Use `accounts` to search first; partial matching never selects a moderation target. The active host account cannot be kicked or banned. Reasons are optional and can be quoted; reasons and announcements are limited to 200 characters. Each command is one line of at most 512 characters. This command language does not forward text to a shell or Unreal's console.

Examples:

```text
players
account ExamplePlayer
tempban ExamplePlayer 60 "Repeated abuse after a warning"
bans
unban ExamplePlayer
save
giveshiny ExamplePlayer 500
giveresource ExamplePlayer goo 1000
givemonster ExamplePlayer C1 5
```

## Host grants

The six `give` commands work for exact account names, case-insensitively, whether the player is online or offline. The host may also grant to their own account. They are local hosting tools, not original Flash shop purchases, and remote players cannot execute them through gameplay commands or RPCs.

Amounts must be positive whole numbers from **1 to 1,000,000,000**. Signs, decimal values, exponent notation and larger integers are rejected. Further limits apply to the resulting state:

| Grant | Limit and behavior |
| --- | --- |
| Shiny | Resulting balance must not exceed 1,000,000,000. |
| One/all resources | Every affected bank must have enough current storage capacity for the complete amount. Existing packing and territory storage apply. The command never silently clips a grant. If any bank is full, `giveresources` changes none of them. |
| Monsters | Ordinary `C1`–`C15` species already unlocked through the Locker, plus `C16` only after its Creature Carnage entitlement or Town Hall fallback and actual unlock. No champion, Inferno creature, event entitlement, new unlock or research level is created. The complete count must fit available Housing at the monster's current level and the existing saved count limit. Queues and held Hatchery output keep their normal rules. |
| Experience | Adds earned XP, preserving retained building XP and the original level table. The earned-XP total must fit the existing exact-integer save limit, 9,007,199,254,740,991. |
| Ranking | Adds RP, including to an existing negative score; resulting RP must not exceed the existing 1,000,000,000 upper bound. |

Each successful grant is **saved immediately** using the established host world save. The result and activity feed identify the canonical account, granted amount and resulting balance/count/points. Online HUD data updates through the existing game snapshots; offline players receive the saved state on their next login. If the save fails, only that transaction's changed balances or inventory are restored in memory, and the command reports failure. No partially applied grant is retained or reported as successful. A failed or invalid grant never unlocks monsters, spends player currency, changes accounts, clones/reloads the world, or changes bot progression.

The account database remains the existing native `.sav`; the separate world save path and format remain unchanged. Grant commits do not rewrite account credentials or add another persistence system.

## Saves and authorization

Ban metadata belongs to the host's existing native `Saved/SaveGames/BackyardMonstersNXT_Accounts.sav`. New account commits use schema 2; schema 1 account saves remain readable with unbanned defaults for missing fields. A ban or unban is verified and committed before it is reported as successful. If the commit fails, the in-memory ban change is rolled back. Ban enforcement is checked both before and after asynchronous authentication, so a login already in progress cannot bypass a new ban or login lock. Expired timed bans allow authentication again without requiring the host to restart.

Kicking and banning retain the player's complete yard and progress. They revoke the authenticated session before the normal game-session disconnect. Logout still retains world state in memory until the configured autosave; bans themselves are committed immediately. The existing separate bot/world save format and autosave policy are unchanged.

Authorization is checked in the controller and again in every backend admin entry point. It requires the current authoritative first local player controller, the matching game instance/world and both directions of its authenticated session binding. Merely being a controller on the server is insufficient. The monitoring data is local and is never appended to normal gameplay snapshots or the network streams.

The window blocks yard camera, zoom, drag and placement input while it is open. The world and battles continue running. Regular gameplay snapshot refreshes do not rebuild the command entry or reset its text/focus.

## Upgrade and target-engine validation

Stop the host before copying its complete `Saved` folder to the new project folder. Open `BackyardMonstersNXT.uproject` normally and rebuild both host and clients. No setup script or external server administration service is required. Once a schema 2 account save is committed, the older schema-1-only build refuses it; retain a complete matching stopped-host backup if a rollback is needed.

Portable tests exercise production command, authorization, authentication, persistence-decision, monitoring and UI/input code with explicit engine substitutes. Native account serialization tests and Slate layout/input fixtures are included for execution in Unreal. The engine was unavailable here, so actual UE5.8 Windows compilation, GVAS disk round-trips, native rendering, packaging and two-computer playtests have not been executed. See `VALIDATION.md` for exact results.
