// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026 Denis Lemire

import Adw from 'gi://Adw';
import Gio from 'gi://Gio';
import GObject from 'gi://GObject';
import Gtk from 'gi://Gtk';
import WebKit from 'gi://WebKit?version=6.0';
import {Renderer} from 'resource:///org/gnome/NautilusPreviewer/plugin-api-1.js';

export const contentTypes = ['text/markdown', 'text/x-markdown'];

export const Klass = GObject.registerClass({
    Implements: [Renderer],
}, class GMarkdownPreview extends Gtk.Box {
    constructor(file, _info, properties = {}) {
        super(properties);
        const theme = Adw.StyleManager.get_default().dark ? 'dark' : 'light';
        const flags = Gio.SubprocessFlags.STDOUT_PIPE | Gio.SubprocessFlags.STDERR_PIPE;
        const child = Gio.Subprocess.new(
            ['@HELPER@', file.get_uri(), theme], flags);
        const cancel = this.cancellable;
        const id = cancel.connect(() => child.force_exit());
        child.communicate_utf8_async(null, cancel, (process, result) => {
            cancel.disconnect(id);
            if (cancel.is_cancelled())
                return;
            try {
                const [, html, message] = process.communicate_utf8_finish(result);
                if (!process.get_successful())
                    throw new Gio.IOErrorEnum({code: Gio.IOErrorEnum.FAILED,
                        message: message.trim() || 'Markdown preview failed'});
                this.showDocument(html);
            } catch (error) {
                this.markFailed(error);
            }
        });
    }

    showDocument(html) {
        const view = new WebKit.WebView({hexpand: true, vexpand: true});
        view.get_settings().set_enable_javascript(false);
        view.connect('context-menu', () => true);
        view.connect('decide-policy', (_view, decision, type) => {
            if (type === WebKit.PolicyDecisionType.RESPONSE)
                return false;
            if (type === WebKit.PolicyDecisionType.NAVIGATION_ACTION &&
                decision.get_navigation_action().get_request().get_uri() === 'about:blank')
                return false;
            decision.ignore();
            return true;
        });
        this.append(view);
        view.load_html(html, null);
        this.markReady();
    }
});
