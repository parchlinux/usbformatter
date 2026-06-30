#pragma once

#include <adwaita.h>
#include "udisks2-client.h"

G_BEGIN_DECLS

#define FORMAT_DIALOG_TYPE (format_dialog_get_type ())
G_DECLARE_FINAL_TYPE (FormatDialog, format_dialog, FORMAT, DIALOG, AdwDialog)

FormatDialog *format_dialog_new (GtkWindow    *parent,
                                 UsbDevice    *device,
                                 const char   *human_size);

G_END_DECLS
