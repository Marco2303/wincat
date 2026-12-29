# cat

A small Windows command-line utility, written in C, that prints a text file to the screen — with **syntax highlighting** for C and C++ sources, in the colors of the Visual Studio Code *Dark+* theme.

It is a single, self-contained `cat.exe`: no DLLs, no configuration or palette files.

## Features

- Prints any text file to standard output, preceded by a header line.
- Syntax highlighting for `.c` and `.cpp` files (extension matched case-insensitively).
- Works in both **PowerShell** and **cmd**: the program enables ANSI color support in the Windows console by itself.
- Clean output when redirected: `cat.exe file.c > out.txt` writes plain text, with no escape codes.
- Easy to extend to other languages through a table in the source.

> The program's messages and help text are in Italian; the source code and this documentation are in English.

## Project structure

```
.
├── bin/
│   └── cat.exe     ready-to-use Windows executable
├── src/
│   └── cat.c       source code
├── build.cmd       build script (src\cat.c -> bin\cat.exe)
├── LICENSE         MIT license
└── README.md
```

## Installation

The program is distributed already compiled: download [`bin/cat.exe`](bin/cat.exe) and put it in any folder (optionally one listed in your `PATH`). No installation is needed.

It runs on Windows 10 and later: it depends only on `KERNEL32.dll` and the Universal C Runtime, which are part of Windows.

## Building from source

Requires GCC for Windows, for example from [MSYS2](https://www.msys2.org/) (UCRT64 environment) or MinGW-w64, available in `PATH`. From the project root:

```
build.cmd
```

or, equivalently:

```
gcc -Wall -Wextra -O2 -s -static src/cat.c -o bin/cat.exe
```

The source has a POSIX fallback (colors when the output is a terminal), but it is developed and tested on Windows only.

## Usage

```
cat.exe <file>
```

Examples:

```
cat.exe document.txt
cat.exe C:\path\to\program.c
```

> **PowerShell note:** in PowerShell `cat` is a built-in alias of `Get-Content`, so type `.\cat.exe` (or the full path) to run this program instead of the alias.

Launched without arguments, or with `--help`, it prints the help text and exits with code 0:

```
Uso: cat.exe <nome_file>

  cat.exe <nome_file>
    Legge il file di testo indicato e ne stampa il contenuto a schermo.

Esempi:
  cat.exe documento.txt
  cat.exe C:\percorso\file.txt

Opzioni:
  --help   Mostra questo messaggio
```

With more than one argument it prints `Errore: troppi argomenti.` followed by the help text and exits with code 1.

### Exit codes

| Code | Meaning |
|------|---------|
| 0    | Success (or help printed) |
| 1    | Wrong number of arguments |
| 2    | The file could not be opened |
| 3    | Read error while reading the file |

## Syntax highlighting

### When colors are used

The decision is made once, at startup:

1. If the `NO_COLOR` environment variable is set → no colors.
2. If `COMMTYPE` is `PowerShell`, `PowerShellCore` or `CMD` → colors are forced on (useful for testing, even when redirecting).
3. If standard output is redirected to a file or a pipe → no colors.
4. If standard output is a Windows console → the program turns on `ENABLE_VIRTUAL_TERMINAL_PROCESSING` with `SetConsoleMode`, so both PowerShell and cmd (Windows 10 and later) interpret the ANSI codes. If the console refuses, the text is printed plain.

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

The codes are defined in a single `enum` at the top of the colorizer in `src/cat.c`, so the palette can be changed in one place.

### Adding a new language

Append an entry to the `languages[]` table in `src/cat.c`:

```c
{ ".ext", "Language name", colorize_fn },
```

`colorize_fn` has the signature

```c
void colorize_fn(const char *line, size_t len, int colored);
```

It receives one line (including its terminator) and must print it to standard output, emitting ANSI codes only when `colored` is non-zero. For C-like languages you can reuse `colorize_c`.

Files whose extension is not in the table are printed exactly as they are, without any color codes.

## Author

**Marco Tosti**

## License

Released under the [MIT License](LICENSE). Copyright (c) 2026 Marco Tosti.

## AI used

The program and its documentation were developed with the assistance of these AI coding assistants:

- **Neutrino-2** (model `neutrino-2`, provider `neutrino`), in the OpenCode harness
- **Claude Opus 5.5** (model `claude-opus-5-5`, provider Anthropic), in Claude Code
