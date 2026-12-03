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
full compositor or asynchronous inference is claimed. Verify actual UEFI screenshots and
mouse interactions before integrating into the baseline.

## Resize and task shelf

Normal windows can be resized from the lower-right 14-pixel grip. The
original content size is the minimum, and resizing leaves space for the
dock. Maximized windows cannot be resized. Pointer capture survives motion
outside the window and ends on release, minimize or close.

A task shelf above the existing six-icon dock displays minimized Home
information windows only. Clicking a task restores its existing geometry
and raises it without launching a different application. Fresh presses
on the dock and task shelf take precedence over overlapping windows.
Changes to task shelf visibility force a full framebuffer copy; ordinary
resize uses the existing old/new rectangle damage path.

Host tests cover size limits, repeated motion, release, minimize during
capture, task restoration and maximized resize rejection at four display
sizes. Full UEFI interaction and screenshot acceptance remain separate.

Next: confirm hosted CI and add framebuffer interaction assertions for
resize and task shelf, then shared theme/layout and compositor work.

## Desktop shell milestone

Shared RGB theme tokens, responsive top-bar and launcher geometry, 12 registered
routes (nine application pages plus three information windows), ASCII
case-insensitive app/keyword search with Ctrl+K, arrow/Tab selection and Enter,
and a Quick Settings panel backed by live Ethernet/model status and existing
settings routes. The Home RTC/power poll is restricted to the reserved top-right
region. Wallpaper dimming applies to Home as well. Search is local app lookup,
not full filesystem indexing or AI inference. AI Studio remains an unimplemented
label; no fake agent/model responses. Host shell tests and QEMU framebuffer
search navigation are wired into hosted CI. Full visual acceptance is separate.

Quick Settings also opens with Q on Home, supports arrow/Tab selection and
Enter, and has a QEMU wallpaper-toggle assertion. Search routing is compared
against the existing direct Files shortcut below the volatile status bar.
