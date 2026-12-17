/* SPDX-License-Identifier: BSD-2-Clause */
#ifndef BSD3_SEATS_H
#define BSD3_SEATS_H
#include <gio/gio.h>
struct bsd3_seat {
	char *name, *component, *path, *owner;
};
GPtrArray *bsd3_seats_list(GDBusConnection *, GError **);
/* Returns a g_free-owned backend path only for an unambiguous member. */
char *bsd3_switch_path(
    GDBusConnection *, const char *, const char *, const char *, GError **);
GVariant *bsd3_session_seat(GDBusConnection *, const char *, GError **);
GVariant *bsd3_seat_property(
    GDBusConnection *, const char *, const char *, GError **);
#endif
