# P0 model-free boot

OVMF run 46245445762 starts EFI application but returns Not Found before handoff. Fixed-address allocation at 8 MiB is a hypothesis, not confirmed. Trial moves kernel window to 32–40 MiB, adds stage diagnostics and separate offline/no-model acceptance before existing GGUF chat/SSE regression. Pending CI. Native HTTPS download, writable persistent cache, resume, checksum, hardware drivers remain open. ATA bulk/8B work remains on v0.13-ata-bulk; no promotion of dev-latest or main.
