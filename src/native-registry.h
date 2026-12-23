/* SPDX-License-Identifier: BSD-2-Clause */
#ifndef BSD3_NATIVE_REGISTRY_H
#define BSD3_NATIVE_REGISTRY_H
#include <gio/gio.h>

/* Test namespace only. No system bus activation or public login authority. */
#define BSD3_LAB_NAME "org.bsd3.NativeLab"
#define BSD3_LAB_IFACE BSD3_LAB_NAME ".Registry"
#define BSD3_LAB_ROOT "/org/freedesktop/login1"

gboolean bsd3_native_export(GDBusConnection *, GError **);
/* Caller owns the returned connection and NULL-terminated child environment.
 * Closing the connection unregisters the entire session. */
GDBusConnection *bsd3_lab_register(char ***);
gboolean bsd3_lab_lost(GDBusConnection *);
#endif
