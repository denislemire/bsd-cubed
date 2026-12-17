// SPDX-License-Identifier: BSD-2-Clause
import {target} from './policy.js';
const home = 'Workshop';
for (const [ssid, previous, configured, expected] of [
    [home, null, home, 'down'], ['Cafe', home, home, 'up'],
    ['Cafe', 'Cafe', home, null], ['Workshop guest', null, home, 'up'],
    [home, home, home, null], ['', home, home, null], ['Cafe', null, null, null],
]) {
    if (target({state: 'COMPLETED', ssid}, previous, configured) !== expected)
        throw new Error('Unexpected Wi-Fi transition');
}
if (target(null, null, home) || target({state: 'SCANNING', ssid: home}, null, home))
    throw new Error('Incomplete Wi-Fi data triggered an action');
