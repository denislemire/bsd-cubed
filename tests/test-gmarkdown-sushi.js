// SPDX-License-Identifier: BSD-2-Clause
// On a private display, set XDG_DATA_HOME to a directory containing
// sushi/plugins-1/gmarkdown.js and run dbus-run-session -- gjs -m
// tests/test-gmarkdown-sushi.js /path/to/tests/fixtures/gfm.md
import Adw from 'gi://Adw?version=1';
import Gio from 'gi://Gio';
import GLib from 'gi://GLib';
import Gtk from 'gi://Gtk?version=4.0';
import WebKit from 'gi://WebKit?version=6.0';

Adw.init();
const prefix = GLib.getenv('LOCALBASE') || '/usr/local';
for (const type of ['src', 'data']) {
    const path = `${prefix}/share/sushi/org.gnome.NautilusPreviewer.${type}.gresource`;
    Gio.resources_register(Gio.Resource.load(path));
}
const {selectRenderer} = await import(
    'resource:///org/gnome/NautilusPreviewer/js/core/rendererSelector.js');
const file = Gio.File.new_for_path(ARGV[0]);
const info = file.query_info('standard::content-type', Gio.FileQueryInfoFlags.NONE, null);
const Preview = selectRenderer(info.get_content_type());
if (Preview.name !== 'GMarkdownPreview' || selectRenderer('text/plain') === Preview)
    throw new Error('Unexpected Sushi renderer selection');

const widget = new Preview(file, info);
const loop = new GLib.MainLoop(null, false);
const win = new Gtk.Window({child: widget});
let found = false;
widget.connect('failed', (_, error) => {
    printerr(error.message);
    loop.quit();
});
widget.connect('ready', () => {
    const view = widget.get_first_child();
    if (view.get_settings().get_enable_javascript()) {
        loop.quit();
        return;
    }
    view.connect('load-changed', (_, state) => {
        if (state !== WebKit.LoadEvent.FINISHED)
            return;
        const finder = view.get_find_controller();
        finder.connect('found-text', () => {
            found = true;
            loop.quit();
        });
        finder.search('Alerts should render.', 0, 1);
    });
});
GLib.timeout_add_seconds(GLib.PRIORITY_DEFAULT, 15, () => {
    loop.quit();
    return GLib.SOURCE_REMOVE;
});
win.present();
loop.run();
win.destroy();
if (!found)
    throw new Error('Expected the fixture text in a script-disabled preview');
