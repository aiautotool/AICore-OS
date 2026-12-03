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

## Native graphics milestone: retained window layers and presentation

The CPU compositor introduces clipped constant-opacity source-over blending,
rounded-corner coverage and a bounded damage rectangle set with merging and
full-screen fallback. GOP uses it for the three Home information windows:
each has a retained kernel-owned backing store and local drawing coordinates.
The backing stores are capped at 8 MiB total within the 32 MiB kernel heap;
closed windows release their store, minimized windows retain it, and allocation
failure falls back to the previous direct renderer. Alpha applies to the whole
window, not independently to text or individual widgets. This is not blur.

Framebuffer presentation now copies disjoint damage rectangles rather than one
bounding union, preserving the existing focus and shelf invalidation rules.
Scene generation still redraws the full desktop and visible window content;
no partial scene rendering, per-process surfaces, GPU acceleration, frame rate
or complete 2560x1440 buffering is claimed. The existing full-screen buffer
limit and fallback remain. Host tests cover bounds, format conversion, blend,
mask, damage merge and overflow; the hosted UEFI acceptance remains required.

## Shared widget primitives

The titlebar renderer and window manager use the same button geometry and hit
test. Native vector minimize, maximize/restore and close glyphs replace ASCII
symbols, clipped text prevents long model/app labels from overwriting controls,
and memory progress uses exact overflow-safe arithmetic. The compositor shadow
is drawn outside the layer so alpha blends with the actual underlying scene.
These are reusable primitives, not a full application widget/event toolkit.

## Consumer AI-first direction

The desktop is now oriented toward everyday users, not an AI Studio or developer
workbench. AICore Assistant opens from Ctrl+G, G on Home or the second dock icon.
Its deterministic local intent router supports explicit English and unaccented
Vietnamese aliases for opening Files, Settings, Network, Model Manager, showing
memory and setting wallpaper. Every action requires a preview followed by
confirmation; editing revokes the preview. Session-only history records approved
routes, not user text. Explicit questions route to existing local AI Chat with a
prefilled draft; no model output is executed as an OS command. Unknown requests
are rejected. No arbitrary shell execution, automatic deletion, AI planning,
Unicode keyboard input, microphone or background agent scheduling is claimed.
The consumer assistant is a bounded first milestone; future model tool proposals
must pass the same typed allowlist and consent boundary.
