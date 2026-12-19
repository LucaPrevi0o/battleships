# Contributing

## Build and test

Use a POSIX environment with Bash, a C11 compiler, and Make:

```sh
make
make clean all test
```

Generate the API and project documentation locally with Doxygen:

```sh
make docs
```

The generated site is written to `build/docs/html/`.

## Issues and pull requests

Use the repository's bug-report or feature-request issue forms. Add the
appropriate priority and status labels when triaging an issue. Repository
maintainers can synchronize the standard label set with:

```sh
scripts/sync-labels.sh
```

Apply the `status:ready` label when an issue's requirements are clear and it is
ready to start. The Projects workflow uses it to update the board status.

Pull requests should describe the change, link the related issue, list tests
and manual checks, and update the README, CHANGELOG, or AGENTS plan when
relevant.

## Development workflow

Keep changes focused, run the full test suite, and follow the branch,
commit-size, and squash-merge guidance in the repository's
[development plan](https://github.com/LucaPrevi0o/battleships/blob/master/AGENTS.md#versioning).
