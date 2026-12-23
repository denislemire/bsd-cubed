/* SPDX-License-Identifier: BSD-2-Clause */
#ifndef BSD3_SEATD_H
#define BSD3_SEATD_H
#include <gio/gio.h>

struct seatd_session;
/* The controller owns the session and outlives its callbacks. authorize
 * returns the active local VT or zero. lost must destroy the controller. */
struct seatd_session *seatd_start(GDBusConnection *, const char *, const char *,
    guint (*authorize)(void *), void (*lost)(void *), void *, GError **);
void seatd_stop(struct seatd_session *);
/* FALSE means the caller must tear down the controller after replying. */
gboolean seatd_device(struct seatd_session *, const char *, GVariant *,
    GDBusMethodInvocation *);
gboolean seatd_switch(struct seatd_session *, guint);
gboolean seatd_has_input(struct seatd_session *);
gboolean seatd_enabled(struct seatd_session *);

/* FreeBSD boundary. Path is newly allocated. */
guint seatd_current_vt(void);
char *seatd_path(guint, guint);
gboolean seatd_matches(int, guint, guint);
#endif
