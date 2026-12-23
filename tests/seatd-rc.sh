#!/bin/sh
# SPDX-License-Identifier: BSD-2-Clause
# Exercise the installed template without loading host settings or starting rc.
set -eu
script=$(mktemp)
trap 'rm -f "$script"' EXIT
sed -e '/^\. \/etc\/rc.subr/d' -e 's|%%PREFIX%%|/opt/test|g' \
    -e 's/%%BSDDD_UID%%/929/g' -e 's/%%BSDDD_GID%%/929/g' \
    packaging/freebsd/bsd-cubed/files/bsddd.in >"$script"
load_rc_config() { :; }
warn() { :; }
id() { echo 929; }
stat() { echo "${socket-0:929:770:Socket}"; }
check_pidfile() {
    if [ -n "${expected_svcj-}" ]; then
        [ "${bsddd_svcj-}" = "$expected_svcj" ] || return 1
    fi
    [ "$2" != "${running-}" ] || echo 123
}
run_rc_command() {
    echo "$procname $command_args"
    [ "$1" = status ] || bsddd_prestart
}
config() ( set -- "$1"; . "$script" )
unset bsddd_device_backend bsddd_seatd_vt
case $(config start) in
    "/opt/test/sbin/bsddd "*"-u _bsddd "*) ;;
    *) exit 1 ;;
esac
bsddd_device_backend=seatd
if config start >/dev/null; then exit 1; fi
bsddd_seatd_vt=ttyvb
args=$(config start)
case "$args" in
    "/opt/test/libexec/bsddd-seatd "*"-- /opt/test/libexec/bsd3-seatd-launch --reserve-vt ttyvb --foreground "*) ;;
    *) exit 1 ;;
esac
running=/opt/test/sbin/bsddd
if config start >/dev/null; then exit 1; fi
unset bsddd_svcj svcj_all_enable
expected_svcj=NO
[ "$(config status | cut -d' ' -f1)" = "$running" ]
svcj_all_enable=YES
expected_svcj=YES
[ "$(config status | cut -d' ' -f1)" = "$running" ]
unset svcj_all_enable expected_svcj
unset running
socket=0:44:770:Socket
if config start >/dev/null; then exit 1; fi
unset socket
for bad in ttyv../ ttyvw ttyv00 'ttyvb --flag'; do
    bsddd_seatd_vt=$bad
    if config start >/dev/null; then exit 1; fi
    result=0
    ./bsd3-seatd-launch --reserve-vt "$bad" --check-vt || result=$?
    [ "$result" = 64 ]
done
bsddd_device_backend=unknown
if config start >/dev/null; then exit 1; fi
