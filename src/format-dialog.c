#include "format-dialog.h"

#include <string.h>

struct _FormatDialog {
  AdwDialog        parent;
  UsbDevice       *device;
  GtkButton       *format_btn;
  GtkDropDown     *fs_dropdown;
  GtkEditable     *label_entry;
  GtkCheckButton  *quick_check;
  GtkLabel        *status_label;
  GtkWidget       *progress_box;
  gboolean         formatting;
};

G_DEFINE_TYPE (FormatDialog, format_dialog, ADW_TYPE_DIALOG)

typedef struct {
  char     *object_path;
  char     *mount_point;
  char     *fstype;
  char     *label;
  gboolean  quick;
} FormatParams;

static FormatParams *
format_params_new (const char *object_path,
                   const char *mount_point,
                   const char *fstype,
                   const char *label,
                   gboolean    quick)
{
  FormatParams *p = g_new0 (FormatParams, 1);
  p->object_path  = g_strdup (object_path);
  p->mount_point  = g_strdup (mount_point);
  p->fstype       = g_strdup (fstype);
  p->label        = g_strdup (label);
  p->quick        = quick;
  return p;
}

static void
format_params_free (FormatParams *p)
{
  if (!p) return;
  g_free (p->object_path);
  g_free (p->mount_point);
  g_free (p->fstype);
  g_free (p->label);
  g_free (p);
}

static void
set_ui_enabled (FormatDialog *self,
                gboolean      enabled)
{
  gtk_widget_set_sensitive (GTK_WIDGET (self->fs_dropdown), enabled);
  gtk_widget_set_sensitive (GTK_WIDGET (self->label_entry), enabled);
  gtk_widget_set_sensitive (GTK_WIDGET (self->quick_check), enabled);
  gtk_widget_set_sensitive (GTK_WIDGET (self->format_btn), enabled);
}

static void
format_device_in_thread (GTask        *task,
                         gpointer      source,
                         gpointer      task_data,
                         GCancellable *cancellable)
{
  FormatParams *p = (FormatParams *) task_data;
  GError *error = NULL;

  if (p->mount_point && *(p->mount_point)) {
    GError *um_err = NULL;
    udisks2_unmount_device (p->object_path, cancellable, &um_err);
    g_clear_error (&um_err);
  }

  gboolean ok = udisks2_format_device (p->object_path,
                                        p->fstype,
                                        p->label, p->quick,
                                        cancellable, &error);
  if (!ok) {
    g_task_return_error (task, error);
    return;
  }

  g_task_return_boolean (task, TRUE);
}

static void
on_format_finished (GObject      *source,
                    GAsyncResult *result,
                    gpointer      user_data)
{
  FormatDialog *self = FORMAT_DIALOG (source);
  GError *error = NULL;

  gboolean success = FALSE;
  GTask *task = G_TASK (result);
  success = g_task_propagate_boolean (task, &error);
  g_object_unref (task);

  self->formatting = FALSE;
  gtk_widget_set_visible (self->progress_box, FALSE);
  set_ui_enabled (self, TRUE);

  if (!success) {
    gtk_label_set_markup (self->status_label,
                          error ? error->message : "Format failed");
    g_clear_error (&error);
    return;
  }

  gtk_label_set_markup (self->status_label, "Format complete!");
  g_timeout_add_seconds (1, G_SOURCE_FUNC (adw_dialog_close), self);
}

static void
do_format (FormatDialog *self)
{
  if (self->formatting)
    return;

  guint selected = gtk_drop_down_get_selected (self->fs_dropdown);
  const char *fstypes[] = {"vfat", "ntfs", "exfat", "ext4", "btrfs", "xfs"};
  const char *fstype = fstypes[MIN (selected, 5)];
  const char *label  = gtk_editable_get_text (self->label_entry);
  gboolean    quick  = gtk_check_button_get_active (self->quick_check);

  FormatParams *p = format_params_new (self->device->object_path,
                                        self->device->mount_point,
                                        fstype, label, quick);

  self->formatting = TRUE;
  gtk_widget_set_visible (self->progress_box, TRUE);
  set_ui_enabled (self, FALSE);
  gtk_label_set_markup (self->status_label, "Formatting…");

  GTask *task = g_task_new (self, NULL, on_format_finished, NULL);
  g_task_set_task_data (task, p, (GDestroyNotify) format_params_free);
  g_task_run_in_thread (task, format_device_in_thread);
  g_object_unref (task);
}

static void
on_alert_response (AdwAlertDialog *alert,
                   const char     *response,
                   FormatDialog   *self)
{
  if (g_strcmp0 (response, "format") == 0)
    do_format (self);
}

static void
on_confirm_format (GtkButton    *button,
                   FormatDialog *self)
{
  if (self->formatting)
    return;

  AdwAlertDialog *alert = ADW_ALERT_DIALOG (adw_alert_dialog_new (
      "Confirm Format",
      "This will permanently destroy all data on the device.\n"
      "This action cannot be undone."));
  adw_alert_dialog_add_response (alert, "cancel", "_Cancel");
  adw_alert_dialog_add_response (alert, "format", "_Format");
  adw_alert_dialog_set_default_response (alert, "cancel");
  adw_alert_dialog_set_close_response (alert, "cancel");
  g_signal_connect (alert, "response", G_CALLBACK (on_alert_response), self);
  adw_dialog_present (ADW_DIALOG (alert), GTK_WIDGET (self));
}

static void
format_dialog_init (FormatDialog *self)
{
}

static void
format_dialog_finalize (GObject *object)
{
  FormatDialog *self = FORMAT_DIALOG (object);
  if (self->device)
    usb_device_free (self->device);
  G_OBJECT_CLASS (format_dialog_parent_class)->finalize (object);
}

static void
format_dialog_class_init (FormatDialogClass *klass)
{
  GObjectClass *object_class = G_OBJECT_CLASS (klass);
  object_class->finalize = format_dialog_finalize;
}

FormatDialog *
format_dialog_new (GtkWindow  *parent,
                   UsbDevice  *device,
                   const char *human_size)
{
  FormatDialog *self = g_object_new (FORMAT_DIALOG_TYPE, NULL);
  self->device = device ? usb_device_copy (device) : NULL;
  self->formatting = FALSE;

  GtkWidget *content = gtk_box_new (GTK_ORIENTATION_VERTICAL, 4);
  gtk_widget_set_margin_start (content, 12);
  gtk_widget_set_margin_end (content, 12);
  gtk_widget_set_margin_top (content, 12);
  gtk_widget_set_margin_bottom (content, 12);
  gtk_widget_set_size_request (content, 420, -1);
  adw_dialog_set_child (ADW_DIALOG (self), content);

  GtkLabel *warning = GTK_LABEL (gtk_label_new (
      "⚠ All data on the device will be destroyed!"));
  gtk_widget_add_css_class (GTK_WIDGET (warning), "warning");
  gtk_label_set_xalign (warning, 0.5);
  gtk_box_append (GTK_BOX (content), GTK_WIDGET (warning));

  char *info = g_strdup_printf (
      "<b>Device:</b> %s\n<b>Size:</b> %s",
      device->device, human_size);
  if (device->label && *device->label) {
    char *tmp = g_strdup_printf ("%s\n<b>Label:</b> %s", info, device->label);
    g_free (info);
    info = tmp;
  }
  GtkLabel *info_label = GTK_LABEL (gtk_label_new (""));
  gtk_label_set_markup (info_label, info);
  g_free (info);
  gtk_label_set_xalign (info_label, 0.0);
  gtk_widget_set_margin_top (GTK_WIDGET (info_label), 8);
  gtk_widget_set_margin_bottom (GTK_WIDGET (info_label), 8);
  gtk_box_append (GTK_BOX (content), GTK_WIDGET (info_label));

  GtkSeparator *sep = GTK_SEPARATOR (gtk_separator_new (GTK_ORIENTATION_HORIZONTAL));
  gtk_box_append (GTK_BOX (content), GTK_WIDGET (sep));

  AdwEntryRow *label_row = ADW_ENTRY_ROW (adw_entry_row_new ());
  adw_preferences_row_set_title (ADW_PREFERENCES_ROW (label_row), "Volume label");
  if (device->label && *device->label)
    gtk_editable_set_text (GTK_EDITABLE (label_row), device->label);
  gtk_box_append (GTK_BOX (content), GTK_WIDGET (label_row));
  self->label_entry = GTK_EDITABLE (label_row);

  GtkBox *fs_box = GTK_BOX (gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6));
  gtk_widget_set_margin_top (GTK_WIDGET (fs_box), 8);
  gtk_box_append (GTK_BOX (content), GTK_WIDGET (fs_box));

  GtkLabel *fs_label = GTK_LABEL (gtk_label_new ("Filesystem type:"));
  gtk_box_append (fs_box, GTK_WIDGET (fs_label));

  const char *fs_items[] = {"FAT32", "NTFS", "exFAT", "ext4", "btrfs", "XFS", NULL};
  GtkStringList *fs_list = gtk_string_list_new (fs_items);
  self->fs_dropdown = GTK_DROP_DOWN (gtk_drop_down_new (G_LIST_MODEL (fs_list), NULL));
  gtk_box_append (fs_box, GTK_WIDGET (self->fs_dropdown));

  AdwActionRow *quick_row = ADW_ACTION_ROW (adw_action_row_new ());
  adw_preferences_row_set_title (ADW_PREFERENCES_ROW (quick_row), "Quick format");
  adw_action_row_set_subtitle (quick_row,
      "Quick format only writes filesystem structures. "
      "Uncheck to overwrite with zeros.");
  self->quick_check = GTK_CHECK_BUTTON (gtk_check_button_new ());
  gtk_check_button_set_active (self->quick_check, TRUE);
  adw_action_row_add_suffix (quick_row, GTK_WIDGET (self->quick_check));
  gtk_widget_set_margin_top (GTK_WIDGET (quick_row), 8);
  gtk_box_append (GTK_BOX (content), GTK_WIDGET (quick_row));

  GtkBox *progress_box = GTK_BOX (gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6));
  gtk_widget_set_visible (GTK_WIDGET (progress_box), FALSE);
  gtk_box_append (GTK_BOX (content), GTK_WIDGET (progress_box));
  self->progress_box = GTK_WIDGET (progress_box);

  GtkProgressBar *progress = GTK_PROGRESS_BAR (gtk_progress_bar_new ());
  gtk_progress_bar_pulse (progress);
  gtk_box_append (progress_box, GTK_WIDGET (progress));

  self->status_label = GTK_LABEL (gtk_label_new (""));
  gtk_label_set_xalign (self->status_label, 0.0);
  gtk_box_append (GTK_BOX (content), GTK_WIDGET (self->status_label));

  GtkBox *button_box = GTK_BOX (gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6));
  gtk_widget_set_halign (GTK_WIDGET (button_box), GTK_ALIGN_END);
  gtk_widget_set_margin_top (GTK_WIDGET (button_box), 8);
  gtk_box_append (GTK_BOX (content), GTK_WIDGET (button_box));

  GtkButton *cancel_btn = GTK_BUTTON (gtk_button_new_with_label ("Cancel"));
  g_signal_connect_swapped (cancel_btn, "clicked",
                            G_CALLBACK (adw_dialog_close), self);
  gtk_box_append (button_box, GTK_WIDGET (cancel_btn));

  self->format_btn = GTK_BUTTON (gtk_button_new_with_label ("Format"));
  gtk_widget_add_css_class (GTK_WIDGET (self->format_btn), "destructive-action");
  g_signal_connect (self->format_btn, "clicked",
                    G_CALLBACK (on_confirm_format), self);
  gtk_box_append (button_box, GTK_WIDGET (self->format_btn));

  return self;
}
