# Release gates
- Build and boot BIOS/UEFI; regression tests pass.
- Real framebuffer screenshots at 800x600, 1280x720, 1920x1080, 2560x1440; compare visual fidelity.
- All apps launch; focus, drag, resize, minimize/maximize/restore, Ctrl+K, Escape work.
- Vietnamese rendering/input; no clipping or overlapping controls.
- Real offline local inference; measure TTFT, tokens/s and RAM on stated hardware.
- Typed tool rejection, scope validation, confirmation, cancellation, audit redaction, injection tests.
- Cloud denied by default; TLS/vault/consent gates; no secret leakage; REST access control tests.
- Bootable image, SHA256, instructions, commit and CI evidence. Mark unverified gates NOT RUN.
