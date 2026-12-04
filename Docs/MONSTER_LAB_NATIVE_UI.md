# Native Monster Lab research UI

The native Monster Lab screen follows the original normal `MONSTERLABPOPUP` branch: a scrollable source-ordered ability list, original monster portraits, selected ability details, power level progression and an active research status panel. The ten abilities keep their original localized names and descriptions. Their original 50-pixel list images, 150-pixel portraits and 75-pixel research images are loaded from the existing source assets. Image aspect is preserved, including Bandito's original 48 × 50 list icon.

The popup uses original source row and detail-panel artwork, the existing original popup frame, and the original progress-track/current/next-fill textures. It keeps a native resizable layout: the list and details scroll independently, status explanations have a bounded scroll area, and action buttons stay outside the scrolling content. The whole frame uses the existing viewport scale-to-fit behavior. The completed/current power and next prerequisites are shown without reproducing numeric advertising in the Flash UI that conflicts with the active combat classes. Those source differences are documented in the research/combat source audit.

## Finding and upgrading the building

Monster Lab (source building 116) appears on the second Buildings page with its original art and the host's prerequisite/quantity rules. The fixed five-column/two-row construction grid remains in use. The actual current second page contains the Academy and Lab; a separate native regression fixture retains the previously reported one-card case.

Selecting a completed Lab opens its research screen. The Monsters navigation also includes a Lab shortcut, allowing players to inspect the original powers while their Lab is locked. All five navigation labels scale within their own button cells, keeping the existing row height and avoiding clipped long titles. **Building details** returns to the selected structure's normal upgrade/repair controls, so the direct research shortcut does not hide building upgrades. Before construction, that action opens the Buildings page containing the Lab.

## Host-owned research and explicit consent

The UI reads `home.lab` from the host. Local data adds only original names, descriptions and texture paths. It cannot replace power levels, training/Lab requirements, Putty or Shiny costs, research deadlines, action eligibility, job identities or purchase revisions. Missing local text/art disables research controls and explains that the complete matching package is required.

Each action has its own confirmation:

- **Start researching** freezes the selected power/target level, Lab identity, research revision and maximum Putty. It shows the paid duration before starting the one active job.
- **Research instantly** freezes the same identities and maximum Shiny. It explains that the completed power is granted immediately without charging Putty.
- **Finish now** freezes the current job, Lab, revision and maximum remaining-time price. A cheaper quote remains acceptable, including the source free finish at five minutes or less.
- **Cancel research** freezes the job, revision, original paid Putty and minimum refund. The confirmation discloses Putty that cannot fit in storage and may be lost, as well as loss of unfinished research progress. More refund remains acceptable; less refund requires a new review.

The host checks each command again. A replacement building/job, changed research level/revision, increased price or reduced cancellation refund invalidates the UI's frozen confirmation. A pending command disables repeat submission immediately. Back or closing the popup sends no research command. Viewing another yard or entering battle closes Lab consent.

An active job selects its source ability and prevents switching the research list until that job finishes or is cancelled, matching the original popup's active-job behavior. Its clock and progress bar interpolate the host's absolute deadline for presentation; only the host grants a completed power. The normal building details remain accessible when research access is blocked by damage.

## Validation scope

`BackyardMMO.UI.MonsterLabOriginalResearchAndConsent` creates the actual host simulation, supplies a completed Lab/monster prerequisites through its save loader, enriches the resulting snapshot using the production player controller, and constructs the actual widget builders. It checks the original ten rows/names/portraits, all four native confirmation payloads accepted by the real simulation, stale identity/revision rejection, pending controls, declined consent, cancellation overflow disclosure, and the building-upgrade/Monsters navigation paths, including all five labels when the Juicer is also constructed.

Native geometry coverage includes four viewports and three DPI settings, the details/list and confirmation scroll regions, the original portrait aspect, and visible action rows. Existing construction coverage includes both the real twelve-building catalog and the original single-card regression. These tests are included for Unreal Editor automation but have **not been run in Unreal** in this environment. Portable controller/HUD-helper checks and source checks provide separate evidence; they do not establish native Slate rendering, UHT/UBT compilation or Windows packaging success.
