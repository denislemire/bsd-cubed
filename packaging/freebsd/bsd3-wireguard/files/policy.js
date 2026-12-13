// SPDX-License-Identifier: BSD-2-Clause
export function target(wifi, previous, home) {
    if (!home || wifi?.state !== 'COMPLETED' || !wifi.ssid || wifi.ssid === previous)
        return null;
    return wifi.ssid === home ? 'down' : 'up';
}
