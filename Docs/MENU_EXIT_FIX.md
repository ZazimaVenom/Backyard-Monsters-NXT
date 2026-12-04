# In-game menu and exit controls

The previous menu's fixed 390-pixel form could not contain its title, version, instructions and actions. Its clipping body hid the existing Stop host / Log out row below General Store. That menu also had no separate action to close the game application.

The menu now reserves a fixed action section containing Return to yard, General Store, Stop host and return to menu / Log out, and **Exit Game**. Instructions occupy the remaining scrollable space. The original frame and button artwork are retained, with a taller form and the existing uniform viewport scaling. Leaving and exiting do not wait for a pending gameplay command.

Log out and Stop host keep the existing return-to-menu path. Exit Game is a local controller action using Unreal's normal `UKismetSystemLibrary::QuitGame` API; it does not force-terminate the process. The ordinary game-instance shutdown still stops authority and performs its configured final save.

When a live hosted world has Save on Shutdown enabled, Exit Game first asks that host to save. If the save fails, it does not request quit: the host remains running and the failure is shown in red inside the menu, with a scrollable bounded message above the action rows. Retrying after the storage problem is resolved can exit normally. A client does not save or stop somebody else's host. A failed host startup with no running authority can still exit. The existing Save on Shutdown setting is respected.

`BackyardMMO.UI.MenuExitAndLogoutRemainVisible` supplies native Slate coverage for host/client, command-pending, normal and failed-save presentations over five viewports and four DPI scales. It checks actual clipping-body containment, separate visible logout/exit rows and the production action helper. The test intercepts final travel/quit side effects; it never closes the editor. These native tests are included but were not run here because Unreal is unavailable.

The optional `Tools/OfflineValidation/check_menu_exit.py --record` compiles the actual controller `ExitGame` and HUD `MenuSessionAction` bodies with explicit engine/save/role substitutes. It exercises local-only routing, live-host save success/failure, missing/non-running authority, client exit, the configured save toggle, visible error propagation and the separate leave route. Source contracts check the real button bindings, action layout and existing shutdown flush, including rejection of a removed exit row. This does not execute platform save I/O, native process shutdown, Slate rendering or a Windows Unreal build.
