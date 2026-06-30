#pragma once

#include <glib.h>
#include <gio/gio.h>

G_BEGIN_DECLS

#define UDISKS2_SERVICE      "org.freedesktop.UDisks2"
#define UDISKS2_MANAGER_PATH "/org/freedesktop/UDisks2/Manager"
#define UDISKS2_MANAGER_IFACE "org.freedesktop.UDisks2.Manager"
#define UDISKS2_DRIVE_IFACE  "org.freedesktop.UDisks2.Drive"
#define UDISKS2_BLOCK_IFACE  "org.freedesktop.UDisks2.Block"
#define UDISKS2_FS_IFACE     "org.freedesktop.UDisks2.Filesystem"
#define UDISKS2_PT_IFACE     "org.freedesktop.UDisks2.PartitionTable"

typedef struct {
    char       *object_path;
    char       *device;
    char       *drive_path;
    char       *label;
    char       *id_type;
    guint64     size;
    gboolean    removable;
    char       *mount_point;
    char       *vendor;
    char       *model;
} UsbDevice;

void        usb_device_free          (UsbDevice      *device);
UsbDevice  *usb_device_copy          (const UsbDevice *device);
GPtrArray  *udisks2_list_devices     (GCancellable   *cancellable,
                                      GError        **error);
gboolean    udisks2_unmount_device   (const char     *object_path,
                                      GCancellable   *cancellable,
                                      GError        **error);
gboolean    udisks2_format_device    (const char     *object_path,
                                      const char     *fstype,
                                      const char     *label,
                                      gboolean        quick,
                                      GCancellable   *cancellable,
                                      GError        **error);

G_END_DECLS
