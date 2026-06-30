project('parch-usb-formatter', 'c',
  version: '1.0.0',
  meson_version: '>= 0.58.0',
  default_options: [
    'warning_level=2',
    'c_std=c11',
  ]
)

glib_dep = dependency('glib-2.0', version: '>= 2.68')
gio_dep = dependency('gio-2.0', version: '>= 2.68')
gio_unix_dep = dependency('gio-unix-2.0', version: '>= 2.68')
gtk_dep = dependency('gtk4', version: '>= 4.6')
adw_dep = dependency('libadwaita-1', version: '>= 1.2')

deps = [glib_dep, gio_dep, gio_unix_dep, gtk_dep, adw_dep]

sources = files(
  'src/main.c',
  'src/main-window.c',
  'src/format-dialog.c',
  'src/udisks2-client.c',
)

application_id = 'com.parchlinux.usbformatter'

executable('parch-usb-formatter',
  sources,
  dependencies: deps,
  install: true,
)

install_data(
  'data/com.parchlinux.usbformatter.desktop',
  install_dir: get_option('datadir') / 'applications',
)

install_data(
  'data/com.parchlinux.usbformatter.svg',
  install_dir: get_option('datadir') / 'icons' / 'hicolor' / 'scalable' / 'apps',
)
