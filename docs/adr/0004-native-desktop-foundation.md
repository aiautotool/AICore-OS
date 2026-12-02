# ADR 0004: Native desktop foundation

Status: initial implementation, not a completed desktop environment.

The x86 UEFI desktop currently draws directly in `drivers/console/gop.c`. It has
an optional framebuffer-sized back buffer, a wallpaper cache, cursor save and
restore, and localized chat input updates. Navigation, drawing, application
state and input routing remain coupled. The Inter subset covers ASCII only.
Chat inference still blocks the UI; the xHCI HID parser is not connected to a
controller driver. The current GUI must not be described as an ADE window manager.

The first boundary is `GraphicsSurface`: a non-owning, size-checked CPU framebuffer
view and clipped rectangle fill independent of GOP structures. GOP adapts its
framebuffer and its existing back buffer to that API; existing pixel formats and
boot paths are preserved. This is a software renderer, not GPU acceleration.
Surface allocation, shared memory, compositing, damage propagation, windows,
input routing and asynchronous inference are not implemented by this change.

Next, migrate drawing primitives with tests for formats, bounds and clipping;
introduce independently owned surfaces and explicit damage before a compositor;
then define window and input lifecycle semantics. Measure actual render and input
latency before setting performance claims. Keep unavailable applications disabled,
never synthesize hardware metrics, and retain the existing boot and chat paths.
The reference image guides layout, not assets or functionality claims. Desktop
runtime is transitional kernel code until process isolation and IPC exist.

## Transitional window slice

Home can show two overlapping kernel-owned information windows, backed by the
current memory and model state. `desktop/window_manager/window.c` owns bounded
geometry and stacking state; the existing GOP path draws the windows. Users can
open them with S and M and close, focus or drag them with the PS/2 pointer.
These windows have no independent surfaces or event queues, are hidden outside
Home, and repaint the full desktop during dragging. They are not a general
application framework or compositor; chat, terminal and other applications still
use the existing page/shell path. No minimization, resizing, Alt+Tab or dynamic
window content refresh is implemented. The GUI QEMU test exercises opening and
mouse close; drag and stacking are tested as state logic, not in a running VM.

## Transitional Home shell

Home uses a procedural purple/blue wallpaper, shortcut rail, dock and launcher
that navigate to the existing native application pages, plus current system and
model state. Unavailable AI Studio is labelled N/A. The shell is still drawn and
routed in `gop.c`; migrating it to desktop modules remains necessary. Its
applications are not yet independent window surfaces, and launcher clicks,
small resolutions, visual fidelity and performance need further qualification.

The current renderer now uses supersampled corner coverage for rounded panels,
separate vector icon paths for the shell applications, curved wallpaper light
bands, and a bounded framebuffer copy for window damage. These are visual and
copy-path improvements only; they do not establish a compositor or a 60 FPS
guarantee. QEMU screenshot tests are the acceptance evidence for this slice.
