# Contributing

## Getting Started

Fork the repository, create a feature branch, and open a pull request. Keep changes focused and rebase onto the latest main branch before submitting.

## Code Style

Follow the existing C code conventions: GLib/GObject idioms, 2-space indentation, and the project's meson build system. Avoid adding comments unless necessary to explain non-obvious logic.

## Commit Messages

Write concise commit messages in the imperative mood. Reference the application ID `com.parchlinux.usbformatter` in commits that change metadata.

## Testing

Build with `meson setup build && ninja -C build` and run the binary against a test USB device (ideally in a VM or with a disposable flash drive). Verify that the format completes without errors and that the device is usable afterwards.
