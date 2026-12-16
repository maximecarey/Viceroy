#!/usr/bin/env bash
set -euo pipefail

# Bump VICEROY_FALLBACK_VERSION in cmake/GitVersion.cmake, promote CHANGELOG.md
# entries under [X.Y.Z], commit both, and create an annotated Git tag.

usage() {
    echo "Usage: $0 <X.Y.Z>" >&2
    echo "Example: $0 0.9.2" >&2
    exit 1
}

if [[ $# -ne 1 ]]; then
    usage
fi

VERSION="$1"
if [[ ! "$VERSION" =~ ^[0-9]+\.[0-9]+\.[0-9]+(-[0-9A-Za-z.]+)?$ ]]; then
    echo "Error: Invalid semantic version '$VERSION' (expected X.Y.Z or X.Y.Z-prerelease)." >&2
    exit 1
fi

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$REPO_ROOT"

if ! git diff --quiet || ! git diff --cached --quiet; then
    echo "Error: Working tree has uncommitted changes. Commit or stash them before running release.sh." >&2
    exit 1
fi

if git rev-parse -q --verify "refs/tags/$VERSION" >/dev/null; then
    echo "Error: Tag '$VERSION' already exists." >&2
    exit 1
fi

TODAY="$(date +%Y-%m-%d)"
BASE_VERSION="${VERSION%%-*}"

python3 - "$REPO_ROOT/cmake/GitVersion.cmake" "$REPO_ROOT/CHANGELOG.md" "$VERSION" "$BASE_VERSION" "$TODAY" <<'PY'
import re
import sys
from pathlib import Path

git_version_path = Path(sys.argv[1])
changelog_path = Path(sys.argv[2])
full_ver = sys.argv[3]
base_ver = sys.argv[4]
today = sys.argv[5]

# 1. Update VICEROY_FALLBACK_VERSION in cmake/GitVersion.cmake (numeric X.Y.Z)
gv_text = git_version_path.read_text(encoding="utf-8")
new_gv_text, count = re.subn(
    r'(set\(VICEROY_FALLBACK_VERSION\s+")[^"]+("\))',
    rf'\g<1>{base_ver}\g<2>',
    gv_text,
    count=1,
)
if count != 1:
    raise SystemExit("Failed to update VICEROY_FALLBACK_VERSION in cmake/GitVersion.cmake")
git_version_path.write_text(new_gv_text, encoding="utf-8")

# 2. Promote [Unreleased] (or stamp [VERSION] - Unreleased) in CHANGELOG.md
if not changelog_path.exists():
    raise SystemExit("CHANGELOG.md does not exist")

cl_text = changelog_path.read_text(encoding="utf-8")
released_header_re = re.compile(rf"^## \[{re.escape(full_ver)}\](?: - .*)?$", re.MULTILINE)
unreleased_re = re.compile(
    r"^## \[Unreleased\]\n(.*?)(?=^## \[|\Z)",
    re.MULTILINE | re.DOTALL,
)

match_rel = released_header_re.search(cl_text)
match_unrel = unreleased_re.search(cl_text)

if match_rel:
    # Already has a [VERSION] section (e.g., "## [0.9.2] - Unreleased"):
    # merge any non-empty [Unreleased] items into it and stamp today's date.
    unrel_body = match_unrel.group(1).strip() if match_unrel else ""
    rel_heading_end = match_rel.end()
    next_sec = re.search(r"^## \[", cl_text[rel_heading_end:], re.MULTILINE)
    rel_body_end = rel_heading_end + next_sec.start() if next_sec else len(cl_text)
    existing_rel_body = cl_text[rel_heading_end:rel_body_end].strip()

    combined_parts = [p for p in (unrel_body, existing_rel_body) if p]
    combined_body = "\n\n".join(combined_parts)
    if combined_body:
        combined_body = "\n\n" + combined_body + "\n\n"
    else:
        combined_body = "\n\n- Release " + full_ver + ".\n\n"

    cl_text = (
        cl_text[:match_rel.start()]
        + f"## [{full_ver}] - {today}"
        + combined_body
        + cl_text[rel_body_end:]
    )
    if match_unrel:
        cl_text = unreleased_re.sub("## [Unreleased]\n\n", cl_text, count=1)
elif match_unrel:
    unrel_body = match_unrel.group(1).strip()
    if not unrel_body:
        raise SystemExit(
            f"CHANGELOG.md has no entries under [Unreleased] or [{full_ver}]. "
            "Add release notes before tagging."
        )
    replacement = f"## [Unreleased]\n\n## [{full_ver}] - {today}\n\n{unrel_body}\n\n"
    cl_text = cl_text[:match_unrel.start()] + replacement + cl_text[match_unrel.end():]
else:
    raise SystemExit("CHANGELOG.md is missing '## [Unreleased]' section.")

changelog_path.write_text(cl_text, encoding="utf-8")
PY

git add cmake/GitVersion.cmake CHANGELOG.md
git commit -m "Release $VERSION"
git tag -a "$VERSION" -m "Release $VERSION"

echo "Committed release prep and created annotated tag '$VERSION'."
echo "Next steps:"
echo "  cmake -B build-release -DCMAKE_BUILD_TYPE=Release && cmake --build build-release --target package_release"
echo "  git push origin HEAD --follow-tags"
