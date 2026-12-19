#!/usr/bin/env bash
set -euo pipefail

if (($# > 0)); then
    printf 'Usage: GH_REPO=owner/repo %s\n' "$0" >&2
    exit 2
fi

if ! command -v gh >/dev/null 2>&1; then
    printf 'gh is required to synchronize repository labels\n' >&2
    exit 1
fi

repo=${GH_REPO:-}
if [[ -z $repo ]]; then
    repo=$(gh repo view --json nameWithOwner --jq .nameWithOwner)
fi

while IFS='|' read -r name color description; do
    gh label create "$name" \
        --repo "$repo" \
        --color "$color" \
        --description "$description" \
        --force
done <<'LABELS'
bug|d73a4a|Something is not working as expected.
enhancement|a2eeef|A proposed feature or improvement.
documentation|0075ca|Documentation changes or corrections.
priority:high|b60205|High-priority work.
priority:medium|fbca04|Normal-priority work.
priority:low|0e8a16|Low-priority work.
status:triage|d4c5f9|Needs review and prioritization.
status:ready|0e8a16|Requirements are clear and work is ready to start.
status:in-progress|1d76db|Work is actively in progress.
status:blocked|b60205|Blocked by another issue or decision.
status:done|0e8a16|Completed work.
LABELS
