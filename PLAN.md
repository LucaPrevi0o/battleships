# Repository automation plan

## Goal

Add repository workflows and contribution setup without changing game behavior.
Keep automation understandable, least-privileged, and usable from the existing
`make` targets and GitHub CLI (`gh`).

## Scope and decisions

- The stable game is released as v1.0 from commit `59a9af3`; use
  `CHANGELOG.md` for the release notes. Do not automate later versioning or
  releases in this phase.
- Generate API documentation from the C headers with Doxygen and publish it to
  this repository's GitHub Pages site.
- Also publish contributor guides to the GitHub Wiki at
  `https://github.com/LucaPrevi0o/battleships.wiki.git`. Keep the Wiki content
  as Markdown; generated API HTML belongs on Pages. Wiki publishing requires a
  separately configured `WIKI_TOKEN` secret with write access to the Wiki.
- Projects automation depends on the destination board and its status-field
  values. Confirm those before enabling event-driven updates. Never store
  project IDs, tokens, or other credentials in tracked files.
- The selected Project uses the `Status` field with `Backlog`, `Ready`,
  `In Progress`, `In review`, and `Done` options. The `status:ready` issue
  label marks requirements-complete work as Ready.

## Implementation steps

1. **Contribution templates and labels**
   - Add GitHub issue forms for bug reports and feature requests, with an issue
     template chooser and blank-issue option.
   - Add a pull-request template covering purpose, related issue, test results,
     documentation, and review notes.
   - Define a small consistent label set for issue type, priority, and status.
     Provide an idempotent `gh`-based way to create or update these labels.

2. **Continuous integration**
   - Add a GitHub Actions workflow for pull requests targeting `master` and
     pushes to branches, including pushes to `master` after a merge.
   - Run the existing strict build and full test suite with
     `make clean all test`; report failures directly in the workflow.
   - Use read-only repository permissions and avoid requiring secrets for CI.

3. **Generated documentation and Pages**
   - Add a Doxygen configuration for the public C API and a documented local
     command for generating the site.
   - Build the Markdown and generated API documentation in a workflow.
   - Publish the generated site on changes to `master` and allow manual
     deployment. Use GitHub Pages artifact/deploy actions and only the
     permissions they require.
   - Maintain contributor guide pages in Markdown and synchronize them to the
     selected GitHub Wiki on changes to `master`.
   - Document the Pages URL, Wiki sync secret, and how to preview or regenerate
     the docs.

4. **GitHub Projects automation**
   - Use repository variables for the project owner, number, field, and status
     option names. Configure `PROJECT_TOKEN` as a repository Actions secret
     with the classic PAT `project` and `read:org` scopes.
   - Use GitHub Actions with the `gh` CLI for idempotent issue/PR item creation
     and status transitions: new issues to Backlog, `status:ready` issues to
     Ready, assigned work to In Progress, review-ready pull requests to In
     review, and closed issues/PRs to Done.
   - Handle missing configuration and API errors explicitly; never execute
     issue or pull-request text as shell commands.

5. **Verification and handoff**
   - Validate workflow YAML, issue forms, label synchronization, Doxygen output,
     and Pages deployment configuration.
   - Exercise CI on a pull request and a push/merge; test Projects updates
     against the selected board with representative issue and PR events.
   - Update `README.md` and `CHANGELOG.md` with contributor instructions,
     automation behavior, docs URL, and setup requirements.
   - Keep each implementation commit focused and small, then squash-merge the
     completed branch to `master`.

## Progress

- [x] Contribution templates and label synchronization.
- [x] Continuous integration workflow; local and GitHub Actions tests pass.
- [ ] Documentation generation and publishing; Pages deployment now succeeds
  after installing Graphviz. Wiki publishing still receives HTTP 403 because
  `WIKI_TOKEN` cannot push to the Wiki.
- [ ] GitHub Projects automation; the scoped event policy and read-only
  configuration preflight pass. A live PR event exposed an item-list timing
  issue; the returned-ID fix is in PR #3, and issue-event verification remains.
- [ ] Final publication, live event verification, and handoff.

### Implementation versioning

This development plan only covers a single chore feature on the `master` branch - for this reason, it's not regarded as a version upgrade.
- Every commit of this plan should be performed under the `chore/repository-automation` branch, and merge-based on `master` after everything is done.
- Separate individual implementation steps of this plan into sub-branches off the `chore/repository-automation` branch, and apply commits into each branch; when the step is completed, squash-merge into `chore/repository-automation`.

## Acceptance criteria

- Pull requests and pushes to `master` automatically build the executable and
  pass all existing tests.
- Contributors can file structured bug/feature issues and follow a consistent
  pull-request checklist.
- API documentation is reproducible and successfully published to the agreed
  Pages destination, and contributor guides are published to the selected Wiki.
- Configured issue and PR events update the selected Projects board through
  `gh` without embedded credentials or duplicate items.
- The pre-automation game is tagged/released as v1.0; this plan adds no
  automatic future release process.

## Not included

- New game features or changes to the game protocol.
- Automatic version bumps or releases after v1.0.
- Projects integration before its target board and required permissions have
  been confirmed.
