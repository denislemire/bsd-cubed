/* SPDX-License-Identifier: BSD-2-Clause */
#ifndef BSD3_NATIVE_REGISTRY_H
#define BSD3_NATIVE_REGISTRY_H
#include <sys/types.h>
#include <gio/gio.h>

#if defined(BSD3_NATIVE_TRUSTED) && defined(BSD3_NATIVE_LAB)
#error Choose a single enrollment protocol
#endif
#if defined(BSD3_NATIVE_TRUSTED) || defined(BSD3_NATIVE_LAB)
#define BSD3_NATIVE 1
#endif
#if defined(BSD3_NATIVE_TRUSTED) && !defined(BSD3_NATIVE_TEST)
#define BSD3_NATIVE_BUS G_BUS_TYPE_SYSTEM
#else
#define BSD3_NATIVE_BUS G_BUS_TYPE_SESSION
#endif
#ifdef BSD3_NATIVE_TRUSTED
#define BSD3_LAB_NAME "org.freedesktop.login1"
#define BSD3_LAB_IFACE "org.bsd3.DisplayRegistry"
#else
#define BSD3_LAB_NAME "org.bsd3.NativeLab"
#define BSD3_LAB_IFACE BSD3_LAB_NAME ".Registry"
#endif
#define BSD3_LAB_ROOT "/org/freedesktop/login1"

/* One for a live greeter, zero for vacant, negative errno otherwise. */
int bsd3_native_greeter_at(unsigned vt);
/* Native client lookup. FALSE includes missing or invalid registry data. */
gboolean bsd3_native_active_user(pid_t, uid_t);
gboolean bsd3_native_export(GDBusConnection *, GError **);
/* Caller owns the returned connection and NULL-terminated child environment.
 * Closing the connection unregisters the entire session. */
GDBusConnection *bsd3_lab_register(char ***);
gboolean bsd3_lab_lost(GDBusConnection *);
#endif
