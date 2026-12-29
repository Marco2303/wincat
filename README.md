# wincat

<a href="README.it.md"><img src="docs/flags/it.svg" width="20" height="14" alt="Italian flag"> Italiano</a>

**wincat** is a command-line tool for **Windows** for reviewing one or more text files directly in the console. It works like the Unix `cat` utility: it prints each file to the screen, one after the other, and it also highlights the syntax of C, C++, C#, Go, Python, JavaScript, Rust, PowerShell, batch, HTML, CSS and PHP sources in the colors of the Visual Studio Code *Dark+* theme.

The executable is distributed as **`cat.exe`**: a single, self-contained file, with no installation, no DLLs and no configuration files.

Current version: **1.11.0** (see [CHANGELOG.md](CHANGELOG.md)).

![wincat pager in Windows PowerShell: four C files open in tabs, with syntax highlighting](docs/screenshot-pager-tabs.png)

*`cat -l *.c` in Windows PowerShell: the pager with one tab per file and C syntax highlighting.*

## Features

- Prints one or more text files to standard output, each preceded by a header line with its path; `-` reads standard input.
- Wildcards in file names (`cat *.c`, `cat src\*.h`), expanded by the program itself, so they work in both cmd and PowerShell.
- Built-in pager (`-l`) that works like Unix `less`: scroll forward and backward, jump to a line, search with highlighted matches. With several files, each file opens in its own tab, in a tab bar at the top of the screen.
- Unix-style options: line numbering, squeezing of blank lines, visible line ends and tabs, combinable short options, `--help` and `--version`.
- Syntax highlighting for C and C++ (`.c`, `.h`, `.cpp`, `.cc`, `.cxx`, `.hpp`) Python (`.py`, `.pyw`, `.pyi`), JavaScript (`.js`, `.mjs`, `.cjs`), Rust (`.rs`), PowerShell (`.ps1`, `.psm1`, `.psd1`), batch (`.bat`, `.cmd`), C# (`.cs`, `.csx`), Go (`.go`), HTML (`.html`, `.htm`), CSS (`.css`) and PHP (`.php`, `.phtml`) files (extension matched case-insensitively).
- Works in both **PowerShell** and **cmd**: the program enables ANSI color support in the Windows console by itself.
- Clean output when redirected: `cat file.c > out.txt` writes plain text, with no escape codes.
- A file that cannot be read is reported and skipped; the other files are still printed.
- Easy to extend to other languages through a table in the source.

## Project structure

```
.
├── bin/
│   └── cat.exe      ready-to-use Windows executable
├── docs/
│   ├── flags/       flag icons for the language links
│   └── screenshot-pager-tabs.png   screenshot used in this README
├── src/
│   └── wincat.c     source code
├── Makefile         build with make (MSYS2 / POSIX make)
├── build.cmd        build from cmd without make
├── CHANGELOG.md     version history
├── LICENSE          MIT license
├── README.md        this file (English)
└── README.it.md     Italian translation
```

## Installation

The program is distributed already compiled: download [`bin/cat.exe`](bin/cat.exe) and put it in any folder, preferably one listed in your `PATH` so that it can be run from anywhere. No installation is needed.

It runs on Windows 10 and later: it depends only on `KERNEL32.dll` and the Universal C Runtime, which are part of Windows.

> **PowerShell note:** in PowerShell `cat` is a built-in alias of `Get-Content`, which takes precedence over `cat.exe`. Run the program as `cat.exe` (with the extension) or with its path, e.g. `.\cat.exe file.c`. In cmd, `cat` works as is.

## Usage

```
cat [OPTION]... FILE...
```

| Option | Description |
|--------|-------------|
| `-A`, `--show-all` | equivalent to `-ET` |
| `-b`, `--number-nonblank` | number non-empty output lines; overrides `-n` |
| `-E`, `--show-ends` | display `$` at the end of each line |
| `-l`, `--less` | view the output in an interactive pager, like `less` (see [Pager](#pager)) |
| `-n`, `--number` | number all output lines |
| `-q`, `--no-header` | do not print the header line before each file |
| `-s`, `--squeeze-blank` | collapse repeated empty lines into one |
| `-T`, `--show-tabs` | display TAB characters as `^I` |
| `--color[=WHEN]` | syntax colors: `auto` (default), `always` or `never`; without `WHEN`, `always` |
| `-h`, `--help` | display the help and exit |
| `-V`, `--version` | display version information and exit |

As in the Unix utilities, short options can be combined (`-nE` is `-n -E`), `--` ends the options (every following argument is a file name) and `-` stands for standard input. Line numbers continue from one file to the next.

A file name may contain the wildcards `*` (any sequence of characters) and `?` (exactly one character) in its last component, for example `*.c`, `test?.txt` or `src\*.h`. Neither cmd nor PowerShell expands wildcards for external programs, so `cat` does it itself: the matching files are printed in alphabetical order (case-insensitive), directories are skipped and, as in Unix shells, names beginning with `.` match only a pattern beginning with `.`. A pattern that matches no file is reported as an error (exit code 2); the other arguments are still printed. Wildcards in directory names (`src*\*.c`) are not supported.

Launched **without arguments**, or with `-h` / `--help`, the program prints the full help text and exits with code 0.

Examples:

```
cat main.c                         show main.c with syntax highlighting
cat -n main.c utils.c utils.h      show three files with line numbers
cat -qs notes.txt                  no header, no repeated blank lines
cat *.c *.h                        show all C sources and headers in the current directory
cat -l -n main.c utils.c           browse two files in the pager, with line numbers
cat -A script.c                    show tabs as ^I and line ends as $
cat --color=never x.c > out.txt    save x.c without color codes
type log.txt | cat -n -            number the lines of standard input
```

With several files, each one is preceded by its header and separated from the previous one by a blank line:

```
--- Contents of "main.c" ---
...

--- Contents of "utils.c" ---
...
```

## Pager

With `-l` (`--less`) the program does not scroll the text past you: it shows it in a full-screen viewer that works like the Unix `less` command, and waits for your keys. All the other options still apply (colors, `-n`, `-s`, wildcards, several files).

The pager uses the console's alternate screen, so when you quit with `q` the console looks exactly as before. Long lines are wrapped to the window width, and the window can be resized while the pager is open.

Commands marked with \* accept a number typed before them, `N` (for example `50g` goes to line 50, `5j` moves down 5 lines):

| Keys | Action |
|------|--------|
| `j` `e` `Down` `Enter` `Ctrl+N` `Ctrl+E` | \* forward one line (or N lines) |
| `k` `y` `Up` `Ctrl+P` `Ctrl+Y` `Ctrl+K` | \* backward one line (or N lines) |
| `f` `Space` `PgDn` `Ctrl+F` `Ctrl+V` | \* forward one window (or N lines) |
| `b` `PgUp` `Ctrl+B` | \* backward one window (or N lines) |
| `d` `Ctrl+D` / `u` `Ctrl+U` | forward / backward half a window |
| `g` `<` `Home` | \* first line (or line N) |
| `G` `>` `End` | \* last line (or line N) |
| `p` `%` | \* beginning (or N percent into the text) |
| `/pattern` | search forward |
| `?pattern` | search backward |
| `n` / `N` | repeat the last search / in the opposite direction |
| `=` `Ctrl+G` | show the current position |
| `r` `Ctrl+R` `Ctrl+L` | repaint the screen |
| `h` `H` | show the list of commands |
| `q` `Q` | quit |

### Several files: tabs

When the pager opens two or more files (`cat -l *.c`, `cat -l a.c b.h`), the files are not joined one after the other: each file gets its own **tab**, and a tab bar at the top of the screen lists them, numbered from 1, with the current one highlighted. When there are more tabs than fit in the window, the bar scrolls to keep the current tab visible and shows `<` / `>` where tabs are hidden.

```
 1 main.c   2 utils.c   3 utils.h   4 README.md
```

| Keys | Action |
|------|--------|
| `Tab` / `:n` | next file (after the last one, back to the first) |
| `Shift+Tab` / `:p` | previous file |
| `Alt+1` ... `Alt+9` | go to file N of the tab bar |
| `:x` | first file |
| `x` / `:d` | close the current file; closing the last one exits |

These keys were chosen so that they do not clash with Windows, cmd, PowerShell or Windows Terminal: `Alt+Tab` belongs to Windows, `Ctrl+Tab` and `Ctrl+Alt+1..9` switch tabs in Windows Terminal, and `Alt+arrows` move between panes. The `:n` / `:p` / `:x` / `:d` commands are the ones of Unix `less`.

Every tab keeps its own position, and the status line shows the file name and `(file N of M)`. Line numbers (`-n`, `-b`) start from 1 in every file, and the `--- Contents of ...` header line is not shown, because the tab bar already names the file.

The search pattern is shared by all the tabs. When a search (`/`, `?`, `n`, `N`) finds no more matches in the current file, the pager asks:

```
Pattern not found in this file. Search the other files? (y/n)
```

With `y` it opens the next file (in the search direction, wrapping around) that contains the pattern, at its first match (searching backward, at its last match); with any other key the search stops in the current file.

Searches look for plain text (not regular expressions) and ignore case when the pattern has no uppercase letters, like `less -i`. Matches are highlighted in reverse video; the line with the match is moved to the top of the screen. In the search prompt, `Backspace` deletes, `Esc` cancels and `Enter` with an empty pattern repeats the previous search.

The status line at the bottom shows the file name, the visible lines, the position in percent and `(END)` at the end of the text.

When the output is not a console (redirected to a file or a pipe), `-l` is ignored and the text is printed as usual, as `less` does. Standard input can be paged too: `type log.txt | cat -l -` reads the text from the pipe and the keys from the keyboard.

### Exit codes

| Code | Meaning |
|------|---------|
| 0    | Every file was printed (or help/version printed) |
| 1    | Invalid option or argument |
| 2    | At least one file could not be opened, or a wildcard pattern matched no file |
| 3    | A read error occurred while reading at least one file |

When several errors occur while printing files, the highest code is returned.

## Building from source

The version and the build flags are the same with either method. GCC for Windows is required, for example from [MSYS2](https://www.msys2.org/) (UCRT64 environment).

With **make** (MSYS2 UCRT64 shell, or any shell with MSYS2's `make` and `gcc` in `PATH`):

```
make            # build bin/cat.exe
make clean      # remove it
make rebuild    # clean, then build
make version    # print the version
```

Without make, from **cmd** (with `gcc` in `PATH`):

```
build.cmd
```

The source has a POSIX fallback (colors when the output is a terminal), but it is developed and tested on Windows only.

## Versioning

wincat follows [Semantic Versioning](https://semver.org/) (`MAJOR.MINOR.PATCH`):

- **MAJOR** for changes that break compatibility (options or output format),
- **MINOR** for new features,
- **PATCH** for bug fixes.

The version is defined in one place, the `WINCAT_VERSION` macro in `src/wincat.c`; it is shown by `cat --version` and read by `make version`. Every release is listed in [CHANGELOG.md](CHANGELOG.md) and tagged in git as `vMAJOR.MINOR.PATCH` (e.g. `v1.0.0`).

To publish a new release:

1. update `WINCAT_VERSION` in `src/wincat.c`;
2. add a section to `CHANGELOG.md`;
3. run `make rebuild` and commit the source together with the new `bin/cat.exe`;
4. tag the commit: `git tag -a v1.2.0 -m "wincat 1.2.0"`.

## Syntax highlighting

### When colors are used

The decision is made once, at startup:

- `--color=never` → no colors; `--color=always` → colors even when redirecting.
- `--color=auto` (default):
  1. if the `NO_COLOR` environment variable is set → no colors;
  2. if `COMMTYPE` is `PowerShell`, `PowerShellCore` or `CMD` → colors (useful for testing);
  3. if standard output is redirected to a file or a pipe → no colors;
  4. if standard output is a Windows console → the program turns on `ENABLE_VIRTUAL_TERMINAL_PROCESSING` with `SetConsoleMode`, so both PowerShell and cmd (Windows 10 and later) interpret the ANSI codes; if the console refuses, the text is printed plain.

### Palette

Colors are emitted as 256-color ANSI escapes (`ESC[38;5;<code>m`), each one the closest match to the VS Code *Dark+* color:

| Token | Code | Dark+ color | Examples |
|-------|------|-------------|----------|
| Control keywords, preprocessor | 175 | `#C586C0` | `if`, `return`, `#include`, `#define` |
| Keywords | 74 | `#569CD6` | `int`, `const`, `static`, `struct`, `true` |
| Library types | 79 | `#4EC9B0` | `size_t`, `FILE`, `uint32_t`, `HANDLE` |
| Constants and macros | 75 | `#4FC1FF` | `NULL`, `EOF`, `MAX_SIZE` |
| Function names | 187 | `#DCDCAA` | identifier followed by `(` |
| Variables | 117 | `#9CDCFE` | other identifiers |
| Strings, chars, header names | 174 | `#CE9178` | `"text"`, `'c'`, `<stdio.h>` |
| Escape sequences | 180 | `#D7BA7D` | `\n`, `\t`, `\x1b` |
| Numbers | 151 | `#B5CEA8` | `42`, `0x1F`, `3.14f`, `1e-3` |
| Comments | 65 | `#6A9955` | `// ...`, `/* ... */` (also multi-line) |
| Operators, punctuation | 252 | `#D4D4D4` | `(`, `==`, `;` |

Python uses the same palette, mapped the way VS Code *Dark+* colors Python:

| Token | Code | Examples |
|-------|------|----------|
| Control flow and imports | 175 | `if`, `for`, `return`, `import`, `from`, `with`, `match` / `case` |
| Other keywords and constants | 74 | `def`, `class`, `lambda`, `and`, `not`, `True`, `None`, `self` |
| Built-in types, exceptions, class names | 79 | `int`, `str`, `dict`, `ValueError`, `class Point` |
| Functions, calls, decorators | 187 | `def main`, `print(`, `@dataclass` |
| Constants | 75 | `MAX_SIZE` |
| Strings (also `'''...'''` / `"""..."""` over several lines) | 174 | `'a'`, `"text"`, `r'\d'`, `b".."`, `f"..."` |
| String prefixes, f-string fields | 74 | `f`, `rb`, `{` `}` in `f"{x}"` |
| Escape sequences | 180 | `\n`, `\x1b`, `\u00e8`, `{{` in f-strings (not in raw strings) |
| Numbers | 151 | `42`, `1_000`, `0xFF`, `1e-3`, `2j` |
| Comments | 65 | `# ...` |

JavaScript uses the same palette, plus one color for regular expressions:

| Token | Code | Examples |
|-------|------|----------|
| Control flow, modules | 175 | `if`, `for`, `return`, `import`, `export`, `from`, `await` |
| Declarations, word operators, constants, arrow | 74 | `function`, `const`, `let`, `class`, `new`, `typeof`, `this`, `null`, `true`, `=>` |
| Built-in objects, class names | 79 | `Object`, `Promise`, `JSON`, `Math`, `console`, `class Cache`, `new Error` |
| Functions and calls | 187 | `function main`, `log(` |
| Constants | 75 | `MAX_SIZE` |
| Strings, template literals (also over several lines) | 174 | `'a'`, `"text"`, `` `Hello ${name}` `` |
| `${` `}` in template literals | 74 | |
| Escape sequences | 180 | `\n`, `\u{1F600}` |
| Regular expressions | 167 (`#D16969`) | `/^\d+$/gi` |
| Numbers | 151 | `42`, `0xFF`, `1_000`, `10n` |
| Comments | 65 | `// ...`, `/* ... */`, `#!/usr/bin/env node` |

A `/` is read as the start of a regular expression where a value is expected (after `(`, `=`, `,`, `return`...) and as a division after a value (`total / count`).

Rust uses the same palette:

| Token | Code | Examples |
|-------|------|----------|
| Control flow, attributes | 175 | `if`, `match`, `for`, `loop`, `return`, `#[derive(Debug)]`, `#![allow(...)]` |
| Other keywords, lifetimes | 74 | `fn`, `let`, `mut`, `struct`, `impl`, `pub`, `use`, `as`, `true`, `'a`, `'static` |
| Types (primitive, standard, any CamelCase name) | 79 | `i32`, `str`, `String`, `Vec`, `Option`, `Self`, `Some`, `None` |
| Functions, calls, macros | 187 | `fn new`, `Vec::new(`, `println!`, `vec!` |
| Constants | 75 | `MAX_LEN` |
| Strings and chars (also over several lines) | 174 | `"text"`, `'x'`, `b"bytes"`, `r#"raw "quoted""#` |
| String prefixes | 74 | `b`, `c`, `r#` |
| Escape sequences (not in raw strings) | 180 | `\n`, `\x7f`, `\u{e8}` |
| Numbers, with suffixes | 151 | `1_000`, `0xFF_u8`, `2.5f64` (in `0..10` the dots are a range) |
| Comments | 65 | `// ...`, `/// ...`, `//! ...`, `/* /* nested */ */` |

PowerShell uses the same palette; keywords and operators are recognized in any case (`ForEach`, `foreach`), as in PowerShell itself:

| Token | Code | Examples |
|-------|------|----------|
| Control flow | 175 | `if`, `elseif`, `foreach`, `switch`, `return`, `try`, `catch`, `throw` |
| Other keywords, operators, `$true` / `$false` / `$null` | 74 | `function`, `param`, `begin`, `class`, `-eq`, `-like`, `-match`, `-and`, `-f` |
| Variables (also inside `"..."` strings) | 117 | `$path`, `${my var}`, `$env:PATH`, `$_`, `@splat` |
| Cmdlets, functions, methods | 187 | `Get-ChildItem`, `function Get-Report`, `.GetFileName(` |
| Type literals, attributes | 79 | `[string]`, `[System.IO.Path]`, `[CmdletBinding()]` |
| Parameters | 75 | `-Path`, `-Recurse` |
| Strings, here-strings (also over several lines) | 174 | `'literal'`, `"Hello $name"`, `@"..."@`, `@'...'@` |
| `$(` `)` subexpressions in strings | 74 | `"Size: $($file.Length)"` |
| Escape sequences | 180 | `` `n ``, `` `t ``, `''` in single-quoted strings |
| Numbers | 151 | `42`, `0xFF`, `1.5`, `10MB` |
| Comments | 65 | `# ...`, `<# ... #>` (also multi-line) |

Batch files (`.bat`, `.cmd`) use the same palette; commands and keywords are recognized in any case, as in cmd itself:

| Token | Code | Examples |
|-------|------|----------|
| Control flow | 175 | `if`, `else`, `for`, `in`, `do`, `goto`, `call`, `exit` |
| Built-in commands, word operators | 74 | `echo`, `set`, `setlocal`, `cd`, `del`, `mkdir`, `not`, `exist`, `defined`, `equ`, `errorlevel` |
| External commands, labels | 187 | `gcc`, `findstr`, `:loop`, `goto :eof`, `call :sub` |
| Variables (also in strings and `echo` text) | 117 | `%NAME%`, `%NAME:~0,5%`, `%1`, `%*`, `%~dp0`, `%%i`, `%%~nxi`, `!NAME!` |
| Switches | 75 | `/a`, `/b`, `/d`, `/i` |
| Strings | 174 | `"%~dp0bin"` |
| Escape character | 180 | `^&`, `^>` |
| Numbers | 151 | `exit /b 0`, `2>&1` |
| Comments | 65 | `REM ...`, `:: ...` |

The text after `echo` is shown plain, with only its variables and escapes colored; the first word of each command (also after `&`, `|`, `if ...`, `do (`) is shown as a command.

C# (`.cs`, `.csx`) uses the same palette:

| Token | Code | Examples |
|-------|------|----------|
| Control flow, preprocessor | 175 | `if`, `foreach`, `switch`, `return`, `try`, `throw`, `await`, `yield`, `#region`, `#if DEBUG` |
| Other keywords, built-in types | 74 | `public`, `class`, `static`, `var`, `int`, `string`, `new`, `null`, `true`, `async`, `get`, `set` |
| Type names | 79 | `class Person`, `new List<int>()`, `Task<bool>`, `Person p`, `[Serializable]`, `Console` |
| Methods and calls | 187 | `SaveAsync(`, `Console.WriteLine(` |
| Constants | 75 | `MAX_AGE` |
| Strings (verbatim and raw also over several lines) | 174 | `"text"`, `@"C:\path"`, `$"Hello {name}"`, `"""raw"""`, `'c'` |
| String prefixes, `{` `}` of interpolated strings | 74 | `@`, `$`, `$@` |
| Escape sequences | 180 | `\n`, `\u00e8`, `""` in verbatim strings, `{{` `}}` |
| Numbers | 151 | `42`, `1_000L`, `0xFF`, `2.5m`, `3.14f` |
| Comments | 65 | `// ...`, `/// ...`, `/* ... */` (also multi-line) |

Go (`.go`) uses the same palette:

| Token | Code | Examples |
|-------|------|----------|
| Control flow | 175 | `if`, `for`, `range`, `switch`, `select`, `return`, `go`, `defer` |
| Other keywords, predeclared constants | 74 | `package`, `import`, `func`, `var`, `const`, `type`, `struct`, `map`, `chan`, `nil`, `true`, `iota` |
| Types | 79 | `int`, `string`, `error`, `type Point`, `*Point`, `[]byte`, `map[string]int`, `w http.ResponseWriter`, `Point{X: 1}` |
| Functions, methods, calls, built-ins | 187 | `func Move(`, `fmt.Println(`, `len(`, `make(` |
| Strings, raw strings (also over several lines), runes | 174 | `"text"`, `` `raw` ``, `'x'` |
| Escape sequences | 180 | `\n`, `\t`, `\u00e8` |
| Numbers | 151 | `1_000`, `0xFF`, `0b1010`, `2.5e-3`, `2i` |
| Comments | 65 | `// ...`, `/* ... */` (also multi-line) |

HTML (`.html`, `.htm`), CSS (`.css`) and PHP (`.php`, `.phtml`) work together: in an HTML file the content of `<style>` is colored as CSS and the content of `<script>` as JavaScript; a PHP file is HTML with PHP code between `<?php` (or `<?=`) and `?>`, so all four languages are colored in the same file, also when PHP is inside an attribute (`href="<?= $url ?>"`).

| HTML | Code | Examples |
|------|------|----------|
| Tag brackets | 244 (`#808080`) | `<`, `>`, `</`, `/>` |
| Tag names, entities | 74 | `div`, `!DOCTYPE`, `&amp;`, `&#160;` |
| Attribute names | 117 | `class`, `href`, `data-id` |
| Attribute values | 174 | `"main"`, `42` |
| Comments (also multi-line) | 65 | `<!-- ... -->` |

| CSS | Code | Examples |
|-----|------|----------|
| Selectors | 180 (`#D7BA7D`) | `body`, `.card`, `#main`, `:hover`, `::before` |
| At-rules | 175 | `@media`, `@import`, `@keyframes` |
| Property names, custom properties | 117 | `color`, `margin`, `--gap`, `max-width` in `@media` |
| Values, colors, strings | 174 | `auto`, `none`, `#ff8800`, `"Segoe UI"` |
| Numbers with units | 151 | `0`, `1.5em`, `-2px`, `50%` |
| Functions | 187 | `rgb(`, `calc(`, `var(`, `url(` |
| `!important`, `and` / `not` in at-rules | 74 | |
| Comments (also multi-line) | 65 | `/* ... */` |

| PHP | Code | Examples |
|-----|------|----------|
| `<?php`, `<?=`, `?>` | 74 | |
| Control flow, file inclusion | 175 | `if`, `foreach`, `match`, `return`, `require_once` |
| Other keywords, types, constants, `$this` | 74 | `function`, `class`, `public`, `new`, `echo`, `array`, `string`, `null`, `self` |
| Variables, properties | 117 | `$user`, `$this->items` |
| Functions, methods, calls | 187 | `function index`, `strtoupper(`, `->render(` |
| Class names, namespaces | 79 | `class HomeController`, `extends BaseController`, `User::find`, `App\Models\User`, `#[Route]` |
| Constants | 75 | `MAX_ITEMS`, `self::MAX_ITEMS` |
| Strings, heredoc / nowdoc (also over several lines) | 174 | `'text'`, `"Hello $name"`, `<<<HTML ... HTML;` |
| Interpolation in `"..."` and heredoc | 117 / 74 | `$id`, `{$user->name}` |
| Escape sequences | 180 | `\n`, `\'` |
| Numbers | 151 | `42`, `1_000`, `0xFF` |
| Comments | 65 | `// ...`, `# ...`, `/* ... */` (also multi-line) |

PHP keywords are recognized in any case (`FOREACH`, `foreach`), as in PHP itself.

The codes are defined in a single `enum` at the top of the colorizer in `src/wincat.c`, so the palette can be changed in one place.

### Adding a new language

Append an entry to the `languages[]` table in `src/wincat.c`:

```c
{ ".ext", "Language name", colorize_fn, reset_fn },
```

- `colorize_fn` has the signature `void colorize_fn(const char *line, size_t len, int colored);`. It receives the content of one line, without its terminator, and must print it with `print_token()` (colored text) or `emit()` (plain text), so that options such as `-T` keep working.
- `reset_fn` has the signature `void reset_fn(void);` and is called before each file, to clear any state carried between lines (such as an open block comment). Use `NULL` if the colorizer keeps no state.

For C-like languages you can reuse `colorize_c` and `colorize_c_reset`; `colorize_py` is a second, complete example, with a state (an open triple-quoted string) carried from one line to the next. Lines always reach the colorizer whole, however long they are.

Files whose extension is not in the table are printed exactly as they are, without any color codes.

## Author

**Marco Tosti**

## License

Released under the [MIT License](LICENSE). Copyright (c) 2026 Marco Tosti.

## AI used

The program and its documentation were developed with the assistance of these AI coding assistants:

- **Neutrino-2** (model `neutrino-2`, provider `neutrino`), in the OpenCode harness
- **Claude Opus 5.5** (model `claude-opus-5-5`, provider Anthropic), in Claude Code
