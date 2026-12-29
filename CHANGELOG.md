# Changelog

All notable changes to this project are documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and this project follows [Semantic Versioning](https://semver.org/):
`MAJOR.MINOR.PATCH`, where MAJOR changes break compatibility, MINOR adds features and PATCH fixes bugs.

## [1.2.0] - 2026-12-29

### Added

- Wildcards in file names: `*` and `?` in the last path component (`cat *.c`, `cat src\*.h`) are expanded by `cat` itself, because cmd and PowerShell pass them unexpanded. Matches are printed in alphabetical order; directories and dot-files (unless the pattern starts with `.`) are skipped; a pattern with no match is an error (exit code 2).

## [1.1.0] - 2026-12-29

### Added

- `-l`, `--less`: interactive pager modeled on Unix `less`, on the console's alternate screen: line, window and half-window scrolling, go to line / percent, forward and backward search with highlighted matches, `n`/`N`, numeric prefixes, help screen (`h`), status line, window resizing. Ignored when the output is not a console.

## [1.0.0] - 2026-12-29

First public release. The executable is distributed as `bin/cat.exe`.

### Added

- Print one or more files to standard output, each with a header line; `-` reads standard input.
- Syntax highlighting for `.c` and `.cpp` files in the colors of the VS Code *Dark+* theme.
- Colors in both PowerShell and cmd, enabled automatically on the Windows console; plain text when the output is redirected.
- Unix-style options: `-n`, `-b`, `-s`, `-E`, `-T`, `-A`, `-q`, `--color[=WHEN]`, `-h`/`--help`, `-V`/`--version`; short options can be combined and `--` ends the options.
- Unix-style help text, shown also when the program is launched without arguments.
- All user-facing messages (help, version, errors, file headers) in English.
- `NO_COLOR` environment variable support.
- `Makefile` and `build.cmd` build scripts.

[1.2.0]: https://github.com/Marco2303/wincat/releases/tag/v1.2.0
[1.1.0]: https://github.com/Marco2303/wincat/releases/tag/v1.1.0
[1.0.0]: https://github.com/Marco2303/wincat/releases/tag/v1.0.0
