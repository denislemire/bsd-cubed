#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-2-Clause
"""Generate the repository catalog and static package pages from reviewed entries."""
import argparse
import datetime
from html import escape
import json
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]
GIT = 'https://github.com/denislemire/bsd-cubed'
GROUPS = {
    'desktop': ('Desktop', 'The desktop metapackage, its direct dependencies and GDM for both releases on amd64 and aarch64.'),
    'signed': ('Available', 'In all four signed snapshots. Install separately or as a dependency.'),
    'preview': ('Earlier preview', 'In the December 4 FreeBSD 15 preview.'),
    'addon': ('Add-on', 'Separate signed repository. See the package history for supported FreeBSD versions.'),
    'collection': ('Collection', 'Installed and checked for version on FreeBSD 16. Outside the signed desktop snapshot.'),
    'pending': ('Pending', 'Build target only. No public package verified.'),
    'optional': ('Optional', 'Separate from the desktop metapackage. Check the package history for availability.'),
}


def plan_entry(package):
    history = package['history']
    return next((e for e in history if e['group'] != 'pending'), history[0])


def build_entry(package):
    # A pending recipe may be in the build plan before signed promotion.
    candidate = package['history'][0]
    return candidate if candidate.get('build') else plan_entry(package)


def generate(data, web=None):
    packages = data['packages']
    ports = data['ports']
    snapshots = data['snapshots']
    plans = ' · '.join(f'<a href="{GIT}/blob/{rev}/packaging/freebsd/gnome51/laptop.ports">FreeBSD {major}</a>'
                       for major, rev in data['sources'].items())
    if web:
        shell = (web / 'changelog/index.html').read_text()
        head = shell.split('<main')[0].replace(' aria-current="page"', '').replace(
            'href="/packages/"', 'href="/packages/" aria-current="page"')
        head = re.sub('<meta name="description".*', '', head)
        footer = '<footer' + shell.split('<footer', 1)[1]

        def page(title, body, script=''):
            return (re.sub('<title>.*</title>', f'<title>{escape(title)} · BSD³</title>', head)
                    + '<main id="main" class="wrap document">\n' + body
                    + '\n</main>\n' + script + footer)

    md = ['# GNOME 51 package catalog', '',
          f'Compared on {data["as_of"]} with [FreeBSD ports](https://github.com/freebsd/freebsd-ports/tree/{ports}). '
          'A dash means there was no Makefile at the same origin. Versions include revisions and epochs.',
          '', ' · '.join(f'[FreeBSD {major} build plan]({GIT}/blob/{rev}/packaging/freebsd/gnome51/laptop.ports)'
                         for major, rev in data['sources'].items()), '',
          *[f'- **{title}** — {note}' for title, note in GROUPS.values()], '',
          '| Package history | BSD³ | Ports | Set | Purpose |', '|---|---|---|---|---|']
    rows = []
    for name, package in sorted(packages.items()):
        if not re.fullmatch('[a-zA-Z0-9_+.-]+', name) or name.startswith('.'):
            raise ValueError(name)
        origin = escape(package['origin'])
        description = escape(package['description'])
        history = package['history']
        # Compare the pinned build with ports while a successor awaits release.
        latest = plan_entry(package)
        version = escape(latest['version'])
        stock = escape(package['stock'] or '—')
        group = latest['group']
        label, availability = GROUPS[group]
        if group == 'addon':
            availability = escape(latest['availability'])
        link = f'/packages/{name}/'
        change = 'new' if stock == '—' else 'same' if stock == version else 'changed'
        md.append(f'| [{name}](https://bsd3.sh{link}) | {version} | {stock} | {label} | {description} |')
        rows.append(f'<tr data-set="{group}" data-change="{change}"><th scope="row"><a href="{link}">{name}</a>'
                    f'<small>{description}</small></th><td>{version}</td><td>{stock}</td><td>{label}</td></tr>')
        entries = []
        previous = datetime.date.max
        for event in history:
            date = datetime.date.fromisoformat(event['date'])
            if date > previous or not event['note'].strip() or not event['version'].strip():
                raise ValueError(f'Invalid changelog for {name}')
            previous = date
            section = {'preview': 'gnome51', 'addon': 'gnome-disks', 'pending': 'junction'}.get(event['group'])
            section = event.get('section', section)
            details = f'<a href="/changelog/#{section}">Release notes</a>' if section else ''
            entries.append(f'<section><p class="eyebrow">{date} · {GROUPS[event["group"]][0]}</p>'
                           f'<h2>{escape(event["version"])}</h2><p>{escape(event["note"])}</p>{details}</section>')
        recipe = escape(package['recipe'])
        if group == 'optional' and 'builder_revision' in package:
            rev = package['builder_revision']
            if not re.fullmatch('[0-9a-f]{40}', rev):
                raise ValueError(f'Expected a builder revision for {name}')
            source = f'Separate build · <code>{origin}</code> · private builder revision <code>{rev}</code>'
        elif group == 'optional' or package.get('standalone'):
            if package['recipe'] != name:
                raise ValueError(f'Unexpected standalone recipe for {name}')
            makefile = ROOT / 'packaging/freebsd' / name / 'Makefile'
            fields = dict(re.findall(r'^(\w+)=\s*([^\s]+)', makefile.read_text(), re.M))
            local_version = fields['DISTVERSION']
            if 'PORTREVISION' in fields:
                local_version += '_' + fields['PORTREVISION']
            if fields['PORTNAME'] != name or local_version != history[0]['version']:
                raise ValueError(f'Update the package history for {name}')
            source = f'<span id="recipe">Port recipe · <code>packaging/freebsd/{name}</code></span>'
            if package.get('standalone'):
                source += f' · <a href="{GIT}/tree/{escape(package["ref"])}/packaging/freebsd/{recipe}">Source</a>'
            elif 'GH_TAGNAME' in fields:
                pin = fields['GH_TAGNAME']
                if not re.fullmatch('[a-f0-9]{40}', pin):
                    raise ValueError(f'Expected a source commit for {name}')
                source += (f' · <a href="https://github.com/{escape(fields["GH_ACCOUNT"])}/{name}/tree/{pin}">'
                           f'Upstream source {pin[:9]}</a>')
            else:
                source += ' · Bundled with the port. No separate download.'
            source += f' · <a href="/handbook/#{package["guide"]}">Setup</a>'
        else:
            source = ' · '.join(f'<a href="{GIT}/tree/{rev}/packaging/freebsd/{recipe}">FreeBSD {major} recipe</a>'
                                for major, rev in data['sources'].items())
        compare = (f'<a href="https://github.com/freebsd/freebsd-ports/tree/{ports}/{origin}">{stock}</a>'
                   if package['stock'] else 'No matching origin')
        body = f'''<header class="page-heading"><a href="/packages/">← All packages</a>
<h1>{name}</h1><p class="lead">{description}</p></header>
<div class="prose changes"><p>{availability}</p>
<p><code>{origin}</code> · FreeBSD ports — {compare} ({data["as_of"]})</p>
<p>{source}</p><h2>Changelog</h2>
{''.join(entries)}</div>'''
        if web:
            yield web / 'packages' / name / 'index.html', page(name, body)
    choices = ''.join(f'<option value="{key}">{info[0]}</option>' for key, info in GROUPS.items())
    intro = ''.join(f'<li><strong>{title}</strong> — {note}</li>' for title, note in GROUPS.values())
    body = f'''<header class="page-heading"><p class="eyebrow">GNOME 51 · amd64 and aarch64</p>
<h1>Packages</h1><p class="lead">Compare BSD³ with FreeBSD ports. Select a package for its changelog and source.</p></header>
<div class="prose"><p>Build plans for {plans}. See <a href="/releases/">signed releases</a> for installation.</p>
<details><summary>Package sets and version sources</summary><ul>{intro}</ul>
<p>Compared with <a href="https://github.com/freebsd/freebsd-ports/tree/{ports}">ports on {data["as_of"]}</a>.
A dash means no port at that origin. Matching versions can carry different patches.
<a href="https://pkg.bsd3.sh/FreeBSD:15:amd64/gnome51/snapshots/{snapshots["15"]}/SHA256SUMS">FreeBSD 15 amd64 checksums</a> ·
<a href="https://pkg.bsd3.sh/FreeBSD:16:amd64/gnome51/snapshots/{snapshots["16"]}/SHA256SUMS">FreeBSD 16 amd64 checksums</a> ·
<a href="https://pkg.bsd3.sh/FreeBSD:15:aarch64/gnome51/snapshots/{data["arm_snapshots"]["15"]}/SHA256SUMS">FreeBSD 15 ARM checksums</a> ·
<a href="https://pkg.bsd3.sh/FreeBSD:16:aarch64/gnome51/snapshots/{data["arm_snapshots"]["16"]}/SHA256SUMS">FreeBSD 16 ARM checksums</a></p></details></div>
<div class="filters" hidden><label>Find <input type="search" placeholder="Name or purpose"></label>
<label>Set <select id="set"><option value="">All packages</option>{choices}</select></label>
<label>Compare <select id="change"><option value="">All versions</option><option value="different">All differences</option>
<option value="changed">Different version</option><option value="new">No stock origin</option><option value="same">Same version</option></select></label>
<output aria-live="polite"></output></div>
<div class="catalog" tabindex="0" role="region" aria-label="Package comparison">
<table><thead><tr><th>Package &amp; changelog</th><th>BSD³</th><th>FreeBSD ports</th><th>Set</th></tr></thead>
<tbody>
{chr(10).join(rows)}
</tbody></table></div>'''
    if web:
        yield web / 'packages/index.html', page('Packages', body, '<script type="module" src="/assets/packages.mjs"></script>\n')
    yield ROOT / 'docs/PACKAGES.md', '\n'.join(md) + '\n'


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--check', action='store_true')
    parser.add_argument('--plan', type=Path, action='append', default=[])
    parser.add_argument('--website', type=Path, help='also generate or check HTML in this website checkout')
    args = parser.parse_args()
    web = args.website / 'public' if args.website else None
    data = json.loads((ROOT / 'docs/packages.json').read_text())
    for manifest in args.plan:
        actual = [line.split('|')[:4] for line in manifest.read_text().splitlines()]
        expected = [[name, build_entry(p)['version'], p['origin'], p['recipe']]
                    for name, p in data['packages'].items() if plan_entry(p)['group'] != 'optional'
                    and not p.get('standalone')]
        if sorted(actual) != sorted(expected):
            sys.exit(f'Catalog differs from {manifest}')
    outputs = dict(generate(data, web))
    stale = set((web / 'packages').glob('*/index.html')) - outputs.keys() if web else set()
    for path, content in outputs.items():
        if args.check:
            if not path.exists() or path.read_text() != content:
                stale.add(path)
        else:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(content)
    if stale:
        sys.exit('Stale package pages: ' + ', '.join(str(p) for p in stale))


if __name__ == '__main__':
    main()
