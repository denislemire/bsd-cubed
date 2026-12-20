#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-2-Clause
"""Run the patched GDM 51 readiness and VT paths with a private GLib loop."""
import argparse
from pathlib import Path
import subprocess
import tempfile

parser = argparse.ArgumentParser()
parser.add_argument("source", type=Path)
parser.add_argument("--expect-old-failure", action="store_true")
parser.add_argument("--probe-host", action="store_true",
                    help="also report real GPU probe results without launching GDM")
args = parser.parse_args()
source = args.source.read_text()


def block(start, end):
    first = source.index(start)
    return source[first:source.index(end, first)]


# Retain the upstream license in the temporary translation unit. Simulate an
# empty udev enumeration and stop immediately before actual display creation.
notice = source[:source.index("#include")]
probe = block("static gboolean\nhas_drm_card" if "has_drm_card (" in source
              else "static gboolean\nudev_is_settled",
              "\n#endif\n\nstatic gboolean\non_seat0_graphics_check_timeout")
probe = probe.replace('"/dev/dri"', '(host ? "/dev/dri" : "dri")')
timeout = block("static gboolean\non_seat0_graphics_check_timeout", "static GdmDisplay *\nget_display_for_seat")
gate = block("#ifdef HAVE_UDEV\n        if (!udev_is_settled", "        session_types = gdm_local_display_factory_get_session_types")
vt = block("        if (factory->active_vt != login_window_vt)", "        /* if user jumped back to initial vt")
fixture = notice + r'''
#include <gio/gio.h>
#include <gudev/gudev.h>
#include <sys/stat.h>
#include <unistd.h>
#include <string.h>
#define HAVE_UDEV 1
#define SEAT0_GRAPHICS_CHECK_TIMEOUT 10
#define WAIT_TO_FINISH_TIMEOUT 10
typedef struct {
    gboolean seat0_has_platform_graphics, seat0_has_boot_up_graphics;
    gboolean seat0_graphics_check_timed_out;
    guint seat0_graphics_check_timeout_id, wait_to_finish_timeout_id, active_vt;
    GUdevClient *gudev_client;
    gulong uevent_handler_id;
} GdmLocalDisplayFactory;
static gboolean host;
#define g_udev_enumerator_execute(e) (host ? g_udev_enumerator_execute(e) : NULL)
static int capability = 1, starts, errors, unsupported;
static void ensure_display_for_seat(GdmLocalDisplayFactory *, const char *);
#define bsd3_seat_can_graphical(seat) (capability)
#define g_signal_emit(...) (++unsupported)
#undef g_critical
#define g_critical(...) (++errors)
''' + probe + timeout + r'''
static void ensure_display_for_seat(GdmLocalDisplayFactory *factory, const char *seat_id)
{
        gboolean is_seat0 = !strcmp(seat_id, "seat0");
        int ret;
''' + gate + r'''
        starts++;
}
typedef int GdmDisplay;
#define gdm_display_store_find(...) target
#define g_object_get(display,key,out,end) (*(out) = *(display))
static gboolean on_finish_waiting_for_seat0_displays_timeout(gpointer data)
{
        (void)data;
        return G_SOURCE_REMOVE;
}
static void switch_vt(GdmLocalDisplayFactory *factory, GdmDisplay *target)
{
        guint login_window_vt = 0;
        factory->active_vt = 1;
''' + vt + r'''
}
int main(void)
{
        GdmLocalDisplayFactory f = {0};
        int registered = 1, preparing = 0;
        g_autoptr(GUdevClient) client = g_udev_client_new(NULL);
        f.gudev_client = client;
        if (PROBE_HOST) {
                host = TRUE;
                g_print("Host graphics ready immediately: %s\n",
                        udev_is_settled(&f) ? "yes" : "no");
                host = FALSE;
                f = (GdmLocalDisplayFactory){.gudev_client = client};
        }
        ensure_display_for_seat(&f, "seat0");
        guint timer = f.seat0_graphics_check_timeout_id;
        g_assert_cmpuint(timer, !=, 0);
        switch_vt(&f, NULL);
        if (EXPECT_OLD) {
                g_assert_cmpuint(f.seat0_graphics_check_timeout_id, ==, 0);
                g_assert_cmpint(symlink("/dev/null", "dri/card12"), ==, 0);
                ensure_display_for_seat(&f, "seat0");
                g_assert_cmpint(starts, ==, 0);
                g_assert_cmpuint(f.seat0_graphics_check_timeout_id, !=, 0);
                return 0;
        }
        g_assert_cmpuint(f.seat0_graphics_check_timeout_id, ==, timer);
        switch_vt(&f, &preparing);
        g_assert_cmpuint(f.seat0_graphics_check_timeout_id, ==, timer);
        switch_vt(&f, &registered);
        g_assert_cmpuint(f.seat0_graphics_check_timeout_id, ==, 0);
        g_clear_handle_id(&f.wait_to_finish_timeout_id, g_source_remove);

        ensure_display_for_seat(&f, "seat0");
        switch_vt(&f, NULL);
        GSource *pending = g_main_context_find_source_by_id(NULL, f.seat0_graphics_check_timeout_id);
        g_assert_nonnull(pending);
        g_source_set_ready_time(pending, 0);
        g_test_expect_message(NULL, G_LOG_LEVEL_WARNING, "*primary GPU*");
        g_assert_true(g_main_context_iteration(NULL, FALSE));
        g_test_assert_expected_messages();
        g_assert_cmpint(starts, ==, 1);
        g_assert_cmpuint(f.seat0_graphics_check_timeout_id, ==, 0);

        f = (GdmLocalDisplayFactory){.gudev_client = client};
        ensure_display_for_seat(&f, "seat0");
        g_assert_cmpuint(f.seat0_graphics_check_timeout_id, !=, 0);
        g_assert_cmpint(symlink("/dev/null", "dri/card12"), ==, 0);
        capability = 0;
        ensure_display_for_seat(&f, "seat0");
        g_assert_cmpuint(f.seat0_graphics_check_timeout_id, ==, 0);
        g_assert_cmpint(unsupported, ==, 1);
        capability = -1;
        ensure_display_for_seat(&f, "seat0");
        g_assert_cmpint(errors, ==, 1);
        g_assert_cmpint(starts, ==, 1);
        capability = 1;
        ensure_display_for_seat(&f, "seat0");
        g_assert_cmpint(starts, ==, 2);
        g_assert_cmpuint(f.seat0_graphics_check_timeout_id, ==, 0);
        return 0;
}
'''
with tempfile.TemporaryDirectory(prefix="gdm51-graphics-") as directory:
    root = Path(directory)
    dri = root / "dri"
    dri.mkdir()
    (dri / "card0").touch()
    (dri / "card1").symlink_to("missing")
    for name in ("renderD128", "card", "card0-HDMI-A-1", "card-1"):
        (dri / name).symlink_to("/dev/null")
    (root / "fixture.c").write_text(fixture)
    flags = subprocess.check_output(
        ["pkg-config", "--cflags", "--libs", "gio-2.0", "gudev-1.0"], text=True).split()
    subprocess.run(["cc", "-std=c11", "-Wall", "-Wextra", "-Werror",
                    f"-DPROBE_HOST={int(args.probe_host)}",
                    f"-DEXPECT_OLD={int(args.expect_old_failure)}",
                    "fixture.c", "-o", "fixture", *flags], cwd=root, check=True)
    subprocess.run(["./fixture"], cwd=root, check=True)
print("PASS: reproduced lost retry and GPU delay" if args.expect_old_failure else
      "PASS: DRM readiness, seat capability, VT cancellation and fallback dispatch")
