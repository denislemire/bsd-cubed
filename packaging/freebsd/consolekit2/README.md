# ConsoleKit2 locality correction

Overlay for sysutils/consolekit2 at the ports revision pinned by the Mutter
experiment. The existing release sets final locality true whenever an is-local
property exists, including a false boolean. CI28 observed IsLocal=true for its
headless session even after omitting the override, so omission cannot establish
non-local registration either. The candidate uses the actual typed boolean.

The native regression explicitly requests false, checks the real IsLocal reply
and VT zero, then verifies child UID/type/class and authenticated bridge control.
This is a change to the GPL ConsoleKit dependency; BSD3's original C remains
BSD-2-Clause. Preserve the complete modified dependency source with its package.
This does not fix the separate TakeDevice inactivity reply or prove VT/devices.

The follow-up revision4 also uses FreeBSD's correct revoke fallback encoding,
fails initial inactive opens when revocation fails, reports device inactivity
and tracks inactive fallback opens. A real VM input regression checks kernel
revocation without reading events. The BSD3 candidate requires revision4.

## Revision 6 and GDM logout

On FreeBSD 15.2-STABLE, GDM started its replacement greeter after logout,
but ConsoleKit logged ENOTTY while waiting for the greeter's VT and again
while trying to activate it. The following boot showed the same wait error
and a revoked device descriptor in console-kit-daemon. These observations
do not establish which process revoked the tty.

The FreeBSD patch retries a failed VT wait or activation on a freshly opened
console after checking that the original descriptor can no longer query
the active VT. Each retry owns its descriptor, so other waiting threads
keep their own references. The session broker continues to run as _bsddd.

The native regression test revokes a private pseudo-terminal and calls the
same ConsoleKit functions used by the daemon. Revision 5 returned ENOTTY
for both calls. Revision 6 completed both on the current VT. This test
leaves the displayed VT in place. Physical logout, password login and a
second logout are the hardware acceptance checks.
