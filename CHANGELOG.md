# Changelog

All notable changes to this project are documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and this project follows [Semantic Versioning](https://semver.org/):
`MAJOR.MINOR.PATCH`, where MAJOR changes break compatibility, MINOR adds features and PATCH fixes bugs.

## [1.11.0] - 2026-12-29

### Added

- HTML syntax highlighting for `.html` and `.htm` files: tags, attributes and values (also over several lines), entities and comments; the content of `<style>` is colored as CSS and the content of `<script>` as JavaScript.
- CSS syntax highlighting for `.css` files: selectors, at-rules and their preludes, properties (also custom properties), values, colors, numbers with units, functions, `!important`, strings and comments; `{ }` blocks are tracked, also inside `@media`.
- PHP syntax highlighting for `.php` and `.phtml` files: the HTML parts (with their CSS and JavaScript) and the code between `<?php` / `<?=` and `?>`, also inside HTML attributes; case-insensitive keywords, variables, properties, functions, class names and namespaces, attributes, constants, strings with interpolation, heredoc / nowdoc, numbers and comments.

## [1.10.0] - 2026-12-29

### Added

- Go syntax highlighting for `.go` files, in the VS Code *Dark+* colors: control keywords (also `go`, `defer`, `range`, `select`), other keywords and predeclared constants, predeclared and user types (after `type`, in pointers, slices and maps, in declarations, qualified types such as `http.Request`, composite literals), functions, methods and built-ins, strings with escapes, raw strings over several lines, runes, numbers and comments.

## [1.9.0] - 2026-12-29

### Added

- C# syntax highlighting for `.cs` and `.csx` files, in the VS Code *Dark+* colors: control keywords and preprocessor directives, all other keywords and built-in types, type names (declarations, generics, `new`, attributes, well-known .NET types), methods and calls, constants, numbers with suffixes, comments, and strings in all their forms: escapes, verbatim `@"..."` and raw `"""..."""` strings over several lines, interpolated `$"...{expr}..."` strings.

## [1.8.0] - 2026-12-29

### Added

- Batch file syntax highlighting for `.bat` and `.cmd` files, in the VS Code *Dark+* colors: case-insensitive control keywords, built-in commands and word operators, external commands, labels (`:loop`, `goto :eof`, `call :sub`), all forms of variables (`%NAME%`, `%NAME:~0,5%`, `%1`, `%~dp0`, `%%i`, `%%~nxi`, `!NAME!`) also inside strings and `echo` text, switches (`/b`), strings, the `^` escape, numbers and comments (`REM`, `::`).

## [1.7.0] - 2026-12-29

### Added

- PowerShell syntax highlighting for `.ps1`, `.psm1` and `.psd1` files, in the VS Code *Dark+* colors: case-insensitive keywords and word operators (`-eq`, `-like`, `-and`...), variables (`$name`, `${name}`, `$env:PATH`, `@splat`) also inside expandable strings, `$(...)` subexpressions, cmdlets (Verb-Noun), functions and methods, type literals and attributes, parameters, strings and here-strings over several lines, backtick escapes, numbers with size suffixes (`10MB`) and comments including `<# ... #>`.

## [1.6.0] - 2026-12-29

### Added

- Rust syntax highlighting for `.rs` files, in the VS Code *Dark+* colors: keywords, attributes `#[...]`, lifetimes told apart from char literals, primitive and standard types and CamelCase names, `fn` names, calls and macros (`println!`), numbers with suffixes (ranges such as `0..10` kept apart), strings over several lines, byte / C / raw strings (`r#"..."#`), escape sequences, and comments including nested block comments.

## [1.5.0] - 2026-12-29

### Added

- JavaScript syntax highlighting for `.js`, `.mjs` and `.cjs` files, in the VS Code *Dark+* colors: keywords, built-in objects, `function` / `class` / `new` names, calls, `=>`, numbers (also `10n`), comments (also multi-line), strings with escapes, template literals over several lines with their `${...}` expressions, regular expression literals (new color 167, `#D16969`) told apart from divisions, and the `#!` line.

## [1.4.0] - 2026-12-29

### Added

- Python syntax highlighting for `.py`, `.pyw` and `.pyi` files, in the VS Code *Dark+* colors: keywords, built-in types and exceptions, `def` / `class` names, calls, decorators, numbers, comments, and strings in all their forms (prefixes `r`, `b`, `u`, `f` and combinations, triple-quoted strings over several lines, escape sequences, f-string replacement fields).
- C/C++ highlighting also for `.h`, `.cc`, `.cxx` and `.hpp` files.

### Changed

- Lines are read whole, however long they are: previously lines longer than 1023 characters reached the colorizer in pieces, which could break their colors. Embedded NUL bytes are now kept.

## [1.3.0] - 2026-12-29

### Added

- Pager tabs: with `-l` and several files, each file opens in its own tab, listed in a tab bar at the top of the screen. `Tab` / `Shift+Tab` (or `:n` / `:p`) switch file, `Alt+1`..`Alt+9` jump to file N, `:x` goes to the first file, `x` (or `:d`) closes the current file. Every tab keeps its own position.
- Pager search across files: when a search finds no more matches in the current file, the pager asks whether to search the other files.

### Changed

- In the pager, line numbers start from 1 in every file and the `--- Contents of ...` header is no longer shown (the tab bar names the file).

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

[1.11.0]: https://github.com/Marco2303/wincat/releases/tag/v1.11.0
[1.10.0]: https://github.com/Marco2303/wincat/releases/tag/v1.10.0
[1.9.0]: https://github.com/Marco2303/wincat/releases/tag/v1.9.0
[1.8.0]: https://github.com/Marco2303/wincat/releases/tag/v1.8.0
[1.7.0]: https://github.com/Marco2303/wincat/releases/tag/v1.7.0
[1.6.0]: https://github.com/Marco2303/wincat/releases/tag/v1.6.0
[1.5.0]: https://github.com/Marco2303/wincat/releases/tag/v1.5.0
[1.4.0]: https://github.com/Marco2303/wincat/releases/tag/v1.4.0
[1.3.0]: https://github.com/Marco2303/wincat/releases/tag/v1.3.0
[1.2.0]: https://github.com/Marco2303/wincat/releases/tag/v1.2.0
[1.1.0]: https://github.com/Marco2303/wincat/releases/tag/v1.1.0
[1.0.0]: https://github.com/Marco2303/wincat/releases/tag/v1.0.0
