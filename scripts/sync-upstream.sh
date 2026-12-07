#!/usr/bin/env bash
# Bring the official Synfig changes into a branch and open a pull request.
#
# Usage: scripts/sync-upstream.sh [upstream-branch]   (default: master)
# Needs: git and the GitHub CLI (gh), with a clean working tree.
#
# Merge the resulting PR with a merge commit. Squashing or rebasing it would
# drop the link to upstream history and every later sync would conflict again.
set -euo pipefail

UPSTREAM_URL=https://github.com/synfig/synfig.git
upstream_branch=${1:-master}

cd "$(git rev-parse --show-toplevel)"

if [ -n "$(git status --porcelain --untracked-files=no)" ]; then
	echo "Working tree has uncommitted changes; commit or stash them first." >&2
	exit 1
fi

if ! git remote get-url upstream >/dev/null 2>&1; then
	git remote add upstream "$UPSTREAM_URL"
	git config remote.upstream.tagOpt --no-tags
	git remote set-url --push upstream DISABLED
fi

git fetch origin main
git fetch upstream "$upstream_branch"

count=$(git rev-list --count "origin/main..upstream/$upstream_branch")
if [ "$count" -eq 0 ]; then
	echo "Already up to date with upstream/$upstream_branch."
	exit 0
fi

head=$(git rev-parse --short "upstream/$upstream_branch")
branch="sync-upstream-$(date +%Y%m%d)-$head"
git switch -c "$branch" origin/main

if ! git merge --no-ff -m "Merge synfig/synfig $upstream_branch ($head)" "upstream/$upstream_branch"; then
	cat >&2 <<MSG

Merge conflicts. Resolve them, then run:
  git commit
  git push -u origin $branch
  gh pr create --base main --title "Sync with synfig/synfig ($head)"
Or give up with: git merge --abort && git switch main && git branch -D $branch
MSG
	exit 1
fi

git push -u origin "$branch"

body="Brings $count commits from synfig/synfig \`$upstream_branch\` (up to $head).

**Merge with a merge commit, not squash or rebase.**"

# --repo keeps gh from targeting the upstream repository.
repo=$(git remote get-url origin | sed -E 's#^.*github\.com[:/]##; s#\.git$##')
gh pr create --repo "$repo" --base main --head "$branch" \
	--title "Sync with synfig/synfig ($head)" --body "$body"
