#include "udisks2-client.h"

#include <gio/gunixfdlist.h>
#include <string.h>

UsbDevice *
usb_device_copy (const UsbDevice *device)
{
  if (!device)
    return NULL;
  UsbDevice *copy = g_new0 (UsbDevice, 1);
  copy->object_path = g_strdup (device->object_path);
  copy->device      = g_strdup (device->device);
  copy->drive_path  = g_strdup (device->drive_path);
  copy->label       = g_strdup (device->label);
  copy->id_type     = g_strdup (device->id_type);
  copy->size        = device->size;
  copy->removable   = device->removable;
  copy->mount_point = g_strdup (device->mount_point);
  copy->vendor      = g_strdup (device->vendor);
  copy->model       = g_strdup (device->model);
  return copy;
}

void
usb_device_free (UsbDevice *device)
{
  if (!device)
    return;
  g_free (device->object_path);
  g_free (device->device);
  g_free (device->drive_path);
  g_free (device->label);
  g_free (device->id_type);
  g_free (device->mount_point);
  g_free (device->vendor);
  g_free (device->model);
  g_free (device);
}

static GVariant *
call_dbus_method (GDBusConnection *connection,
                   const char      *object_path,
                   const char      *interface_name,
                   const char      *method_name,
                   GVariant        *args,
                   GCancellable    *cancellable,
                   GError         **error)
{
  GDBusProxy *proxy;
  GVariant   *result = NULL;

  proxy = g_dbus_proxy_new_sync (connection,
                                 G_DBUS_PROXY_FLAGS_NONE,
                                 NULL,
                                 UDISKS2_SERVICE,
                                 object_path,
                                 interface_name,
                                 cancellable,
                                 error);
  if (!proxy)
    return NULL;

  result = g_dbus_proxy_call_sync (proxy, method_name, args,
                                   G_DBUS_CALL_FLAGS_NONE, -1,
                                   cancellable, error);
  g_object_unref (proxy);
  return result;
}

static GVariant *
unwrap_variant (GVariant *variant)
{
  if (!variant)
    return NULL;
  if (!g_variant_is_of_type (variant, G_VARIANT_TYPE_VARIANT))
    return g_variant_ref (variant);
  return g_variant_get_variant (variant);
}

static gboolean
read_property_boolean (GDBusConnection *connection,
                        const char      *object_path,
                        const char      *interface_name,
                        const char      *property_name)
{
  GError   *error = NULL;
  gboolean  value = FALSE;

  GVariant *result = call_dbus_method (connection,
                                        object_path,
                                        "org.freedesktop.DBus.Properties",
                                        "Get",
                                        g_variant_new ("(ss)", interface_name, property_name),
                                        NULL, &error);
  if (!result) {
    g_clear_error (&error);
    return FALSE;
  }

  GVariant *v = g_variant_get_child_value (result, 0);
  GVariant *inner = unwrap_variant (v);
  if (inner && g_variant_is_of_type (inner, G_VARIANT_TYPE_BOOLEAN))
    value = g_variant_get_boolean (inner);

  if (inner) g_variant_unref (inner);
  g_variant_unref (v);
  g_variant_unref (result);
  return value;
}

static void
get_block_device_info (GDBusConnection *connection,
                        const char      *object_path,
                        char           **out_device,
                        char           **out_drive_path)
{
  GVariant *result = call_dbus_method (connection,
                                        object_path,
                                        "org.freedesktop.DBus.Properties",
                                        "GetAll",
                                        g_variant_new ("(s)", UDISKS2_BLOCK_IFACE),
                                        NULL, NULL);
  if (!result)
    return;

  GVariant *dict = g_variant_get_child_value (result, 0);
  GVariantIter iter;
  g_variant_iter_init (&iter, dict);
  const char *key;
  GVariant   *val;
  while (g_variant_iter_next (&iter, "{sv}", &key, &val)) {
    GVariant *inner = unwrap_variant (val);
    if (!inner) {
      g_variant_unref (val);
      continue;
    }

    if (g_strcmp0 (key, "Device") == 0) {
      if (g_variant_is_of_type (inner, G_VARIANT_TYPE_BYTESTRING)) {
        const gchar *s = g_variant_get_bytestring (inner);
        if (s && *s)
          *out_device = g_strdup (s);
      }
    } else if (g_strcmp0 (key, "Drive") == 0) {
      if (g_variant_is_of_type (inner, G_VARIANT_TYPE_OBJECT_PATH)) {
        const char *s = g_variant_get_string (inner, NULL);
        if (s && *s)
          *out_drive_path = g_strdup (s);
      }
    }
    g_variant_unref (inner);
    g_variant_unref (val);
  }
  g_variant_unref (dict);
  g_variant_unref (result);
}

static void
fill_usb_device (GDBusConnection *connection,
                  UsbDevice       *device)
{
  GVariant *result = call_dbus_method (connection,
                                        device->object_path,
                                        "org.freedesktop.DBus.Properties",
                                        "GetAll",
                                        g_variant_new ("(s)", UDISKS2_BLOCK_IFACE),
                                        NULL, NULL);
  if (result) {
    GVariant *dict = g_variant_get_child_value (result, 0);
    GVariantIter iter;
    g_variant_iter_init (&iter, dict);
    const char *key;
    GVariant   *val;
    while (g_variant_iter_next (&iter, "{sv}", &key, &val)) {
      GVariant *inner = unwrap_variant (val);
      if (!inner) { g_variant_unref (val); continue; }

      if (g_strcmp0 (key, "IdLabel") == 0) {
        if (g_variant_is_of_type (inner, G_VARIANT_TYPE_STRING)) {
          const char *s = g_variant_get_string (inner, NULL);
          if (s && *s) device->label = g_strdup (s);
        }
      } else if (g_strcmp0 (key, "IdType") == 0) {
        if (g_variant_is_of_type (inner, G_VARIANT_TYPE_STRING)) {
          const char *s = g_variant_get_string (inner, NULL);
          if (s && *s) device->id_type = g_strdup (s);
        }
      } else if (g_strcmp0 (key, "Size") == 0) {
        if (g_variant_is_of_type (inner, G_VARIANT_TYPE_UINT64))
          device->size = g_variant_get_uint64 (inner);
      }
      g_variant_unref (inner);
      g_variant_unref (val);
    }
    g_variant_unref (dict);
    g_variant_unref (result);
  }

  if (!device->drive_path)
    return;

  result = call_dbus_method (connection,
                              device->drive_path,
                              "org.freedesktop.DBus.Properties",
                              "GetAll",
                              g_variant_new ("(s)", UDISKS2_DRIVE_IFACE),
                              NULL, NULL);
  if (result) {
    GVariant *dict = g_variant_get_child_value (result, 0);
    GVariantIter iter;
    g_variant_iter_init (&iter, dict);
    const char *key;
    GVariant   *val;
    while (g_variant_iter_next (&iter, "{sv}", &key, &val)) {
      GVariant *inner = unwrap_variant (val);
      if (!inner) { g_variant_unref (val); continue; }

      if (g_strcmp0 (key, "Vendor") == 0) {
        if (g_variant_is_of_type (inner, G_VARIANT_TYPE_STRING)) {
          const char *s = g_variant_get_string (inner, NULL);
          if (s && *s) device->vendor = g_strdup (s);
        }
      } else if (g_strcmp0 (key, "Model") == 0) {
        if (g_variant_is_of_type (inner, G_VARIANT_TYPE_STRING)) {
          const char *s = g_variant_get_string (inner, NULL);
          if (s && *s) device->model = g_strdup (s);
        }
      }
      g_variant_unref (inner);
      g_variant_unref (val);
    }
    g_variant_unref (dict);
    g_variant_unref (result);
  }

  result = call_dbus_method (connection,
                              device->object_path,
                              "org.freedesktop.DBus.Properties",
                              "GetAll",
                              g_variant_new ("(s)", UDISKS2_FS_IFACE),
                              NULL, NULL);
  if (result) {
    GVariant *dict = g_variant_get_child_value (result, 0);
    GVariantIter iter;
    g_variant_iter_init (&iter, dict);
    const char *key;
    GVariant   *val;
    while (g_variant_iter_next (&iter, "{sv}", &key, &val)) {
      GVariant *inner = unwrap_variant (val);
      if (!inner) { g_variant_unref (val); continue; }

      if (g_strcmp0 (key, "MountPoints") == 0 &&
          g_variant_is_of_type (inner, G_VARIANT_TYPE_ARRAY)) {
        GVariantIter array_iter;
        g_variant_iter_init (&array_iter, inner);
        GVariant *bytes_val;
        if (g_variant_iter_next (&array_iter, "@ay", &bytes_val)) {
          if (g_variant_is_of_type (bytes_val, G_VARIANT_TYPE_BYTESTRING)) {
            const gchar *s = g_variant_get_bytestring (bytes_val);
            if (s && *s) device->mount_point = g_strdup (s);
          }
          g_variant_unref (bytes_val);
        }
      }
      g_variant_unref (inner);
      g_variant_unref (val);
    }
    g_variant_unref (dict);
    g_variant_unref (result);
  }
}

GPtrArray *
udisks2_list_devices (GCancellable *cancellable,
                      GError      **error)
{
  GDBusConnection *connection;

  connection = g_bus_get_sync (G_BUS_TYPE_SYSTEM, cancellable, error);
  if (!connection)
    return NULL;

  GVariant *result = call_dbus_method (connection,
                                        UDISKS2_MANAGER_PATH,
                                        UDISKS2_MANAGER_IFACE,
                                        "GetBlockDevices",
                                        g_variant_new ("(a{sv})", NULL),
                                        cancellable, error);
  if (!result) {
    g_object_unref (connection);
    return NULL;
  }

  GPtrArray *devices = g_ptr_array_new_with_free_func ((GDestroyNotify) usb_device_free);

  GVariant *paths = g_variant_get_child_value (result, 0);
  GVariantIter iter;
  g_variant_iter_init (&iter, paths);
  const char *obj_path;
  while (g_variant_iter_next (&iter, "o", &obj_path)) {
    char *device_path = NULL;
    char *drive_path  = NULL;

    get_block_device_info (connection, obj_path,
                           &device_path, &drive_path);

    if (!drive_path) {
      g_free (device_path);
      continue;
    }

    gboolean removable = read_property_boolean (connection,
                                                  drive_path,
                                                  UDISKS2_DRIVE_IFACE,
                                                  "Removable");
    if (!removable) {
      removable = read_property_boolean (connection,
                                          drive_path,
                                          UDISKS2_DRIVE_IFACE,
                                          "MediaRemovable");
    }

    if (!removable) {
      g_free (device_path);
      g_free (drive_path);
      continue;
    }

    gboolean has_pt = FALSE;
    GError *pt_err = NULL;
    GVariant *pt_result = g_dbus_connection_call_sync (connection,
                                                        UDISKS2_SERVICE,
                                                        obj_path,
                                                        "org.freedesktop.DBus.Properties",
                                                        "GetAll",
                                                        g_variant_new ("(s)", UDISKS2_PT_IFACE),
                                                        NULL,
                                                        G_DBUS_CALL_FLAGS_NONE,
                                                        -1,
                                                        NULL,
                                                        &pt_err);
    if (pt_result) {
      has_pt = TRUE;
      g_variant_unref (pt_result);
    } else {
      g_clear_error (&pt_err);
    }

    if (has_pt) {
      g_free (device_path);
      g_free (drive_path);
      continue;
    }

    UsbDevice *dev = g_new0 (UsbDevice, 1);
    dev->object_path = g_strdup (obj_path);
    dev->device      = device_path;
    dev->drive_path  = drive_path;
    dev->removable   = TRUE;
    fill_usb_device (connection, dev);

    g_ptr_array_add (devices, dev);
  }

  g_variant_unref (paths);
  g_variant_unref (result);
  g_object_unref (connection);

  return devices;
}

gboolean
udisks2_unmount_device (const char   *object_path,
                        GCancellable *cancellable,
                        GError      **error)
{
  GDBusConnection *connection;

  connection = g_bus_get_sync (G_BUS_TYPE_SYSTEM, cancellable, error);
  if (!connection)
    return FALSE;

  GVariant *result = call_dbus_method (connection,
                                        object_path,
                                        UDISKS2_FS_IFACE,
                                        "Unmount",
                                        g_variant_new ("(a{sv})", NULL),
                                        cancellable, error);
  g_object_unref (connection);

  if (!result)
    return FALSE;

  g_variant_unref (result);
  return TRUE;
}

gboolean
udisks2_format_device (const char   *object_path,
                        const char   *fstype,
                        const char   *label,
                        gboolean      quick,
                        GCancellable *cancellable,
                        GError      **error)
{
  GDBusConnection *connection;

  connection = g_bus_get_sync (G_BUS_TYPE_SYSTEM, cancellable, error);
  if (!connection)
    return FALSE;

  GError *um_err = NULL;
  udisks2_unmount_device (object_path, cancellable, &um_err);
  g_clear_error (&um_err);

  GVariantBuilder builder;
  g_variant_builder_init (&builder, G_VARIANT_TYPE ("a{sv}"));

  if (label && *label)
    g_variant_builder_add (&builder, "{sv}",
                           "label", g_variant_new_string (label));

  g_variant_builder_add (&builder, "{sv}",
                         "no-wipe-metadata", g_variant_new_boolean (quick));

  GVariant *result = call_dbus_method (connection,
                                        object_path,
                                        UDISKS2_BLOCK_IFACE,
                                        "Format",
                                        g_variant_new ("(sa{sv})", fstype, &builder),
                                        cancellable, error);
  g_object_unref (connection);

  if (!result)
    return FALSE;

  g_variant_unref (result);
  return TRUE;
}
