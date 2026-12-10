#!/usr/bin/env bash
# tools/3ds/sync_upstream.sh: bring ico-pc's changes into the 3ds branch.
#
# Usage: tools/3ds/sync_upstream.sh [REF]
#
# REF is what to merge, origin/main by default: the main branch of this
# repository, which mirrors ico-pc (update it first with GitHub's "Sync fork"
# button on main, or by pushing ico-pc's main to it).
#
# What it does, on the current branch (3ds):
#   1. merges REF without committing;
#   2. removes the paths in tools/3ds/pruned_paths.txt again, which also
#      settles the conflicts of files ico-pc changed there;
#   3. commits the merge if nothing else is left to resolve, or stops and
#      lists the files that need a hand.
#
# README.md stays this branch's own through .gitattributes (merge=ours);
# the script turns that driver on for this clone.
set -euo pipefail

ref="${1:-origin/main}"
root="$(git rev-parse --show-toplevel)"
cd "$root"

if [ -n "$(git status --porcelain --untracked-files=no)" ]; then
    echo "sync_upstream: commit or stash your changes first" >&2
    exit 1
fi

# the "ours" merge driver .gitattributes names for README.md
git config merge.ours.driver true

if [ "$ref" = "origin/main" ]; then
    git fetch origin main
fi

echo "==> merging $ref"
git merge --no-ff --no-commit "$ref" || true

echo "==> removing the pruned paths again"
while IFS= read -r spec; do
    case "$spec" in '' | '#'*) continue ;; esac
    git rm -r -q -f --ignore-unmatch -- "$spec"
done < tools/3ds/pruned_paths.txt

left="$(git diff --name-only --diff-filter=U)"
if [ -n "$left" ]; then
    echo "sync_upstream: these files still have conflicts; resolve them, then commit:" >&2
    echo "$left" >&2
    exit 1
fi

if git rev-parse -q --verify MERGE_HEAD >/dev/null; then
    git commit -m "chore(sync): merge ico-pc ($(git rev-parse --short "$ref")) into 3ds"
    echo "==> merged; check the 3DS build before pushing"
else
    echo "==> already up to date"
fi
