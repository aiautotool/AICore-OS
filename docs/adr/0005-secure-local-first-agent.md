# ADR 0005 — Secure local-first consumer AI agent

Status: accepted product direction; implementation and security acceptance pending.

## Decision

AICore-OS is a native AI agent operating system for ordinary users, not an
AI Studio or IDE. Local execution is the default. After a compatible model
is installed, everyday assistant tasks must work offline without an AI
subscription, account or purchased API tokens. Local inference still uses
hardware, storage and electricity. Optimize for usable latency, privacy,
reliability and RAM rather than maximum model size.

## Provider boundary

Introduce a provider-neutral inference interface with capability discovery,
request limits, cancellation, streaming and explicit error handling. Keep
the existing native runtime as the initial local provider.

* Local: no cloud inference or automatic external fallback.
* Hybrid (opt-in): local first; remote inference only for an explicitly
  authorized destination, data scope and cost policy.
* External (opt-in BYOK): user-selected endpoint/model and user-owned API
  credentials. Start with a narrowly supported OpenAI-compatible protocol;
  other providers require explicit compatibility tests.

No credential should be passed to the model. Provider output is untrusted
data, never an executable command. Remote providers must not inherit tool
permissions. Local mode must deny remote inference even if a key exists.
Never silently upload files, conversation history or telemetry. Do not
automatically retry a paid request if billing status is unknown.

## Trust boundaries

User intent -> untrusted planner -> typed tool proposal -> trusted broker ->
policy/consent -> scoped native tool -> structured result.

Require least privilege, validated arguments, canonical paths, scope checks,
bounded resource use, and a visible preview/confirmation for consequential
actions. Documents, web pages and model responses cannot grant authority.
Read-only actions may be streamlined only within a user-approved scope.
Journal approved action IDs, outcomes and timestamps without prompts,
credentials or document contents by default. Support cancellation and
undo where the underlying operation is reversible.

External connections remain disabled until authenticated TLS with hostname
and certificate validation, safe credential storage and explicit consent
are implemented and tested. Do not ship plaintext key storage as a shortcut.
Credential encryption requires a real key-management design, not a key
embedded in the binary. Treat physical access, malicious model/document
content, untrusted network peers and compromised providers as threats.

Existing inbound HTTP services need a separate audit. Do not expose an
unauthenticated native service to untrusted networks. Local loopback or
authenticated access controls must be verified before wider distribution.
Provider API credentials and inbound OS access credentials are distinct.

## Performance and product UX

Prefer a deterministic fast path for common OS actions. Benchmark small
quantized models on supported hardware before choosing defaults; larger
local models are optional. Record cold/warm time-to-first-token, tokens/s,
peak RAM, task success, cancellation and energy where measurable. Do not
promise throughput before testing. No compulsory cloud fallback.

Show the active provider, offline availability and, for remote requests,
the data destination and any known price estimate. Unknown pricing must
be labeled unknown. A token cap is not a guaranteed monetary cap.
Provide a configurable budget, credential removal and permission revocation.
Keep provider controls in advanced settings, not on the everyday home screen.

## Delivery gates

1. Local-only provider and policy boundary; offline acceptance with networking
   unavailable and denied-cloud tests. Preserve existing local chat.
2. Typed tool broker with explicit scopes, consent, cancellation, injection
   tests and non-secret audit events.
3. Network-service hardening, TLS trust and credential storage threat model
   plus negative tests. No cloud activation until these pass.
4. Optional BYOK provider adapter with a mock transport for tests, request
   limits, explicit egress consent, no silent fallback and revocation tests.
5. Consumer workflows: files, calendar, notifications, settings and media
   using genuine backend capabilities, measured on representative hardware.

## Current limitations

This decision does not implement the provider abstraction, TLS, key vault,
sandboxing, Secure Boot, disk encryption or cloud providers. The current
assistant uses a bounded local intent router and existing local chat;
it is not a general autonomous planner. A 32 MiB kernel heap and incomplete
storage/network foundations constrain delivery. Verify each acceptance gate
before claiming it is supported. No baseline merge is authorized by this ADR.

## Implementation checkpoint: local provider boundary

The desktop local chat path now passes through ai/provider/provider.c. It
validates request length and output cap, denies all remote routes and mode
changes, prevents reentrant inference, and reports cancellation and backend
errors without automatic fallback. There is no external transport or API-key
entry in this release. The AI Privacy settings tab reports this state. The
local backend retains existing streaming/cancellation behavior. This is a
BSP-only desktop policy boundary, not a global network firewall; inbound REST
and serial interfaces still need their own security audit. Agent confirmation
also rechecks the typed intent and clears its input buffer on reset. Neither
this change nor the ADR claims process isolation or encrypted storage.

## Implementation checkpoint: agent tool broker and inbound HTTP gate

A trusted desktop broker maps typed actions to five revocable session scopes,
consumes the existing one-shot preview, rejects blocked or invalid actions,
prevents nested dispatch, and keeps an eight-entry in-memory audit of action IDs
and dispatch outcomes (no prompt text or keys). AI Privacy exposes keyboard
and mouse controls. Scope controls apply to assistant actions only, not direct
user application access or filesystem security. Dispatch success means the
route was invoked, not that a file operation or inference succeeded. This is
not process isolation, durable auditing or a general tool authorization system.

UEFI boot denies inbound native TCP HTTP at the REST dispatch boundary even if
Ethernet is enabled. The local development console can explicitly opt in with
httpdev enable and revoke with httpdev disable; the development API remains
unauthenticated and must only be used on isolated test networks. No remote
endpoint can toggle it. The TCP transport itself can still accept connections
and respond 403. BIOS and ARM legacy development paths are unchanged; serial
and physical access are outside this boundary. UEFI regression exercises the
default 403, console opt-in, existing API tests and revocation. No cloud transport,
TLS, persistent credential storage, authentication or rate limiting is claimed.

## Regression checkpoint: BIOS host harness

The BIOS loader reads 384 sectors, but both low-address host harnesses still
copied only 256 sectors. The 158036-byte kernel exceeded that old 128 KiB
limit, truncating model constants and code. Match the actual BIOS loader
and require successful kernel selftests before REST inference assertions.
This fixes a test harness mismatch, not a change to the bootloader or model.
Full BIOS/QEMU regression remains required.

## Regression checkpoint: Vietnamese intent and UTF-8 text events

The deterministic router accepts precomposed Vietnamese letters using strict
UTF-8 decoding and a bounded accent-folding table. Exact allowlist matching
and explicit chat routing remain unchanged. The assistant text event API
appends complete validated strings atomically, rejects malformed UTF-8,
control characters and oversized input, and invalidates pending approval on
successful edits. Backspace erases a full UTF-8 code point (not a grapheme).
Desktop preset submission now rejects a failed insertion rather than previewing
a truncated prefix. No new tool privileges or cloud egress are introduced.
The PS/2 key path remains ASCII; Unicode IME, combining-mark normalization,
font rendering and generalized text widgets are separate acceptance gates.
Tests cover Vietnamese commands, atomic rejection and byte boundaries. CI
and framebuffer acceptance must be verified independently.

## Checkpoint: opt-in basic Telex input

Assistant Tab toggles explicit Telex mode; ASCII input is the default. The
bounded composition engine handles common Vietnamese vowel shapes, tone
keys and dd in the current word, invalidating pending approval on changes.
It is a basic IME, not a complete Vietnamese orthographic engine: multi-vowel
tone placement, repeated-key escapes, normalization of combining sequences,
visual glyph rendering and IME support in other apps remain follow-up work.
No new action scope or cloud egress is introduced. Host tests cover common
commands, byte limits and approval invalidation; verify CI before release.

## Checkpoint: Vietnamese native typography

The GOP desktop renderer now decodes UTF-8 scalars, looks up Vietnamese
precomposed glyphs in a generated Inter atlas, and clips/wraps without
splitting UTF-8 sequences. The UEFI build needs Python Pillow (python3-pil
on Debian/Ubuntu) to generate the atlas from assets/fonts/Inter.ttf;
no font download or runtime dependency is introduced. Assistant presets
and selected labels are localized; chat backspace preserves scalar boundaries.
The host desktop-font-test covers widths, malformed input and glyph presence.
This is not full Unicode shaping, grapheme segmentation or full localization.
Visual fidelity and actual UEFI framebuffer interaction still need acceptance.

## Checkpoint: typography build and guest acceptance

The combined BIOS workflow also builds UEFI and must install python3-pil.
Both x86 workflows now include the font dependency and desktop-font-test.
FONT_PYTHON selects the interpreter for font generation (default python3).
The guest test adds PS/2 Telex input, preview and confirmed Files route parity,
with PPM captures of the typed and preview states. The clipping budget reserves
ellipsis width conservatively. CI and visual inspection remain separate gates;
no full Unicode shaping, new privileges or cloud egress is claimed.

## Checkpoint: bounded consumer workflows

Three exact two-step recipes (English or Vietnamese) combine an appearance
change with opening Files or Settings. The preview shows both typed actions;
each requires a separate user confirmation. Preflight checks remaining scopes,
and each dispatch reuses the existing broker with a fresh single-action preview.
Edits, mode changes, clearing or closing the overlay cancel the pending recipe;
failures stop it, without pretending to undo an already dispatched action.
Audit events remain in memory and report dispatch status, not completion of
arbitrary file operations. The model cannot create or execute a recipe. Tests
cover scope denial before the first action, cancellation, failed dispatch,
input mutation, replay and separate QEMU confirmations. No cloud egress or
new backend capabilities are introduced.

## Checkpoint: read-only USB root catalog

Before ExitBootServices, the UEFI loader enumerates the actual boot volume
root and copies at most 24 bounded metadata entries into its owned handoff
page. EFI_FILE_INFO size, terminator and name characters are validated;
unsupported names or exhausted scan budget mark a partial snapshot. Names
are data only and never used for path execution. Files displays actual names,
file byte counts and directory markers, with local case-insensitive ASCII
filename filtering and optional basic Telex input. No firmware services are
called after exit. This is a boot-time snapshot, not a live mounted VFS, and
only the boot volume root is covered. No document contents, recursive
traversal, rename, writes, deletion or external egress are enabled. Tests
cover malformed metadata, bounds, search and QEMU framebuffer interaction.

## Checkpoint: native FAT directory foundation

Separate FAT32 volume geometry from model lookup. A bounded read-only directory visitor enumerates short names and metadata from actual block devices, independent of MODEL.RAM. Directory chains are checked before enumeration, with a 1024-cluster budget. No long-name resolution, path authorization, mount discovery, UEFI USB runtime driver or desktop integration is claimed. Existing model load and write behavior remains separate. The storage regression checks root enumeration and invalid directory handles.

## Regression checkpoint: FAT32 geometry refactor

The native directory refactor moved sectors-per-cluster and cluster count
into the mounted FatFile geometry. The legacy model lookup must use f->spc
and f->clusters, not the removed local variables. Both x86 builds caught
this regression. Extend the disposable disk test to mount without MODEL.RAM,
reject a cyclic root directory before visitor dispatch and restore the image
for the existing model read/write and fragmentation regressions. No new
filesystem mutation, agent capability or network access is exposed.

## Checkpoint: scoped read-only FAT paths

Add relative short-name stat, listing and bounded reads rooted at a directory
chosen by trusted code. Reject absolute paths, dot components, alternate
separators, malformed names and depth beyond eight before disk access.
Resolve each component by unique directory entry; reject ancestor aliases,
ambiguous names and non-directory intermediate components. Reads are capped
at 64 KiB per call and 8192 clusters per validated chain. The synthetic
nested directory is created only in the disposable host test disk, then
restored for existing model regressions. No user-facing raw cluster handle,
write API, automatic document ingestion or cloud egress is added.
This is a trusted-caller namespace restriction, not a filesystem sandbox:
malicious FAT cross-links and media changes require further validation,
Unicode LFN, mount management and broker authorization remain outstanding.

## Product checkpoint: local document workspace (experimental transport)

The Files page now offers an explicit D action for an experimental ATA
workspace in QEMU TCG, separate from the existing USB snapshot. Only a
GPT/FAT32 DOCS directory is accepted; the device is stripped of write and
flush callbacks. A bounded browser supports directory navigation, filename
filtering, text preview (TXT, MD, LOG), back and refresh, with explicit
unsupported/error/truncated states. No data is supplied to AI or a network.
Preview is capped at 2048 bytes and controls are rejected or sanitized;
UI restricts rendered code points. The trusted scope is not an adversarial
filesystem sandbox. Actual physical ATA/USB/NVMe and Unicode long names,
large document support, persistent operations and user-facing permissions
are still product release gates. A separate QEMU PC fixture attaches a real
IDE disk and captures workspace transitions. Framebuffer changes are not
proof of visual quality or text content; host storage regression is separate.

The storage host regression also exercises the actual browser state with
real disposable FAT sectors, exact preview bytes, empty text, preview
clearing, read-only callbacks and unchanged write counters. Guest capture
comparison excludes the clock and requires restoration of the parent view.

## Product checkpoint: VFAT long filenames

FAT32 enumeration now decodes ordered, checksum-bound VFAT LFN slots across
sector/cluster boundaries, validates UTF-16 scalars and converts to bounded
UTF-8. Malformed or unsupported LFN names fall back to the validated short
alias. Relative lookup supports long names and aliases, fails closed on
ambiguous matches, and rejects traversal, invalid UTF-8 and reserved syntax.
The product browser accepts the same names; breadcrumbs no longer concatenate
an unbounded path into a fixed label. Tests use a real Vietnamese LFN fixture
on the disposable host and QEMU disks. Limits: 255 UTF-8 bytes per component,
eight components, ASCII case-insensitive lookup and exact non-ASCII matching;
no Unicode normalization, full case folding, LFN writes or media sandbox.

## Product checkpoint: paged local text reader

The document viewer reads successive 2048-byte nominal windows with three
bytes of lookahead, validates UTF-8 and assigns a scalar crossing a page
boundary to the earlier page. It displays the actual byte range and total,
allows previous/next and vertical line scrolling with keyboard or pointer,
and rechecks file size and starting cluster before loading a page. Invalid
text, failed reads and changed metadata stop the reader with a visible error.
Host tests assert exact bytes on both sides of a Vietnamese scalar boundary;
QEMU tests exercise next, previous, scroll and return navigation. The existing
FAT chain budget still limits file size. This is not editing or write support;
no new privileges, cloud routes or filesystem mutation are enabled.

## Writable workspace: transactional data foundation

A separate 128-sector experimental ACWORK1 disk stores eight bounded text
records in alternating CRC-checked banks. Each mutation invalidates the
inactive bank, flushes data, and publishes a generation commit record. A
failed write/flush disables further operations until remount. The previous
valid bank remains available; CRC is corruption detection, not encryption
or authenticity. The ATA write path is restricted to QEMU TCG, exact disk
size and marker; no partition table or marker is writable. Existing FAT
and model-loading paths remain unchanged. Host fault injection covers each
write/flush boundary, rename, duplicate, trash, restore and purge. This is
not a general writable FAT filesystem, power-loss hardware certification,
or secure erasure. Physical disk writes remain unsupported.

The Files UI now exposes the dedicated writable volume with create, edit,
rename, copy, trash, restore, purge and explicit save/discard confirmations.
The keyboard path and mouse controls use typed local functions, not the model
or REST. A QEMU regression creates a file, boots again, edits and checks the
committed raw bank bytes after rename/copy/trash/restore. User-visible limits
are eight records and 1975 ASCII text bytes; UTF-8 editing, arbitrary files,
folders, physical drivers, permissions and secure erase are not yet supported.

## Product checkpoint: native Vietnamese writable documents

Reuse the existing bounded Telex composer on the word before the editor
cursor. Insertions preserve the suffix, cursor motion/backspace operate on
complete UTF-8 scalars, and edits fail without mutation when capacity is
exceeded. Ctrl+Space or EN/VI toggles input mode. Workspace names and bodies
are validated UTF-8 with disallowed control/directional scalars; ASCII name
comparison remains case-insensitive, non-ASCII exact. The on-disk ACWORK1
layout is unchanged. Host tests cover Telex, mid-word edits, boundary
capacity and UTF-8 persistence; QEMU types a Vietnamese name and body and
checks the actual committed bytes across reboot. Still a bounded experimental
volume, not general FAT writes, complete IME or physical storage support.
