# wincat

**wincat** is a command-line tool for **Windows** for reviewing one or more text files directly in the console. It prints each file to the screen, one after the other, and highlights the syntax of C and C++ sources in the colors of the Visual Studio Code *Dark+* theme.

It is a single, self-contained `wincat.exe`: no installation, no DLLs, no configuration or palette files.

## Features

- Prints one or more text files to standard output, each preceded by a header line with its path.
- Syntax highlighting for `.c` and `.cpp` files (extension matched case-insensitively).
- Works in both **PowerShell** and **cmd**: the program enables ANSI color support in the Windows console by itself.
- Clean output when redirected: `wincat file.c > out.txt` writes plain text, with no escape codes.
- A file that cannot be read is reported and skipped; the other files are still printed.
- Easy to extend to other languages through a table in the source.

> The program's messages and help text are in Italian; the source code and this documentation are in English.

## Project structure

```
.
├── bin/
│   └── wincat.exe   ready-to-use Windows executable
├── src/
│   └── wincat.c     source code
├── build.cmd        build script (src\wincat.c -> bin\wincat.exe)
├── LICENSE          MIT license
└── README.md
```

## Installation

The program is distributed already compiled: download [`bin/wincat.exe`](bin/wincat.exe) and put it in any folder, preferably one listed in your `PATH` so that it can be run from anywhere. No installation is needed.

It runs on Windows 10 and later: it depends only on `KERNEL32.dll` and the Universal C Runtime, which are part of Windows.

## Usage

```
wincat <file> [file ...]
```

Examples:

```
wincat notes.txt
wincat main.c utils.c utils.h
wincat C:\path\to\program.cpp
```

When several files are given, they are printed in order, separated by a blank line:

```
--- Contenuto di "main.c" ---
...

--- Contenuto di "utils.c" ---
...
```

> If `wincat.exe` is not in your `PATH`, run it with its path, for example `.\wincat.exe file.c` in PowerShell or `wincat.exe file.c` in cmd from the folder that contains it.

Launched without arguments, or with `--help`, it prints the help text and exits with code 0:

```
Uso: wincat <file> [file ...]

  Legge uno o piu' file di testo e ne stampa il contenuto a schermo,
  con la sintassi colorata per i sorgenti C/C++ (.c, .cpp).

Esempi:
  wincat documento.txt
  wincat main.c utils.c utils.h
  wincat C:\percorso\file.txt

Opzioni:
  --help   Mostra questo messaggio
```

### Exit codes

| Code | Meaning |
|------|---------|
| 0    | Every file was printed (or help printed) |
| 2    | At least one file could not be opened |
| 3    | A read error occurred while reading at least one file |

When several errors occur, the highest code is returned.

## Building from source

Requires GCC for Windows, for example from [MSYS2](https://www.msys2.org/) (UCRT64 environment) or MinGW-w64, available in `PATH`. From the project root:

```
build.cmd
```

or, equivalently:

```
gcc -Wall -Wextra -O2 -s -static src/wincat.c -o bin/wincat.exe
```

The source has a POSIX fallback (colors when the output is a terminal), but it is developed and tested on Windows only.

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

The codes are defined in a single `enum` at the top of the colorizer in `src/wincat.c`, so the palette can be changed in one place.

### Adding a new language

Append an entry to the `languages[]` table in `src/wincat.c`:

```c
{ ".ext", "Language name", colorize_fn, reset_fn },
```

- `colorize_fn` has the signature `void colorize_fn(const char *line, size_t len, int colored);`. It receives one line (including its terminator) and must print it to standard output, emitting ANSI codes only when `colored` is non-zero.
- `reset_fn` has the signature `void reset_fn(void);` and is called before each file, to clear any state carried between lines (such as an open block comment). Use `NULL` if the colorizer keeps no state.

For C-like languages you can reuse `colorize_c` and `colorize_c_reset`.

Files whose extension is not in the table are printed exactly as they are, without any color codes.

## Author

**Marco Tosti**

## License

Released under the [MIT License](LICENSE). Copyright (c) 2026 Marco Tosti.

## AI used

The program and its documentation were developed with the assistance of these AI coding assistants:

- **Neutrino-2** (model `neutrino-2`, provider `neutrino`), in the OpenCode harness
- **Claude Opus 5.5** (model `claude-opus-5-5`, provider Anthropic), in Claude Code
