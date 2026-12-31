#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."

fail() {
    echo "error: $*" >&2
    exit 1
}

[[ $# == 1 ]] || fail "usage: ./scripts/prepare-release.sh MAJOR.MINOR.PATCH"
version=$1
[[ $version =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || fail "Expected MAJOR.MINOR.PATCH."
tag="v$version"
[[ $(git branch --show-current) == main ]] || fail "Run from main."
[[ -z $(git status --porcelain --untracked-files=no) ]] || fail "Commit or stash tracked edits first."
if git show-ref --verify --quiet "refs/tags/$tag"; then
    fail "$tag already exists locally."
fi

git fetch origin main
[[ $(git rev-parse HEAD) == "$(git rev-parse FETCH_HEAD)" ]] || fail "Sync main with origin/main first."
remote_tag=$(git ls-remote --tags origin "refs/tags/$tag")
[[ -z $remote_tag ]] || fail "$tag already exists on origin."

python3 scripts/release-version.py "$version"
git commit -m "Prepare release $version" -- CMakeLists.txt
git tag -a "$tag" -m "Puke Pitch $version"
git push --atomic origin HEAD:refs/heads/main "refs/tags/$tag"
echo "Pushed $tag. Follow the Release workflow in GitHub Actions."
