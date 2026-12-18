# FreeBSD wallpaper portal

Based on deskutils/xdg-desktop-portal 1.22.1_2 at FreeBSD ports
`b48a037c1f979041fc83bd5bc661819cd5bc3b98`. The BSD³ revision adds
`files/patch-src_xdp-app-info.c` to the port. Upstream code retains its
license. The unmodified GNOME backend still owns the preview and settings.

For 1.22.2, retry interrupted stat and statfs calls without the glibc
TEMP_FAILURE_RETRY macro. Detect FreeBSD fusefs mounts by their filesystem
name, including subtype suffixes. Keep upstream checks for a live mount
owned by another portal instance.

Nautilus uses libportal to submit native images as open descriptors.
On FreeBSD the frontend could not read the Linux /proc/self/fd link, so
the request failed before the preview. Resolve the vnode with F_KINFO,
check O_PATH access with faccessat and AT_EMPTY_PATH, and retain path
remapping and device/inode verification. Reject write-only descriptors
with a GError so the wallpaper handler can report failure safely.

## Native regression test

On FreeBSD, use an isolated ports build and unpack the resulting package.
From the repository root, run as a regular user with Python 3.12,
PyGObject, D-Bus and the permission store installed.

```sh
python3.12 tests/native-wallpaper-portal.py \
    "$stage/usr/local/libexec/xdg-desktop-portal" image.png image.avif
```

The test creates a private bus and a recording backend. It checks exact
URIs, preview requests and rejection of stale, write-only and unreadable
descriptors. It does not change the user's background. For an integration
test, run the packaged frontend and GNOME backend in a disposable Wayland
session and confirm that Nautilus opens the preview for a local file.
