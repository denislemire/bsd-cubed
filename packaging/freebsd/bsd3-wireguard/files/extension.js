// SPDX-License-Identifier: BSD-2-Clause
import Gio from 'gi://Gio';
import GLib from 'gi://GLib';
import GObject from 'gi://GObject';
import {Extension} from 'resource:///org/gnome/shell/extensions/extension.js';
import * as Main from 'resource:///org/gnome/shell/ui/main.js';
import {PopupSwitchMenuItem} from 'resource:///org/gnome/shell/ui/popupMenu.js';
import {QuickMenuToggle, SystemIndicator} from 'resource:///org/gnome/shell/ui/quickSettings.js';
import {target} from './policy.js';

const Indicator = GObject.registerClass(class BSD3WireGuardIndicator extends SystemIndicator {});
const BUS = 'org.freebsd.Airwave1';
const PREF = GLib.build_filenamev([GLib.get_user_config_dir(), 'bsd3-wireguard-auto']);

function homeNetwork() {
    try {
        const [, bytes] = GLib.file_get_contents(GLib.build_filenamev([
            GLib.get_user_config_dir(), 'bsd3-wireguard-home']));
        const name = new TextDecoder('utf-8', {fatal: true}).decode(bytes).replace(/\r?\n$/, '');
        return name.includes('\n') ? null : name;
    } catch {
        return null;
    }
}

function snapshot(cancel) {
    return new Promise(resolve => {
        Gio.DBus.system.call(BUS, '/org/freebsd/Airwave1', BUS, 'Snapshot',
            new GLib.Variant('(b)', [false]), new GLib.VariantType('(s)'),
            Gio.DBusCallFlags.NONE, 3000, cancel, (bus, result) => {
                try {
                    resolve(JSON.parse(bus.call_finish(result).deep_unpack()[0]));
                } catch {
                    resolve(null);
                }
            });
    });
}

function run(argv, cancel) {
    return new Promise((resolve, reject) => {
        const proc = Gio.Subprocess.new(argv, Gio.SubprocessFlags.STDOUT_PIPE |
            Gio.SubprocessFlags.STDERR_SILENCE);
        proc.communicate_utf8_async(null, cancel, (p, result) => {
            try {
                const [, out] = p.communicate_utf8_finish(result);
                resolve(p.get_successful() ? out.trim() : null);
            } catch (e) {
                reject(e);
            }
        });
    });
}

export default class WireGuardExtension extends Extension {
    enable() {
        this._cancel = new Gio.Cancellable();
        this._last = null;
        this._busy = false;
        this._home = homeNetwork();
        this._auto = !!this._home && GLib.file_test(PREF, GLib.FileTest.IS_REGULAR);
        this._indicator = new Indicator();
        this._panel = this._indicator._addIndicator();
        this._panel.icon_name = 'network-vpn-symbolic';
        this._panel.hide();
        const tile = this._tile = new QuickMenuToggle({
            title: 'WireGuard', subtitle: 'Checking…', toggleMode: false,
        });
        tile.iconName = 'network-vpn-symbolic';
        tile.menu.setHeader('network-vpn-symbolic', 'WireGuard', 'System profile · wg0');
        const auto = new PopupSwitchMenuItem('Auto-connect away from home', this._auto);
        auto.setSensitive(!!this._home);
        tile.menu.addMenuItem(auto);
        auto.connect('toggled', (_, active) => {
            try {
                if (active)
                    GLib.file_set_contents(PREF, 'enabled\n');
                else if (GLib.unlink(PREF) !== 0 && GLib.file_test(PREF, GLib.FileTest.EXISTS))
                    throw new Error('Cannot remove preference');
            } catch {
                auto.setToggleState(this._auto);
                tile.subtitle = 'Cannot save preference';
                return;
            }
            this._auto = active;
            this._last = null;
            this._update();
        });
        tile.connect('clicked', () => this._update(tile.checked ? 'down' : 'up'));
        this._indicator.quickSettingsItems.push(tile);
        Main.panel.statusArea.quickSettings.addExternalIndicator(this._indicator);
        this._timer = GLib.timeout_add_seconds(GLib.PRIORITY_DEFAULT, 10, () => {
            this._update();
            return GLib.SOURCE_CONTINUE;
        });
        this._update();
    }

    async _update(manual = null) {
        if (this._busy) {
            if (manual)
                this._queued = manual;
            return;
        }
        this._busy = true;
        const cancel = this._cancel;
        const control = action => run(['@LOCALBASE@/bin/sudo', '-n',
            '@PREFIX@/libexec/bsd3-wg', action], cancel);
        const tile = this._tile;
        try {
            const wifi = this._auto ? await snapshot(cancel) : null;
            if (cancel.is_cancelled()) return;
            const action = manual ?? target(wifi, this._last, this._auto ? this._home : null);
            let up = await run(['/sbin/ifconfig', 'wg0'], cancel) !== null;
            if (cancel.is_cancelled()) return;
            if (action && (action === 'up') !== up) {
                tile.subtitle = up ? 'Disconnecting…' : 'Connecting…';
                if (await control(action) === null)
                    throw new Error('wg0 command failed');
                if (cancel.is_cancelled()) return;
                up = await run(['/sbin/ifconfig', 'wg0'], cancel) !== null;
                if (up !== (action === 'up'))
                    throw new Error('Unexpected wg0 state');
            }
            if (cancel.is_cancelled()) return;
            if (wifi?.state === 'COMPLETED' && wifi.ssid)
                this._last = wifi.ssid;
            else if (wifi)
                this._last = null;
            const status = up ? await control('status') : 'off';
            if (cancel.is_cancelled()) return;
            tile.checked = this._panel.visible = up;
            tile.subtitle = up ? (status === 'connected' ? 'Recent handshake' :
                status === 'waiting' ? 'No recent handshake' : 'Status unavailable')
                : this._auto && !wifi ? 'Wi-Fi unavailable' : 'Off';
        } catch {
            if (!cancel.is_cancelled())
                tile.subtitle = 'Control failed';
        } finally {
            if (!cancel.is_cancelled()) {
                this._busy = false;
                if (this._queued) {
                    const action = this._queued;
                    this._queued = null;
                    this._update(action);
                }
            }
        }
    }

    disable() {
        this._cancel.cancel();
        GLib.Source.remove(this._timer);
        this._tile.destroy();
        this._indicator.destroy();
        this._queued = this._tile = this._indicator = this._panel = null;
    }
}
