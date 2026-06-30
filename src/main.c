#include <adwaita.h>

#include "main-window.h"

static void
on_activate (GtkApplication *app,
             gpointer        user_data)
{
  MainWindow *window = main_window_new ();
  gtk_window_set_application (GTK_WINDOW (window), app);
  gtk_window_present (GTK_WINDOW (window));
}

int
main (int argc, char *argv[])
{
  AdwApplication *app = adw_application_new (
      "com.parchlinux.usbformatter", G_APPLICATION_DEFAULT_FLAGS);
  g_signal_connect (app, "activate", G_CALLBACK (on_activate), NULL);
  int status = g_application_run (G_APPLICATION (app), argc, argv);
  g_object_unref (app);
  return status;
}
