# ADE window lifecycle — 2.0 integration

Baseline: 2.0 at 78ca54ad636154a5f8744f8b1f0e7e315ef10c02.
Integrates the focus-damage and closed-slot reuse changes from the earlier
ADE work branches without merging into 2.0.

Home information windows now have title-bar minimize (-), maximize (+),
restore (R), and close (X) controls. A minimized window keeps its slot and
geometry, including maximized state. Reopen it with S (System Monitor),
M (Active Model), or W (Welcome / AI Assistant information window).
Maximize reserves space for the shortcut rail, top bar and dock; it may
cover the right status cards. Closed slots can be reused. Maximized
windows are not draggable. The launcher takes precedence over overlapping
windows for a fresh pointer press in its bounds.

Host state tests exercise 800x600, 1366x768, 1920x1080 and 2560x1440
geometry. These are not framebuffer or physical hardware acceptance tests.
GOP remains a transitional renderer: no independent app surfaces,
full compositor, resize grips, minimized-window dock integration or
asynchronous inference is claimed. Verify actual UEFI screenshots and
mouse interactions before integrating into the baseline.

Next: UEFI build and pointer regression, then resize and dock restoration,
followed by shared theme/layout and compositor work.
