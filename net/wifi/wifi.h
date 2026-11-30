#ifndef AICORE_WIFI_H
#define AICORE_WIFI_H
#include <stdint.h>
#include <stddef.h>

/* Discovery is not driver support: only an installed driver may scan. */
typedef struct { uint16_t vendor, device; const char *family; } WifiPciId;
typedef enum { WIFI_NO_DEVICE, WIFI_UNSUPPORTED, WIFI_READY, WIFI_SCANNING, WIFI_ERROR } WifiState;
typedef struct {
    const char *name;
    int (*matches)(uint16_t vendor, uint16_t device);
    int (*start_scan)(void *context);
    void *context;
} WifiDriver;
typedef struct { WifiState state; uint16_t vendor, device; const WifiPciId *identity; const WifiDriver *driver; } WifiDevice;
const WifiPciId *wifi_pci_identity(uint16_t vendor, uint16_t device);
void wifi_discover(WifiDevice *out, int present, uint16_t vendor, uint16_t device,
                   const WifiDriver *const *drivers, size_t count);
int wifi_scan_start(WifiDevice *device);
#endif
