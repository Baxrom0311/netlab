#!/bin/sh
# Install this repository's git hooks into .git/hooks, where git actually looks for them.
#
# Hooks live in the git COMMON directory, so one install covers the main checkout and every
# worktree, including the ones agents work in. They are not version-controlled by git itself,
# which is why the sources live here and this script exists: a fresh clone has none of them.
#
# Run from anywhere in the checkout:  sh sim/tools/hooks/install.sh
set -e
dir="$(git rev-parse --git-common-dir)"
case "$dir" in /*) ;; *) dir="$(git rev-parse --show-toplevel)/$dir" ;; esac
src="$(git rev-parse --show-toplevel)/sim/tools/hooks"
for h in pre-commit; do
    [ -f "$src/$h" ] || continue
    if [ -f "$dir/hooks/$h" ] && ! cmp -s "$src/$h" "$dir/hooks/$h"; then
        echo "install.sh: $dir/hooks/$h differs from the version here; saving it as $h.bak" >&2
        cp "$dir/hooks/$h" "$dir/hooks/$h.bak"
    fi
    cp "$src/$h" "$dir/hooks/$h"
    chmod +x "$dir/hooks/$h"
    echo "installed $h -> $dir/hooks/$h"
done
