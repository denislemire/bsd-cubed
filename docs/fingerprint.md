# Optional fingerprint login

The separate bsd3-gdm-fingerprint package installs a PAM sample and requires
fprintd, GDM 51.2_2 and GNOME Shell 51.2_1 or newer. Use an isolated boot
environment with a working password and recovery console. Enroll a supported
reader with fprintd-enroll and verify it with fprintd-verify. Review local
PAM overrides before enabling the package. Restart the greeter by rebooting
the trial environment after saving work.

GDM accepts a named user on local seat0 only, outside program sessions.
The fingerprint conversation requires pam_fprintd. A failure ends that
conversation. Password login uses its existing service. A fingerprint
cannot supply the keyring password. Console and SSH policy are unchanged.
Where Turnstile is enabled manually, mirror the password session hook in
the fingerprint service. Remove the optional package to revert and review
any locally modified PAM service that pkg preserved.

The hardware trial on FreeBSD 16 amd64 used a custom native worker and
greeter overlay. Unlock worked before fresh login did. Reader discovery
initially skipped account selection, so the greeter now waits for a named
user before resetting. The release packages need independent hardware
tests of login, unlock, absent readers, mismatches, timeouts, disconnects,
password fallback, logout and VT return. Do not replace a custom native
worker or stack a greeter overlay on this package without reviewing it.
