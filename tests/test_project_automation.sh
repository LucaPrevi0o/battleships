#!/usr/bin/env bash
set -euo pipefail

repo_root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
script="$repo_root/scripts/update-project-status.sh"
temp_dir=$(mktemp -d)
trap 'rm -rf -- "$temp_dir"' EXIT
mkdir -p "$temp_dir/bin"

cat >"$temp_dir/bin/gh" <<'MOCK_GH'
#!/usr/bin/env bash
set -euo pipefail

printf '%s\n' "$*" >>"$GH_TEST_CALLS"
case "$1 $2" in
    "auth status")
        printf 'Logged in to github.com.\n'
        ;;
    "project view")
        printf '{"id":"PROJECT_ID"}\n'
        ;;
    "project field-list")
        printf '%s\n' \
            '{"fields":[{"id":"FIELD_ID","name":"Status","type":"ProjectV2SingleSelectField","options":[{"id":"OPTION_BACKLOG","name":"Backlog"},{"id":"OPTION_READY","name":"Ready"},{"id":"OPTION_PROGRESS","name":"In Progress"},{"id":"OPTION_REVIEW","name":"In review"},{"id":"OPTION_DONE","name":"Done"}]}]}'
        ;;
    "project item-list")
        if [[ -f $GH_TEST_ITEM_FILE ]]; then
            item_url=$(<"$GH_TEST_ITEM_FILE")
            printf '{"items":[{"id":"ITEM_ID","content":{"url":"%s"}}]}\n' "$item_url"
        else
            printf '{"items":[]}\n'
        fi
        ;;
    "project item-add")
        item_url=
        while (($#)); do
            if [[ $1 == --url ]]; then
                item_url=$2
                shift 2
            else
                shift
            fi
        done
        [[ -n $item_url ]] || exit 2
        printf '%s\n' "$item_url" >"$GH_TEST_ITEM_FILE"
        printf '{"id":"ITEM_ID"}\n'
        ;;
    "project item-edit")
        printf '%s\n' "$@" >>"$GH_TEST_EDIT_ARGS"
        ;;
    *)
        printf 'Unexpected gh command: %s\n' "$*" >&2
        exit 2
        ;;
esac
MOCK_GH
chmod +x "$temp_dir/bin/gh"

export PATH="$temp_dir/bin:$PATH"
export GH_TOKEN=test-token
export GH_TEST_CALLS="$temp_dir/calls"
export GH_TEST_EDIT_ARGS="$temp_dir/edit-args"
export GH_TEST_ITEM_FILE="$temp_dir/item-url"
export PROJECT_OWNER=LucaPrevi0o
export PROJECT_NUMBER=5
export PROJECT_STATUS_FIELD=Status
export PROJECT_STATUS_BACKLOG=Backlog
export PROJECT_STATUS_READY=Ready
export PROJECT_STATUS_IN_PROGRESS='In Progress'
export PROJECT_STATUS_IN_REVIEW='In review'
export PROJECT_STATUS_DONE=Done
export GITHUB_REPOSITORY=LucaPrevi0o/battleships
export GITHUB_EVENT_PATH="$temp_dir/event.json"

run_event() {
    local event_name=$1
    local payload=$2
    printf '%s\n' "$payload" >"$GITHUB_EVENT_PATH"
    GITHUB_EVENT_NAME=$event_name "$script" >/dev/null
}

assert_option() {
    if ! grep -Fxq -- "$1" "$GH_TEST_EDIT_ARGS"; then
        printf 'Expected status option ID %s.\n' "$1" >&2
        exit 1
    fi
}

run_event issues \
    '{"action":"opened","issue":{"html_url":"https://github.com/LucaPrevi0o/battleships/issues/17"}}'
assert_option OPTION_BACKLOG
[[ $(grep -c '^project item-add ' "$GH_TEST_CALLS") == 1 ]]
grep -Fxq -- "ITEM_ID" "$GH_TEST_EDIT_ARGS"

run_event issues \
    '{"action":"opened","issue":{"html_url":"https://github.com/LucaPrevi0o/battleships/issues/17"}}'
[[ $(grep -c '^project item-add ' "$GH_TEST_CALLS") == 1 ]]

run_event issues \
    '{"action":"labeled","label":{"name":"status:ready"},"issue":{"html_url":"https://github.com/LucaPrevi0o/battleships/issues/17"}}'
assert_option OPTION_READY

run_event issues \
    '{"action":"assigned","issue":{"html_url":"https://github.com/LucaPrevi0o/battleships/issues/17"}}'
assert_option OPTION_PROGRESS

run_event issues \
    '{"action":"unlabeled","label":{"name":"status:ready"},"issue":{"html_url":"https://github.com/LucaPrevi0o/battleships/issues/17","assignees":[]}}'
assert_option OPTION_BACKLOG

run_event pull_request_target \
    '{"action":"ready_for_review","pull_request":{"html_url":"https://github.com/LucaPrevi0o/battleships/pull/23","draft":false}}'
assert_option OPTION_REVIEW

run_event pull_request_target \
    '{"action":"opened","pull_request":{"html_url":"https://github.com/LucaPrevi0o/battleships/pull/23","draft":true}}'
assert_option OPTION_PROGRESS

run_event pull_request_target \
    '{"action":"closed","pull_request":{"html_url":"https://github.com/LucaPrevi0o/battleships/pull/23","draft":false}}'
assert_option OPTION_DONE

printf '%s\n' '{"action":"labeled","label":{"name":"bug"},"issue":{"html_url":"https://github.com/LucaPrevi0o/battleships/issues/17"}}' \
    >"$GITHUB_EVENT_PATH"
: >"$GH_TEST_CALLS"
GITHUB_EVENT_NAME=issues "$script" >/dev/null
[[ ! -s $GH_TEST_CALLS ]]

GITHUB_EVENT_NAME=workflow_dispatch "$script" >/dev/null
GITHUB_EVENT_NAME=push "$script" >/dev/null

printf 'Project automation tests passed.\n'
