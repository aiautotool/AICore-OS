# ADR 0005: Dual Platform Foundation

## Status

Accepted for Milestone 1 on the `2.0` baseline.

## Decision

AICore Common code depends on a small platform contract in `platform/platform.h`.
The Linux adapter uses POSIX monotonic time and `/proc/meminfo`; the Native
adapter uses the UEFI kernel clock source and deliberately does not read host
files. Platform-dependent code stays behind these adapters so the Native UEFI
boot path is preserved while a Linux product target can be built and tested.

## Scope and limits

This milestone proves the build boundary and runtime contract only. It does not
claim process isolation, a Linux desktop, GPU support, agent permissions or
portable hardware support. Those remain later milestones and must use the same
adapter boundary instead of branching inside common agent code.

## Evidence

`make dual-platform-test` compiles the Native adapter freestanding and runs the
Linux contract test. `make linux-target` builds and runs `build/aicore-linux`.
The existing `make uefi` and QEMU regression suite remain the Native acceptance
path.
