#include "wifi.h"
/* PCI identities corroborated against upstream Linux driver tables. Naming a
 * family here does not make that driver available in AICore OS. */
static const WifiPciId identities[] = {
    {0x8086, 0x2723, "Intel AX200 family"},
    {0x8086, 0x2725, "Intel AX210 family"},
    {0x10ec, 0xb852, "Realtek RTL8852BE"},
};
const WifiPciId *wifi_pci_identity(uint16_t vendor, uint16_t device) {
    for (size_t i=0;i<sizeof identities/sizeof identities[0];i++)
        if (identities[i].vendor==vendor && identities[i].device==device) return &identities[i];
    return 0;
}
void wifi_discover(WifiDevice *out, int present, uint16_t vendor, uint16_t device,
                   const WifiDriver *const *drivers, size_t count) {
    if (!out) return;
    *out=(WifiDevice){0};
    if (!present) { out->state=WIFI_NO_DEVICE; return; }
    out->vendor=vendor;out->device=device;out->identity=wifi_pci_identity(vendor,device);out->state=WIFI_UNSUPPORTED;
    if (!drivers) return;
    for (size_t i=0;i<count;i++) {
        const WifiDriver *d=drivers[i];
        if (d && d->matches && d->matches(vendor,device)) { out->driver=d;out->state=WIFI_READY;return; }
    }
}
int wifi_scan_start(WifiDevice *device) {
    if (!device || device->state!=WIFI_READY || !device->driver || !device->driver->start_scan) return 0;
    if (!device->driver->start_scan(device->driver->context)) { device->state=WIFI_ERROR; return 0; }
    device->state=WIFI_SCANNING;return 1;
}
