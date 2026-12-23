/* SPDX-License-Identifier: BSD-2-Clause */
#ifndef BSD3_NATIVE_POWER_H
#define BSD3_NATIVE_POWER_H

/* Private SOCK_SEQPACKET channel inherited from the rc launcher. Each
 * request and reply is one byte. Initial reply is the capability mask.
 * Sleep replies 0 (failed) and 1 (confirmed) both keep the channel open.
 * Other replies, EOF and framing errors invalidate the channel. */
#define BSD3_POWER_FD 4
#define BSD3_OFF 1
#define BSD3_REBOOT 2
#define BSD3_SLEEP 4

#ifdef BSD3_POWER_LAUNCH
#include <stdbool.h>
void bsd3_power_serve(int, unsigned char, bool (*)(unsigned char));
void bsd3_power_broker(int, int);
#else
#include <gio/gio.h>
/* Registry and transaction state are confined to the daemon main context.
 * Caller owns the returned session id. NULL means denied. */
char *native_power_session(const char *, gboolean *);
/* Begin or continue the handoff. FALSE means wait for input release.
 * Always end the handoff on completion or cancellation. */
gboolean native_sleep_prepare(const char *);
void native_sleep_end(const char *);
gboolean native_power_start(GDBusConnection *);
void native_power_stop(void);
void native_power_call(GDBusMethodInvocation *);
void native_power_forget(const char *, const char *);
#endif
#endif
