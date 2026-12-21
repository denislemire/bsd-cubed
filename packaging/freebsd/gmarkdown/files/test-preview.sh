# SPDX-License-Identifier: BSD-2-Clause
set -eu
html=$("$1" "file://$2/tests/fixtures/gfm.md" dark)
for tag in 'data-theme="dark"' '<table>' 'class="markdown-body"' "default-src 'none'"; do
    printf '%s' "$html" | grep -Fq "$tag"
done
if "$1" "file://$2/nonexistent.md" light; then exit 1; fi
