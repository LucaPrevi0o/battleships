#!/usr/bin/env bash
set -euo pipefail

fail() {
    printf 'Error: %s\n' "$1" >&2
    exit 1
}

normalize_item_list() {
    jq -ce '
        if type == "array" then .
        elif (.items | type) == "array" then .items
        else error("no item array found")
        end
    '
}

require_value() {
    local name=$1
    [[ -n ${!name:-} ]] || fail "Repository Actions variable $name is not configured."
}

require_value PROJECT_OWNER
require_value PROJECT_NUMBER
require_value PROJECT_STATUS_FIELD
require_value PROJECT_STATUS_BACKLOG
require_value PROJECT_STATUS_READY
require_value PROJECT_STATUS_IN_PROGRESS
require_value PROJECT_STATUS_IN_REVIEW
require_value PROJECT_STATUS_DONE
[[ -n ${GH_TOKEN:-} ]] || fail "Configure the PROJECT_TOKEN Actions secret with Project read/write access."

if ! command -v gh >/dev/null 2>&1 || ! command -v jq >/dev/null 2>&1; then
    fail "Both gh and jq are required to update GitHub Projects."
fi

event_name=${GITHUB_EVENT_NAME:-}
event_action=
target_status=
item_url=
validate_only=0

case "$event_name" in
    push)
        validate_only=1
        ;;
    workflow_dispatch)
        validate_only=1
        ;;
    issues)
        event_action=$(jq -er '.action | strings' "$GITHUB_EVENT_PATH") ||
            fail "Unable to read the issue event action."
        item_url=$(jq -er '.issue.html_url | strings | select(length > 0)' "$GITHUB_EVENT_PATH") ||
            fail "Unable to read the issue URL from the event payload."
        case "$event_action" in
            opened|reopened)
                if jq -e '[.issue.labels[]?.name] | index("status:ready") != null' \
                    "$GITHUB_EVENT_PATH" >/dev/null; then
                    target_status=$PROJECT_STATUS_READY
                elif [[ $(jq '(.issue.assignees // []) | length' "$GITHUB_EVENT_PATH") -gt 0 ]]; then
                    target_status=$PROJECT_STATUS_IN_PROGRESS
                else
                    target_status=$PROJECT_STATUS_BACKLOG
                fi
                ;;
            assigned) target_status=$PROJECT_STATUS_IN_PROGRESS ;;
            closed) target_status=$PROJECT_STATUS_DONE ;;
            labeled|unlabeled)
                label_name=$(jq -r '.label.name // empty' "$GITHUB_EVENT_PATH")
                if [[ $label_name == status:ready ]]; then
                    if [[ $event_action == labeled ]]; then
                        target_status=$PROJECT_STATUS_READY
                    elif [[ $(jq '(.issue.assignees // []) | length' "$GITHUB_EVENT_PATH") -gt 0 ]]; then
                        target_status=$PROJECT_STATUS_IN_PROGRESS
                    else
                        target_status=$PROJECT_STATUS_BACKLOG
                    fi
                fi
                ;;
            *) ;;
        esac
        ;;
    pull_request_target)
        event_action=$(jq -er '.action | strings' "$GITHUB_EVENT_PATH") ||
            fail "Unable to read the pull request event action."
        item_url=$(jq -er '.pull_request.html_url | strings | select(length > 0)' "$GITHUB_EVENT_PATH") ||
            fail "Unable to read the pull request URL from the event payload."
        draft=$(jq -r '.pull_request.draft // false' "$GITHUB_EVENT_PATH")
        case "$event_action" in
            opened|reopened)
                if [[ $draft == true ]]; then
                    target_status=$PROJECT_STATUS_IN_PROGRESS
                else
                    target_status=$PROJECT_STATUS_IN_REVIEW
                fi
                ;;
            assigned|converted_to_draft) target_status=$PROJECT_STATUS_IN_PROGRESS ;;
            ready_for_review) target_status=$PROJECT_STATUS_IN_REVIEW ;;
            closed) target_status=$PROJECT_STATUS_DONE ;;
            *) ;;
        esac
        ;;
    *)
        fail "Unsupported event: $event_name"
        ;;
esac

if [[ $validate_only == 0 && -z $target_status ]]; then
    printf 'No status transition for %s action %s.\n' "$event_name" "$event_action"
    exit 0
fi

if [[ $validate_only == 0 ]]; then
    repository=${GITHUB_REPOSITORY:-}
    [[ -n $repository ]] || fail "GITHUB_REPOSITORY is not set."
    case "$event_name" in
        issues) item_path="issues" ;;
        pull_request_target) item_path="pull" ;;
    esac
    item_prefix="https://github.com/$repository/$item_path/"
    [[ $item_url == "$item_prefix"* ]] ||
        fail "Event item URL does not belong to this repository."
    item_number=${item_url#"$item_prefix"}
    [[ $item_number =~ ^[0-9]+$ ]] ||
        fail "Event item URL does not contain a valid issue or pull request number."
fi

if [[ $validate_only == 1 ]]; then
    gh auth status --hostname github.com
fi

if ! project_json=$(gh project view "$PROJECT_NUMBER" --owner "$PROJECT_OWNER" --format json); then
    fail "Unable to read Project $PROJECT_NUMBER for $PROJECT_OWNER. Ensure PROJECT_TOKEN has the project and read:org scopes and can access this board."
fi
project_id=$(jq -er '.id | strings | select(length > 0)' <<<"$project_json") ||
    fail "GitHub CLI returned no project ID."

if ! fields_json=$(gh project field-list "$PROJECT_NUMBER" --owner "$PROJECT_OWNER" --format json); then
    fail "Unable to read fields from Project $PROJECT_NUMBER."
fi
if ! fields_json=$(jq -ce '
    if type == "array" then .
    elif (.fields | type) == "array" then .fields
    elif (.fields.nodes | type) == "array" then .fields.nodes
    elif (.nodes | type) == "array" then .nodes
    else error("no field array found")
    end
' <<<"$fields_json"); then
    fail "GitHub CLI returned an invalid project field list."
fi
field_count=$(jq --arg field "$PROJECT_STATUS_FIELD" \
    '[.[] | select(.name == $field)] | length' <<<"$fields_json")
[[ $field_count == 1 ]] ||
    fail "Project status field '$PROJECT_STATUS_FIELD' was not found exactly once."
field_id=$(jq -er --arg field "$PROJECT_STATUS_FIELD" \
    '.[] | select(.name == $field) | .id | strings | select(length > 0)' \
    <<<"$fields_json") ||
    fail "Project status field '$PROJECT_STATUS_FIELD' has no ID."

if [[ $validate_only == 1 ]]; then
    available_options=$(jq -r --arg field "$PROJECT_STATUS_FIELD" \
        '[.[] | select(.name == $field) | .options[]? | .name] | join(", ")' \
        <<<"$fields_json")
    for status in \
        "$PROJECT_STATUS_BACKLOG" \
        "$PROJECT_STATUS_READY" \
        "$PROJECT_STATUS_IN_PROGRESS" \
        "$PROJECT_STATUS_IN_REVIEW" \
        "$PROJECT_STATUS_DONE"; do
        option_count=$(jq --arg field "$PROJECT_STATUS_FIELD" --arg status "$status" \
            '[.[] | select(.name == $field) | .options[]? | select(.name == $status)] | length' \
            <<<"$fields_json")
        [[ $option_count == 1 ]] ||
            fail "Project status option '$status' is missing or ambiguous. Available options: $available_options"
    done
    printf 'Project configuration is valid for %s/%s (%s).\n' \
        "$PROJECT_OWNER" "$PROJECT_NUMBER" "$PROJECT_STATUS_FIELD"
    exit 0
fi

option_count=$(jq --arg field "$PROJECT_STATUS_FIELD" --arg status "$target_status" \
    '[.[] | select(.name == $field) | .options[]? | select(.name == $status)] | length' \
    <<<"$fields_json")
[[ $option_count == 1 ]] ||
    fail "Project status option '$target_status' is missing or ambiguous."
option_id=$(jq -er --arg field "$PROJECT_STATUS_FIELD" --arg status "$target_status" \
    '.[] | select(.name == $field) | .options[]? | select(.name == $status) | .id | strings | select(length > 0)' \
    <<<"$fields_json") ||
    fail "Project status option '$target_status' has no ID."

if ! items_json=$(gh project item-list "$PROJECT_NUMBER" --owner "$PROJECT_OWNER" \
    --limit 1000 --format json); then
    fail "Unable to list items in Project $PROJECT_NUMBER."
fi
if ! items_json=$(normalize_item_list <<<"$items_json"); then
    fail "GitHub CLI returned an invalid project item list."
fi
item_id=$(jq -r --arg url "$item_url" \
    '[.[] | select((.content.url // .url // "") == $url) | .id] | .[0] // empty' \
    <<<"$items_json")

if [[ -z $item_id ]]; then
    gh project item-add "$PROJECT_NUMBER" --owner "$PROJECT_OWNER" \
        --url "$item_url" --format json >/dev/null
    if ! items_json=$(gh project item-list "$PROJECT_NUMBER" --owner "$PROJECT_OWNER" \
        --limit 1000 --format json); then
        fail "The item was added, but the project item list could not be refreshed."
    fi
    if ! items_json=$(normalize_item_list <<<"$items_json"); then
        fail "The item was added, but the project item list was invalid."
    fi
    item_id=$(jq -r --arg url "$item_url" \
        '[.[] | select((.content.url // .url // "") == $url) | .id] | .[0] // empty' \
        <<<"$items_json")
    [[ -n $item_id ]] || fail "The item was added but could not be found in the project."
fi

gh project item-edit \
    --id "$item_id" \
    --project-id "$project_id" \
    --field-id "$field_id" \
    --single-select-option-id "$option_id"
printf 'Set %s #%s to %s.\n' "$repository" "$item_number" "$target_status"
