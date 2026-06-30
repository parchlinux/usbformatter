#include "main-window.h"
#include "format-dialog.h"

#include <string.h>

struct _MainWindow {
  AdwWindow    parent;
  GtkListBox  *list_box;
  GtkLabel    *status_label;
  GtkButton   *format_button;
  GPtrArray   *devices;
};

G_DEFINE_TYPE (MainWindow, main_window, ADW_TYPE_WINDOW)

static char *
human_size (guint64 bytes)
{
  if (bytes == 0)
    return g_strdup ("Unknown");

  static const char *units[] = {"B", "KiB", "MiB", "GiB", "TiB"};
  int    unit_index = 0;
  double size = (double) bytes;

  while (size >= 1024.0 && unit_index < 4) {
    size /= 1024.0;
    unit_index++;
  }

  return g_strdup_printf ("%.1f %s", size, units[unit_index]);
}

static void
refresh_devices (MainWindow *self)
{
  GError *error = NULL;

  while (gtk_list_box_get_row_at_index (self->list_box, 0)) {
    GtkWidget *row = GTK_WIDGET (gtk_list_box_get_row_at_index (self->list_box, 0));
    gtk_list_box_remove (self->list_box, row);
  }

  if (self->devices) {
    g_ptr_array_unref (self->devices);
    self->devices = NULL;
  }

  gtk_widget_set_sensitive (GTK_WIDGET (self->format_button), FALSE);

  self->devices = udisks2_list_devices (NULL, &error);
  if (!self->devices) {
    gtk_label_set_label (self->status_label,
                         error ? error->message : "Failed to list devices");
    g_clear_error (&error);
    return;
  }

  if (self->devices->len == 0) {
    gtk_label_set_label (self->status_label, "No removable devices found");
    return;
  }

  gtk_label_set_label (self->status_label, "");

  for (guint i = 0; i < self->devices->len; i++) {
    UsbDevice *dev = g_ptr_array_index (self->devices, i);

    char *size_str = human_size (dev->size);
    GString *markup = g_string_new ("");

    if (dev->vendor && dev->model && *dev->vendor && *dev->model)
      g_string_printf (markup, "<b>%s %s</b>\n<small>%s  —  %s",
                       dev->vendor, dev->model, dev->device, size_str);
    else if (dev->label && *dev->label)
      g_string_printf (markup, "<b>%s</b>\n<small>%s  —  %s",
                       dev->label, dev->device, size_str);
    else
      g_string_printf (markup, "<b>%s</b>\n<small>%s",
                       dev->device, dev->device);

    if (dev->mount_point && *dev->mount_point)
      g_string_append_printf (markup, "  (mounted at %s)", dev->mount_point);

    g_string_append (markup, "</small>");
    g_free (size_str);

    GtkWidget *label = gtk_label_new (NULL);
    gtk_label_set_markup (GTK_LABEL (label), markup->str);
    g_string_free (markup, TRUE);
    gtk_label_set_xalign (GTK_LABEL (label), 0.0);
    gtk_widget_set_margin_start (label, 12);
    gtk_widget_set_margin_end (label, 12);
    gtk_widget_set_margin_top (label, 8);
    gtk_widget_set_margin_bottom (label, 8);

    GtkWidget *row = gtk_list_box_row_new ();
    gtk_list_box_row_set_child (GTK_LIST_BOX_ROW (row), label);
    gtk_list_box_append (self->list_box, row);
  }

  GtkWidget *first = GTK_WIDGET (gtk_list_box_get_row_at_index (self->list_box, 0));
  if (first)
    gtk_list_box_select_row (self->list_box, GTK_LIST_BOX_ROW (first));
}

static void
on_selection_changed (GtkListBox *box,
                      gpointer    user_data)
{
  MainWindow *self = MAIN_WINDOW (user_data);
  GtkListBoxRow *row = gtk_list_box_get_selected_row (box);
  gtk_widget_set_sensitive (GTK_WIDGET (self->format_button), row != NULL);
}

static void
on_format_clicked (GtkButton   *button,
                   MainWindow  *self)
{
  GtkListBoxRow *row = gtk_list_box_get_selected_row (self->list_box);
  if (!row)
    return;

  int index = gtk_list_box_row_get_index (row);
  if (index < 0 || (guint) index >= self->devices->len)
    return;

  UsbDevice *dev = g_ptr_array_index (self->devices, index);
  char *size_str = human_size (dev->size);
  FormatDialog *dialog = format_dialog_new (GTK_WINDOW (self), dev, size_str);
  g_free (size_str);

  g_signal_connect_swapped (dialog, "closed",
                            G_CALLBACK (refresh_devices), self);

  adw_dialog_present (ADW_DIALOG (dialog), GTK_WIDGET (self));
}

static void
on_refresh_clicked (GtkButton  *button,
                    MainWindow *self)
{
  refresh_devices (self);
}

static void
main_window_init (MainWindow *self)
{
  gtk_window_set_default_size (GTK_WINDOW (self), 520, 460);
  gtk_window_set_title (GTK_WINDOW (self), "Parch USB Formatter");

  AdwToolbarView *toolbar_view = ADW_TOOLBAR_VIEW (adw_toolbar_view_new ());
  adw_window_set_content (ADW_WINDOW (self), GTK_WIDGET (toolbar_view));

  AdwHeaderBar *header = ADW_HEADER_BAR (adw_header_bar_new ());
  adw_toolbar_view_add_top_bar (toolbar_view, GTK_WIDGET (header));

  GtkButton *refresh_btn = GTK_BUTTON (gtk_button_new_from_icon_name ("view-refresh-symbolic"));
  gtk_widget_set_tooltip_text (GTK_WIDGET (refresh_btn), "Refresh");
  g_signal_connect (refresh_btn, "clicked", G_CALLBACK (on_refresh_clicked), self);
  adw_header_bar_pack_start (header, GTK_WIDGET (refresh_btn));

  GtkBox *content = GTK_BOX (gtk_box_new (GTK_ORIENTATION_VERTICAL, 8));
  gtk_widget_set_margin_start (GTK_WIDGET (content), 12);
  gtk_widget_set_margin_end (GTK_WIDGET (content), 12);
  gtk_widget_set_margin_top (GTK_WIDGET (content), 12);
  gtk_widget_set_margin_bottom (GTK_WIDGET (content), 12);
  adw_toolbar_view_set_content (toolbar_view, GTK_WIDGET (content));

  GtkScrolledWindow *scrolled = GTK_SCROLLED_WINDOW (gtk_scrolled_window_new ());
  gtk_widget_set_vexpand (GTK_WIDGET (scrolled), TRUE);
  gtk_scrolled_window_set_has_frame (scrolled, TRUE);
  gtk_box_append (content, GTK_WIDGET (scrolled));

  self->list_box = GTK_LIST_BOX (gtk_list_box_new ());
  gtk_list_box_set_selection_mode (self->list_box, GTK_SELECTION_SINGLE);
  gtk_scrolled_window_set_child (scrolled, GTK_WIDGET (self->list_box));

  self->status_label = GTK_LABEL (gtk_label_new (""));
  gtk_label_set_xalign (self->status_label, 0.0);
  gtk_widget_set_margin_top (GTK_WIDGET (self->status_label), 4);
  gtk_box_append (content, GTK_WIDGET (self->status_label));

  GtkBox *button_box = GTK_BOX (gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0));
  gtk_widget_set_halign (GTK_WIDGET (button_box), GTK_ALIGN_END);
  gtk_box_append (content, GTK_WIDGET (button_box));

  self->format_button = GTK_BUTTON (gtk_button_new_with_label ("Format…"));
  gtk_widget_add_css_class (GTK_WIDGET (self->format_button), "destructive-action");
  gtk_widget_set_sensitive (GTK_WIDGET (self->format_button), FALSE);
  g_signal_connect (self->format_button, "clicked",
                    G_CALLBACK (on_format_clicked), self);
  gtk_box_append (button_box, GTK_WIDGET (self->format_button));

  g_signal_connect (self->list_box, "selected-rows-changed",
                    G_CALLBACK (on_selection_changed), self);
}

static void
main_window_finalize (GObject *object)
{
  MainWindow *self = MAIN_WINDOW (object);
  if (self->devices)
    g_ptr_array_unref (self->devices);
  G_OBJECT_CLASS (main_window_parent_class)->finalize (object);
}

static void
main_window_constructed (GObject *object)
{
  G_OBJECT_CLASS (main_window_parent_class)->constructed (object);
  MainWindow *self = MAIN_WINDOW (object);
  refresh_devices (self);
}

static void
main_window_class_init (MainWindowClass *klass)
{
  GObjectClass *object_class = G_OBJECT_CLASS (klass);
  object_class->finalize = main_window_finalize;
  object_class->constructed = main_window_constructed;
}

MainWindow *
main_window_new (void)
{
  return g_object_new (MAIN_WINDOW_TYPE, NULL);
}
