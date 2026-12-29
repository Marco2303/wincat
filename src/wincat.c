/*
 * wincat - a Windows command-line tool for reviewing one or more text files
 *          in the console, with syntax highlighting for C, C++, Python,
 *          JavaScript, Rust, PowerShell, batch (.bat / .cmd), C#, Go, HTML,
 *          CSS and PHP sources.
 *          The executable is distributed as cat.exe.
 *
 * Author:  Marco Tosti
 * AI used: Neutrino-2 (model neutrino-2, provider neutrino), in the OpenCode harness
 *          Claude Opus 5.5 (model claude-opus-5-5, provider Anthropic), in Claude Code
 *
 * License: MIT (see the LICENSE file)
 *
 * Build:   make                  (MSYS2 / any POSIX make, see Makefile)
 *          build.cmd             (plain cmd, gcc in PATH)
 * Usage:   cat [OPTION]... FILE...   (see "cat --help")
 *
 * Code, comments, documentation and all user-facing messages are in English.
 *
 * Overview:
 *   - Options are parsed Unix-style: short options can be combined ("-nE"),
 *     long options start with "--", "--" ends the options and "-" means
 *     standard input.
 *   - Every output byte of a file goes through emit(), so -T (show tabs) also
 *     works on highlighted sources.
 *   - Line-level options (-n, -b, -s, -E) are handled in print_stream(); the
 *     colorizers only see the line content, without its terminator.
 *   - Syntax highlighting uses the colors of the Visual Studio Code "Dark+"
 *     theme (256-color ANSI approximation). Languages are listed in the
 *     languages[] table (extension -> colorize function), so new ones can be
 *     added by appending entries.
 *   - All file output goes through out_write(); with -l it is captured in
 *     memory and shown by a built-in pager modeled on Unix "less".
 *   - Wildcards in file names (*.c) are expanded by the program itself,
 *     because cmd and PowerShell pass them unexpanded.
 *   - On Windows the program turns on ENABLE_VIRTUAL_TERMINAL_PROCESSING so
 *     that both PowerShell and cmd interpret the ANSI color codes.
 *   - The executable is self-contained: no external files are needed.
 */

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <stdarg.h>

#ifdef _WIN32
#include <windows.h>
#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif
#else
#include <unistd.h>
#include <strings.h>
#define _stricmp strcasecmp
#define _strnicmp strncasecmp
#endif

/* Version information (Semantic Versioning, see CHANGELOG.md). */
#define PROGRAM_NAME    "cat"
#define PACKAGE_NAME    "wincat"
#define WINCAT_VERSION  "1.11.0"
#define PROJECT_URL     "https://github.com/Marco2303/wincat"

/* Exit codes. */
enum {
    EXIT_OK         = 0,
    EXIT_USAGE      = 1, /* invalid option or argument */
    EXIT_OPEN_ERROR = 2, /* at least one file could not be opened */
    EXIT_READ_ERROR = 3  /* read error on at least one file */
};

/* When to use colors (--color=WHEN). */
enum ColorMode { COLOR_AUTO, COLOR_ALWAYS, COLOR_NEVER };

/* Command-line options. */
static struct {
    int number;          /* -n: number all output lines */
    int number_nonblank; /* -b: number non-empty lines (overrides -n) */
    int squeeze_blank;   /* -s: collapse runs of empty lines into one */
    int show_ends;       /* -E: print '$' at the end of each line */
    int show_tabs;       /* -T: print TAB characters as "^I" */
    int no_header;       /* -q: no "--- Contents of ..." header */
    int pager;           /* -l: show the output in the interactive pager */
    enum ColorMode color;
} opt = { 0, 0, 0, 0, 0, 0, 0, COLOR_AUTO };

/*
 * Prints the full help text (Unix style) to standard output.
 */
static void print_help(void)
{
    printf(
"Usage: " PROGRAM_NAME " [OPTION]... FILE...\n"
"Print the contents of one or more FILEs to standard output, one after the\n"
"other, with syntax highlighting for C/C++ (.c, .h, .cpp, .cc, .cxx, .hpp),\n"
"Python (.py, .pyw, .pyi), JavaScript (.js, .mjs, .cjs), Rust (.rs),\n"
"PowerShell (.ps1, .psm1, .psd1), batch (.bat, .cmd), C# (.cs, .csx),\n"
"Go (.go), HTML (.html, .htm), CSS (.css) and PHP (.php, .phtml) sources.\n"
"Each file is preceded by a header line showing its path.\n"
"\n"
"When FILE is -, read standard input.\n"
"\n"
"Options:\n"
"  -A, --show-all           equivalent to -ET\n"
"  -b, --number-nonblank    number nonempty output lines, overrides -n\n"
"  -E, --show-ends          display $ at end of each line\n"
"  -l, --less               view the output in an interactive pager, like less\n"
"  -n, --number             number all output lines\n"
"  -q, --no-header          do not print the header line before each file\n"
"  -s, --squeeze-blank      suppress repeated empty output lines\n"
"  -T, --show-tabs          display TAB characters as ^I\n"
"      --color[=WHEN]       highlight syntax; WHEN is 'auto' (default),\n"
"                             'always' or 'never'; without WHEN, 'always'\n"
"  -h, --help               display this help and exit\n"
"  -V, --version            output version information and exit\n"
"\n"
"Short options can be combined (-nE is the same as -n -E); after --, every\n"
"argument is treated as a file name.\n"
"\n"
"FILE may contain the wildcards * (any characters) and ? (one character)\n"
"in its last component, as in *.c or src\\*.h: the matching files are shown\n"
"in alphabetical order. Wildcards are expanded by cat itself, so they work\n"
"in both cmd and PowerShell.\n"
"\n"
"With --color=auto, colors are used only when the output is a Windows\n"
"console (PowerShell or cmd); output to a file or a pipe is plain text.\n"
"\n"
"Pager (-l): scroll with j/k or the arrow keys (one line), Space/b or\n"
"PgDn/PgUp (one window), g/G (first/last line); search with /pattern\n"
"(forward) or ?pattern (backward), then n/N for the next/previous match;\n"
"h shows all the pager commands, q quits. With several files, each file\n"
"opens in a tab: Tab/Shift+Tab (or :n/:p) switch file, Alt+1..9 go to file\n"
"N, x closes the current file. When the output is not a console, -l is\n"
"ignored.\n"
"\n"
"Examples:\n"
"  " PROGRAM_NAME " main.c            show main.c with syntax highlighting\n"
"  " PROGRAM_NAME " -n a.c b.h        show a.c and b.h with line numbers\n"
"  " PROGRAM_NAME " -l -n main.c      browse main.c with line numbers\n"
"  " PROGRAM_NAME " -l *.c            browse all C sources, one tab per file\n"
"  " PROGRAM_NAME " *.c *.h           show all C sources and headers in the\n"
"                        current directory\n"
"  " PROGRAM_NAME " -qs notes.txt     show notes.txt without header and\n"
"                        without repeated empty lines\n"
"  " PROGRAM_NAME " --color=never x.c > out.txt\n"
"                        save x.c to out.txt without color codes\n"
"\n"
"Environment:\n"
"  NO_COLOR      if set, disables colors with --color=auto\n"
"\n"
"Exit status:\n"
"  0  all files were printed\n"
"  1  invalid option or argument\n"
"  2  at least one file could not be opened, or a pattern matched no file\n"
"  3  read error on at least one file\n"
"\n"
"Project home page: <" PROJECT_URL ">\n");
}

/*
 * Prints the version text (GNU style) to standard output.
 */
static void print_version(void)
{
    printf(
PROGRAM_NAME " (" PACKAGE_NAME ") " WINCAT_VERSION "\n"
"Copyright (c) 2026 Marco Tosti.\n"
"License MIT: <https://opensource.org/licenses/MIT>.\n"
"This is free software: you are free to change and redistribute it.\n"
"There is NO WARRANTY, to the extent permitted by law.\n"
"\n"
"Written by Marco Tosti.\n");
}

/*
 * Prints a usage error (Unix style) to standard error, with an optional
 * hint line (NULL for none) before the pointer to --help.
 */
static void usage_error(const char *message, const char *argument, const char *hint)
{
    fprintf(stderr, PROGRAM_NAME ": %s '%s'\n", message, argument);
    if (hint != NULL) {
        fprintf(stderr, "%s\n", hint);
    }
    fprintf(stderr, "Try '" PROGRAM_NAME " --help' for more information.\n");
}

/*
 * Turns on ANSI escape processing when standard output is a console.
 * Returns 1 if the console will interpret ANSI codes, 0 otherwise (output
 * redirected to a file or pipe, or a console too old to support them).
 *
 * On Windows, ENABLE_VIRTUAL_TERMINAL_PROCESSING works in both PowerShell and
 * cmd (Windows 10+); without it the classic console prints the escape codes
 * as garbage.
 */
static int enable_console_ansi(void)
{
#ifdef _WIN32
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    if (out == INVALID_HANDLE_VALUE || out == NULL || !GetConsoleMode(out, &mode)) {
        return 0;
    }
    if (mode & ENABLE_VIRTUAL_TERMINAL_PROCESSING) {
        return 1;
    }
    return SetConsoleMode(out, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING) ? 1 : 0;
#else
    return isatty(fileno(stdout));
#endif
}

/*
 * Decides once, at startup, whether ANSI color codes are written.
 *
 *   --color=never   -> 0
 *   --color=always  -> 1 (escape processing is enabled if stdout is a console)
 *   --color=auto:
 *     NO_COLOR set                               -> 0
 *     COMMTYPE = PowerShell / PowerShellCore / CMD -> 1 (forced, e.g. tests)
 *     otherwise                                  -> 1 only if stdout is a
 *                                                   console that accepts ANSI
 *
 * Note: PSModulePath and ComSpec cannot tell the shell apart, because they
 * are defined in every Windows process regardless of the parent shell.
 */
static int colors_enabled(enum ColorMode mode)
{
    if (mode == COLOR_NEVER) {
        return 0;
    }
    if (mode == COLOR_ALWAYS) {
        enable_console_ansi();
        return 1;
    }
    if (getenv("NO_COLOR") != NULL) {
        return 0;
    }
    const char *comtype = getenv("COMMTYPE");
    if (comtype != NULL &&
        (strcmp(comtype, "PowerShell") == 0 ||
         strcmp(comtype, "PowerShellCore") == 0 ||
         strcmp(comtype, "CMD") == 0)) {
        enable_console_ansi();
        return 1;
    }
    return enable_console_ansi();
}

/* Growable byte buffer (used for the pager capture and screen frames). */
typedef struct {
    char *data;
    size_t len;
    size_t cap;
} Buffer;

static void buf_write(Buffer *b, const char *s, size_t n)
{
    if (b->len + n > b->cap) {
        size_t cap = b->cap ? b->cap : 4096;
        while (cap < b->len + n) {
            cap *= 2;
        }
        char *data = realloc(b->data, cap);
        if (data == NULL) {
            return; /* out of memory: drop the output */
        }
        b->data = data;
        b->cap = cap;
    }
    memcpy(b->data + b->len, s, n);
    b->len += n;
}

static void buf_printf(Buffer *b, const char *format, ...)
{
    char tmp[512];
    va_list args;
    va_start(args, format);
    int n = vsnprintf(tmp, sizeof(tmp), format, args);
    va_end(args);
    if (n > 0) {
        buf_write(b, tmp, (size_t)n < sizeof(tmp) ? (size_t)n : sizeof(tmp) - 1);
    }
}

/*
 * Destination of the printed files: standard output, or, in pager mode, a
 * memory buffer per file; the pager shows them, one tab per file, once all
 * files have been read.
 */
static Buffer capture;
static int capturing = 0;

/* A captured file, shown in the pager as a tab. */
typedef struct {
    char *title;  /* file name as given ("(standard input)" for -) */
    char *text;   /* captured output (may be NULL when empty) */
    size_t len;
} PagerDoc;

static PagerDoc *docs = NULL;
static int doc_count = 0;

/* Stores the current capture as a new pager document. */
static void capture_finish(const char *title)
{
    PagerDoc *grown = realloc(docs, (size_t)(doc_count + 1) * sizeof(*docs));
    char *copy = malloc(strlen(title) + 1);
    if (grown == NULL || copy == NULL) {
        free(copy);
        docs = grown != NULL ? grown : docs;
        free(capture.data);
    } else {
        strcpy(copy, title);
        docs = grown;
        docs[doc_count].title = copy;
        docs[doc_count].text = capture.data;
        docs[doc_count].len = capture.len;
        doc_count++;
    }
    memset(&capture, 0, sizeof(capture));
}

static void out_write(const char *s, size_t n)
{
    if (capturing) {
        buf_write(&capture, s, n);
    } else {
        fwrite(s, 1, n, stdout);
    }
}

static void out_char(char c)
{
    out_write(&c, 1);
}

static void out_printf(const char *format, ...)
{
    char tmp[512];
    va_list args;
    va_start(args, format);
    int n = vsnprintf(tmp, sizeof(tmp), format, args);
    va_end(args);
    if (n > 0) {
        out_write(tmp, (size_t)n < sizeof(tmp) ? (size_t)n : sizeof(tmp) - 1);
    }
}

/*
 * Writes n bytes of file content to the output. With -T, TAB
 * characters are written as "^I". All file content goes through here.
 */
static void emit(const char *s, size_t n)
{
    if (!opt.show_tabs) {
        out_write(s, n);
        return;
    }
    size_t start = 0;
    for (size_t i = 0; i < n; i++) {
        if (s[i] == '\t') {
            out_write(s + start, i - start);
            out_write("^I", 2);
            start = i + 1;
        }
    }
    out_write(s + start, n - start);
}

/*
 * Prints a single token in the given 256-color ANSI color (when colored is
 * non-zero). Empty tokens print nothing.
 */
static void print_token(int colored, int color, const char *token, size_t len)
{
    if (len == 0) {
        return;
    }
    if (colored) {
        out_printf("\x1b[38;5;%dm", color);
    }
    emit(token, len);
    if (colored) {
        out_write("\x1b[0m", 4);
    }
}


/*
 * Palette: closest 256-color ANSI matches of the VS Code "Dark+" theme
 * (the default dark theme). The original RGB color is noted next to each.
 */
enum {
    COL_CONTROL  = 175, /* #C586C0  if, for, return, #include, #define  */
    COL_KEYWORD  = 74,  /* #569CD6  int, const, struct, static, true    */
    COL_TYPE     = 79,  /* #4EC9B0  size_t, FILE, uint32_t, std         */
    COL_CONSTANT = 75,  /* #4FC1FF  NULL, EOF, UPPER_CASE macros        */
    COL_FUNCTION = 187, /* #DCDCAA  identifier followed by '('          */
    COL_VARIABLE = 117, /* #9CDCFE  other identifiers                   */
    COL_STRING   = 174, /* #CE9178  "text", 'c', <header.h>             */
    COL_ESCAPE   = 180, /* #D7BA7D  \n, \", \x1b inside literals        */
    COL_NUMBER   = 151, /* #B5CEA8  42, 0x1F, 3.14f                     */
    COL_COMMENT  = 65,  /* #6A9955  comments                            */
    COL_PUNCT    = 252, /* #D4D4D4  operators and punctuation           */
    COL_REGEX    = 167, /* #D16969  regular expressions (JavaScript)    */
    COL_TAG      = 244, /* #808080  HTML tag brackets < > </ />         */
    COL_SELECTOR = 180  /* #D7BA7D  CSS selectors (.class, #id, tag)    */
};

/* Control-flow keywords (purple in Dark+). */
static const char *const c_control[] = {
    "if", "else", "while", "for", "do", "switch", "case", "default",
    "break", "continue", "return", "goto", "try", "catch", "throw"
};

/* Storage, type and other language keywords (blue in Dark+). */
static const char *const c_keywords[] = {
    "auto", "bool", "char", "class", "const", "constexpr", "decltype",
    "delete", "double", "enum", "explicit", "extern", "false", "final",
    "float", "friend", "inline", "int", "long", "mutable", "namespace",
    "new", "noexcept", "nullptr", "operator", "override", "private",
    "protected", "public", "register", "restrict", "short", "signed",
    "sizeof", "static", "static_assert", "struct", "template", "this",
    "true", "typedef", "typename", "union", "unsigned", "using",
    "virtual", "void", "volatile", "wchar_t", "_Bool"
};

/* Common library and Windows types (teal in Dark+). */
static const char *const c_types[] = {
    "size_t", "ssize_t", "ptrdiff_t", "FILE", "va_list",
    "int8_t", "int16_t", "int32_t", "int64_t",
    "uint8_t", "uint16_t", "uint32_t", "uint64_t", "intptr_t", "uintptr_t",
    "std", "string", "vector", "map", "set", "list", "deque",
    "unordered_map", "unique_ptr", "shared_ptr",
    "HANDLE", "DWORD", "WORD", "BYTE", "BOOL"
};

/* Returns 1 if the n-character word s is in the list. */
static int word_in(const char *const *list, size_t count, const char *s, size_t n)
{
    for (size_t k = 0; k < count; k++) {
        if (strlen(list[k]) == n && strncmp(list[k], s, n) == 0) {
            return 1;
        }
    }
    return 0;
}

#define WORD_IN(list, s, n) word_in((list), sizeof(list) / sizeof((list)[0]), (s), (n))

/* Returns 1 for UPPER_CASE names (macros and constants such as NULL, EOF). */
static int is_constant_name(const char *s, size_t n)
{
    int has_upper = 0;
    if (n < 2) {
        return 0;
    }
    for (size_t k = 0; k < n; k++) {
        if (islower((unsigned char)s[k])) {
            return 0;
        }
        if (isupper((unsigned char)s[k])) {
            has_upper = 1;
        }
    }
    return has_upper;
}

/*
 * Prints a string or char literal that starts at line[*i] (the opening quote).
 * Escape sequences get their own color. Stops after the closing quote or at
 * the end of the line, and advances *i past what was printed.
 */
static void print_literal(const char *line, size_t len, size_t *i, int colored)
{
    char quote = line[*i];
    size_t start = *i;
    size_t j = *i + 1;

    while (j < len && line[j] != quote) {
        if (line[j] == '\\' && j + 1 < len) {
            print_token(colored, COL_STRING, line + start, j - start);
            size_t esc = j;
            j += 2;
            if (line[j - 1] == 'x') {
                while (j < len && isxdigit((unsigned char)line[j])) {
                    j++;
                }
            } else if (line[j - 1] >= '0' && line[j - 1] <= '7') {
                while (j < len && j - esc < 4 && line[j] >= '0' && line[j] <= '7') {
                    j++;
                }
            }
            print_token(colored, COL_ESCAPE, line + esc, j - esc);
            start = j;
        } else {
            j++;
        }
    }
    if (j < len) {
        j++; /* Include the closing quote. */
    }
    print_token(colored, COL_STRING, line + start, j - start);
    *i = j;
}

/*
 * Prints a block comment starting at line[*i]; scanning for the closing
 * star-slash begins at line[*i + skip] (skip = 2 right after the opening).
 * Returns 1 if the comment is closed on this line, 0 if it continues.
 */
static int print_block_comment(const char *line, size_t len, size_t *i,
                               size_t skip, int colored)
{
    size_t start = *i;
    size_t j = *i + skip;

    while (j + 1 < len && !(line[j] == '*' && line[j + 1] == '/')) {
        j++;
    }
    if (j + 1 < len) {
        j += 2;
        print_token(colored, COL_COMMENT, line + start, j - start);
        *i = j;
        return 1;
    }
    print_token(colored, COL_COMMENT, line + start, len - start);
    *i = len;
    return 0;
}

/*
 * Colors a C/C++ source line following the VS Code Dark+ theme.
 *
 * Only an open block comment is carried over from one line to the next;
 * strings and char literals end at the end of the line. Whitespace
 * (indentation) and the line terminator are printed without escape codes.
 */
/* Set while a C block comment is still open at the end of a line. */
static int in_block_comment = 0;

/* Resets the C colorizer state before a new file is printed. */
static void colorize_c_reset(void)
{
    in_block_comment = 0;
}

static void colorize_c(const char *line, size_t len, int colored)
{

    /* Strip the line terminator: it is printed plain at the end. */
    size_t eol = len;
    while (eol > 0 && (line[eol - 1] == '\n' || line[eol - 1] == '\r')) {
        eol--;
    }
    const char *terminator = line + eol;
    size_t terminator_len = len - eol;
    len = eol;

    size_t i = 0;
    int at_line_start = 1; /* Only whitespace seen so far. */
    int after_include = 0; /* A <header> may follow. */

    if (in_block_comment) {
        in_block_comment = !print_block_comment(line, len, &i, 0, colored);
        at_line_start = 0;
    }

    while (i < len) {
        char c = line[i];

        /* Whitespace (indentation). */
        if (c == ' ' || c == '\t') {
            emit(&c, 1);
            i++;
            continue;
        }

        /* Line comment: color to the end of the line. */
        if (c == '/' && i + 1 < len && line[i + 1] == '/') {
            print_token(colored, COL_COMMENT, line + i, len - i);
            break;
        }

        /* Block comment: may continue on the next lines. */
        if (c == '/' && i + 1 < len && line[i + 1] == '*') {
            in_block_comment = !print_block_comment(line, len, &i, 2, colored);
            at_line_start = 0;
            continue;
        }

        /* Preprocessor directive: '#' plus its name, e.g. "#include". */
        if (c == '#' && at_line_start) {
            size_t start = i++;
            while (i < len && (line[i] == ' ' || line[i] == '\t')) {
                i++;
            }
            size_t word = i;
            while (i < len && (isalnum((unsigned char)line[i]) || line[i] == '_')) {
                i++;
            }
            after_include = (i - word == 7 && strncmp(line + word, "include", 7) == 0);
            print_token(colored, COL_CONTROL, line + start, i - start);
            at_line_start = 0;
            continue;
        }
        at_line_start = 0;

        /* Header name after #include: <stdio.h>. */
        if (c == '<' && after_include) {
            size_t start = i;
            while (i < len && line[i] != '>') {
                i++;
            }
            if (i < len) {
                i++;
            }
            print_token(colored, COL_STRING, line + start, i - start);
            after_include = 0;
            continue;
        }

        /* String or char literal. */
        if (c == '"' || c == '\'') {
            print_literal(line, len, &i, colored);
            continue;
        }

        /* Identifier: keyword, type, constant, function or variable. */
        if (isalpha((unsigned char)c) || c == '_') {
            size_t start = i;
            while (i < len && (isalnum((unsigned char)line[i]) || line[i] == '_')) {
                i++;
            }
            size_t n = i - start;
            int color;
            if (WORD_IN(c_control, line + start, n)) {
                color = COL_CONTROL;
            } else if (WORD_IN(c_keywords, line + start, n)) {
                color = COL_KEYWORD;
            } else if (WORD_IN(c_types, line + start, n)) {
                color = COL_TYPE;
            } else if (is_constant_name(line + start, n)) {
                color = COL_CONSTANT;
            } else {
                size_t k = i;
                while (k < len && (line[k] == ' ' || line[k] == '\t')) {
                    k++;
                }
                color = (k < len && line[k] == '(') ? COL_FUNCTION : COL_VARIABLE;
            }
            print_token(colored, color, line + start, n);
            continue;
        }

        /* Number: 42, 0x1F, 3.14f, .5, 1e-3. */
        if (isdigit((unsigned char)c) ||
            (c == '.' && i + 1 < len && isdigit((unsigned char)line[i + 1]))) {
            size_t start = i;
            while (i < len) {
                char d = line[i];
                if (isalnum((unsigned char)d) || d == '.') {
                    i++;
                } else if ((d == '+' || d == '-') &&
                           (line[i - 1] == 'e' || line[i - 1] == 'E') &&
                           !(i - start > 1 && (line[start + 1] == 'x' || line[start + 1] == 'X'))) {
                    i++;
                } else {
                    break;
                }
            }
            print_token(colored, COL_NUMBER, line + start, i - start);
            continue;
        }

        /* Run of operators / punctuation, stopping before comments and literals. */
        {
            size_t start = i;
            while (i < len) {
                char d = line[i];
                if (d == ' ' || d == '\t' || d == '"' || d == '\'' || d == '_' ||
                    isalnum((unsigned char)d) || !ispunct((unsigned char)d)) {
                    break;
                }
                if (d == '/' && i + 1 < len && (line[i + 1] == '/' || line[i + 1] == '*')) {
                    break;
                }
                i++;
            }
            if (i == start) {
                i++; /* Any other byte (e.g. UTF-8): print it as is. */
                emit(line + start, 1);
                continue;
            }
            print_token(colored, COL_PUNCT, line + start, i - start);
        }
    }

    emit(terminator, terminator_len);
}

/* ------------------------------------------------------------------------
 * Python (.py, .pyw, .pyi)
 *
 * Same palette as C, mapped the way VS Code Dark+ colors Python:
 *   - control flow and imports (if, for, return, import, from...) purple;
 *   - other keywords and the constants True / False / None, self, cls blue;
 *   - built-in types and exceptions (int, str, list, ValueError...) and the
 *     name after "class" teal;
 *   - the name after "def", calls and decorators (@name) yellow;
 *   - strings in all their forms: '...', "...", '''...''' and """...""" over
 *     several lines, with the prefixes r, b, u, f and their combinations;
 *     escape sequences (not in raw strings), and in f-strings the {...}
 *     replacement fields, get their own colors;
 *   - comments (#...) green, numbers (1_000, 0xFF, 1e-3, 2j) light green.
 * Only an open triple-quoted string is carried over to the next line.
 * ---------------------------------------------------------------------- */

/* Control flow and imports (purple in Dark+). */
static const char *const py_control[] = {
    "if", "elif", "else", "for", "while", "break", "continue", "return",
    "try", "except", "finally", "raise", "with", "yield", "import", "from",
    "as", "pass", "assert", "await"
};

/* Other keywords and language constants (blue in Dark+). */
static const char *const py_keywords[] = {
    "def", "class", "lambda", "global", "nonlocal", "del", "and", "or",
    "not", "in", "is", "async", "True", "False", "None", "self", "cls"
};

/* Built-in types and exceptions (teal in Dark+). */
static const char *const py_types[] = {
    "int", "float", "complex", "str", "bytes", "bytearray", "bool", "list",
    "tuple", "dict", "set", "frozenset", "object", "type", "range",
    "memoryview", "slice", "property", "staticmethod", "classmethod",
    "super", "Exception", "BaseException", "ArithmeticError",
    "AssertionError", "AttributeError", "EOFError", "ImportError",
    "ModuleNotFoundError", "IndexError", "KeyError", "KeyboardInterrupt",
    "LookupError", "MemoryError", "NameError", "NotImplementedError",
    "OSError", "IOError", "FileNotFoundError", "PermissionError",
    "OverflowError", "RecursionError", "RuntimeError", "StopIteration",
    "SyntaxError", "SystemExit", "TypeError", "UnicodeError",
    "UnicodeDecodeError", "UnicodeEncodeError", "ValueError",
    "ZeroDivisionError", "TimeoutError", "Warning", "DeprecationWarning"
};

/* A string being printed; kept across lines for triple-quoted strings. */
typedef struct {
    char quote;   /* ' or ", 0 when no string is open */
    int triple;   /* opened with ''' or """ */
    int raw;      /* r prefix: backslashes are not escapes */
    int format;   /* f prefix: {...} are replacement fields */
} PyString;

static PyString py_open_string; /* open triple-quoted string, if any */
static int py_expect;           /* name expected after def / class */

static void colorize_py_reset(void)
{
    memset(&py_open_string, 0, sizeof(py_open_string));
    py_expect = 0;
}

/*
 * Prints the body of a string from line[*i] (just after the opening quotes,
 * or the start of a line inside a triple-quoted string) up to and including
 * the closing quotes. Returns 1 if the string was closed on this line.
 */
static int print_py_string(const char *line, size_t len, size_t *i,
                           const PyString *str, int colored)
{
    size_t start = *i;
    size_t j = *i;
    size_t close_len = str->triple ? 3 : 1;

    while (j < len) {
        char c = line[j];

        /* Closing quote(s). */
        if (c == str->quote &&
            (!str->triple || (j + 2 < len && line[j + 1] == c && line[j + 2] == c))) {
            j += close_len;
            print_token(colored, COL_STRING, line + start, j - start);
            *i = j;
            return 1;
        }

        /* Escape sequence (not in raw strings). */
        if (c == '\\' && !str->raw && j + 1 < len) {
            print_token(colored, COL_STRING, line + start, j - start);
            size_t esc = j;
            j += 2;
            char kind = line[j - 1];
            if (kind == 'x') {
                for (int k = 0; k < 2 && j < len && isxdigit((unsigned char)line[j]); k++) {
                    j++;
                }
            } else if (kind == 'u' || kind == 'U') {
                int digits = kind == 'u' ? 4 : 8;
                for (int k = 0; k < digits && j < len && isxdigit((unsigned char)line[j]); k++) {
                    j++;
                }
            } else if (kind == 'N' && j < len && line[j] == '{') {
                while (j < len && line[j] != '}') {
                    j++;
                }
                if (j < len) {
                    j++;
                }
            } else if (kind >= '0' && kind <= '7') {
                while (j < len && j - esc < 4 && line[j] >= '0' && line[j] <= '7') {
                    j++;
                }
            }
            print_token(colored, COL_ESCAPE, line + esc, j - esc);
            start = j;
            continue;
        }

        /* f-strings: {{ and }} are escapes, {expression} a field. */
        if (str->format && (c == '{' || c == '}')) {
            print_token(colored, COL_STRING, line + start, j - start);
            if (j + 1 < len && line[j + 1] == c) {
                print_token(colored, COL_ESCAPE, line + j, 2);
                j += 2;
            } else if (c == '{') {
                size_t field = j + 1;
                int depth = 1;
                size_t k = field;
                while (k < len && depth > 0) {
                    if (line[k] == '{') {
                        depth++;
                    } else if (line[k] == '}') {
                        depth--;
                    } else if (line[k] == str->quote) {
                        break; /* unterminated field: the string ends here */
                    }
                    if (depth > 0) {
                        k++;
                    }
                }
                print_token(colored, COL_KEYWORD, line + j, 1);
                print_token(colored, COL_VARIABLE, line + field, k - field);
                j = k;
                if (j < len && line[j] == '}') {
                    print_token(colored, COL_KEYWORD, line + j, 1);
                    j++;
                }
            } else {
                print_token(colored, COL_STRING, line + j, 1); /* stray } */
                j++;
            }
            start = j;
            continue;
        }
        j++;
    }

    /* End of line: a single-quoted string ends here, a triple one goes on. */
    print_token(colored, COL_STRING, line + start, len - start);
    *i = len;
    return 0;
}

/* Returns the length of a string prefix (r, b, f, u, rb, br, fr, rf) that
   starts at line[i] and is followed by a quote, or 0. */
static size_t py_string_prefix(const char *line, size_t len, size_t i)
{
    size_t n = 0;
    while (n < 2 && i + n < len && strchr("rRbBfFuU", line[i + n]) != NULL) {
        n++;
    }
    if (n == 0 || i + n >= len || (line[i + n] != '\'' && line[i + n] != '"')) {
        return 0;
    }
    if (n == 2) {
        char a = (char)tolower((unsigned char)line[i]);
        char b = (char)tolower((unsigned char)line[i + 1]);
        int valid = (a == 'r' && (b == 'b' || b == 'f')) ||
                    (b == 'r' && (a == 'b' || a == 'f'));
        if (!valid) {
            return 0;
        }
    }
    return n;
}

static void colorize_py(const char *line, size_t len, int colored)
{
    size_t i = 0;
    int at_line_start = 1; /* only whitespace seen so far */

    /* Continue a triple-quoted string opened on a previous line. */
    if (py_open_string.quote != 0) {
        if (print_py_string(line, len, &i, &py_open_string, colored)) {
            py_open_string.quote = 0;
        }
        at_line_start = 0;
    }

    while (i < len) {
        char c = line[i];

        if (c == ' ' || c == '\t') {
            emit(&c, 1);
            i++;
            continue;
        }

        /* Comment: to the end of the line. */
        if (c == '#') {
            print_token(colored, COL_COMMENT, line + i, len - i);
            break;
        }

        /* Decorator: @name or @module.name at the start of a line. */
        if (c == '@' && at_line_start) {
            size_t start = i++;
            while (i < len && (isalnum((unsigned char)line[i]) || line[i] == '_' || line[i] == '.')) {
                i++;
            }
            print_token(colored, COL_FUNCTION, line + start, i - start);
            at_line_start = 0;
            continue;
        }
        int first_word = at_line_start;
        at_line_start = 0;

        /* String, with an optional prefix such as r, b, f or rb. */
        size_t prefix = (c == '\'' || c == '"') ? 0 : py_string_prefix(line, len, i);
        if (c == '\'' || c == '"' || prefix > 0) {
            PyString str;
            memset(&str, 0, sizeof(str));
            for (size_t k = 0; k < prefix; k++) {
                char p = (char)tolower((unsigned char)line[i + k]);
                str.raw |= (p == 'r');
                str.format |= (p == 'f');
            }
            size_t q = i + prefix;
            str.quote = line[q];
            str.triple = (q + 2 < len && line[q + 1] == str.quote && line[q + 2] == str.quote);
            size_t open_len = str.triple ? 3 : 1;
            print_token(colored, COL_KEYWORD, line + i, prefix); /* prefix in blue */
            print_token(colored, COL_STRING, line + q, open_len);
            i = q + open_len;
            if (!print_py_string(line, len, &i, &str, colored) && str.triple) {
                py_open_string = str;
            }
            continue;
        }

        /* Identifier. */
        if (isalpha((unsigned char)c) || c == '_' || (unsigned char)c >= 0x80) {
            size_t start = i;
            while (i < len && (isalnum((unsigned char)line[i]) || line[i] == '_' ||
                               (unsigned char)line[i] >= 0x80)) {
                i++;
            }
            size_t n = i - start;
            const char *w = line + start;
            size_t k = i;
            while (k < len && (line[k] == ' ' || line[k] == '\t')) {
                k++;
            }
            char next = k < len ? line[k] : '\0';

            int color;
            if (py_expect == 'd') {
                color = COL_FUNCTION;  /* def name */
            } else if (py_expect == 'c') {
                color = COL_TYPE;      /* class Name */
            } else if (WORD_IN(py_control, w, n)) {
                color = COL_CONTROL;
            } else if (first_word && ((n == 5 && strncmp(w, "match", 5) == 0) ||
                                      (n == 4 && strncmp(w, "case", 4) == 0)) &&
                       next != '\0' && next != '(' && next != '=' && next != '.' &&
                       next != ':' && next != ',' && next != ')') {
                color = COL_CONTROL;   /* soft keywords match / case */
            } else if (WORD_IN(py_keywords, w, n)) {
                color = COL_KEYWORD;
            } else if (WORD_IN(py_types, w, n)) {
                color = COL_TYPE;
            } else if (next == '(') {
                color = COL_FUNCTION;
            } else if (is_constant_name(w, n)) {
                color = COL_CONSTANT;
            } else {
                color = COL_VARIABLE;
            }
            py_expect = 0;
            if (n == 3 && strncmp(w, "def", 3) == 0) {
                py_expect = 'd';
            } else if (n == 5 && strncmp(w, "class", 5) == 0) {
                py_expect = 'c';
            }
            print_token(colored, color, w, n);
            continue;
        }
        py_expect = 0;

        /* Number: 42, 1_000, 0xFF, 0b101, 0o17, 3.14, .5, 1e-3, 2j. */
        if (isdigit((unsigned char)c) ||
            (c == '.' && i + 1 < len && isdigit((unsigned char)line[i + 1]))) {
            size_t start = i;
            int hex = (c == '0' && i + 1 < len && (line[i + 1] == 'x' || line[i + 1] == 'X'));
            while (i < len) {
                char d = line[i];
                if (isalnum((unsigned char)d) || d == '.' || d == '_') {
                    i++;
                } else if ((d == '+' || d == '-') && !hex &&
                           (line[i - 1] == 'e' || line[i - 1] == 'E')) {
                    i++;
                } else {
                    break;
                }
            }
            print_token(colored, COL_NUMBER, line + start, i - start);
            continue;
        }

        /* Run of operators and punctuation. */
        {
            size_t start = i;
            while (i < len) {
                char d = line[i];
                if (d == ' ' || d == '\t' || d == '"' || d == '\'' || d == '#' ||
                    d == '_' || isalnum((unsigned char)d) || !ispunct((unsigned char)d)) {
                    break;
                }
                i++;
            }
            if (i == start) {
                emit(line + i, 1); /* any other byte: print it as is */
                i++;
                continue;
            }
            print_token(colored, COL_PUNCT, line + start, i - start);
        }
    }
}

/* ------------------------------------------------------------------------
 * JavaScript (.js, .mjs, .cjs)
 *
 * Same palette, mapped the way VS Code Dark+ colors JavaScript:
 *   - control flow, import / export, await / yield purple;
 *   - declarations and operators written as words (function, const, let,
 *     class, new, typeof...), this, null, undefined, true, false and the
 *     arrow => blue;
 *   - built-in objects (Object, Array, Promise, Math, JSON, console...),
 *     the name after "class", "extends" and "new" teal;
 *   - the name after "function" and calls yellow;
 *   - strings '...' and "..." with escapes; template literals `...` over
 *     several lines, with their ${...} expressions; regular expressions
 *     /.../flags in red; comments // and block comments (also multi-line).
 * An open block comment or template literal is carried to the next line.
 * ---------------------------------------------------------------------- */

/* Control flow, modules, await / yield (purple in Dark+). */
static const char *const js_control[] = {
    "if", "else", "for", "while", "do", "switch", "case", "default",
    "break", "continue", "return", "try", "catch", "finally", "throw",
    "import", "export", "from", "await", "yield"
};

/* Declarations, word operators and language constants (blue in Dark+). */
static const char *const js_keywords[] = {
    "function", "const", "let", "var", "class", "extends", "new", "delete",
    "typeof", "instanceof", "in", "of", "void", "this", "super", "null",
    "undefined", "true", "false", "async", "static", "get", "set",
    "debugger", "with", "NaN", "Infinity", "as"
};

/* Built-in objects and classes (teal in Dark+). */
static const char *const js_types[] = {
    "Object", "Array", "String", "Number", "Boolean", "BigInt", "Symbol",
    "Function", "Promise", "Map", "Set", "WeakMap", "WeakSet", "WeakRef",
    "Date", "RegExp", "Error", "TypeError", "RangeError", "SyntaxError",
    "ReferenceError", "EvalError", "URIError", "AggregateError", "JSON",
    "Math", "Reflect", "Proxy", "Intl", "ArrayBuffer", "DataView",
    "Uint8Array", "Int8Array", "Uint16Array", "Int16Array", "Uint32Array",
    "Int32Array", "Float32Array", "Float64Array", "BigInt64Array",
    "BigUint64Array", "globalThis", "console"
};

/* Keywords after which a '/' starts a regular expression, not a division. */
static const char *const js_regex_after[] = {
    "return", "typeof", "instanceof", "in", "of", "new", "delete", "void",
    "throw", "case", "do", "else", "yield", "await"
};

static int js_in_block_comment; /* a block comment is still open */
static int js_in_template;      /* a template literal is still open */
static int js_expect;           /* 'f' after function, 't' after class/new */

static void colorize_js_reset(void)
{
    js_in_block_comment = 0;
    js_in_template = 0;
    js_expect = 0;
}

/* Prints a '...' or "..." string starting at the quote line[*i]. */
static void print_js_string(const char *line, size_t len, size_t *i, int colored)
{
    char quote = line[*i];
    size_t start = *i;
    size_t j = *i + 1;
    while (j < len && line[j] != quote) {
        if (line[j] == '\\' && j + 1 < len) {
            print_token(colored, COL_STRING, line + start, j - start);
            size_t esc = j;
            j += 2;
            char kind = line[j - 1];
            if (kind == 'x') {
                for (int k = 0; k < 2 && j < len && isxdigit((unsigned char)line[j]); k++) {
                    j++;
                }
            } else if (kind == 'u' && j < len && line[j] == '{') {
                while (j < len && line[j] != '}') {
                    j++;
                }
                if (j < len) {
                    j++;
                }
            } else if (kind == 'u') {
                for (int k = 0; k < 4 && j < len && isxdigit((unsigned char)line[j]); k++) {
                    j++;
                }
            }
            print_token(colored, COL_ESCAPE, line + esc, j - esc);
            start = j;
        } else {
            j++;
        }
    }
    if (j < len) {
        j++; /* closing quote */
    }
    print_token(colored, COL_STRING, line + start, j - start);
    *i = j;
}

/*
 * Prints the body of a template literal from line[*i] (after the opening
 * backtick, or the start of a continuation line) up to and including the
 * closing backtick. ${...} expressions are shown with blue delimiters.
 * Returns 1 if the template was closed on this line.
 */
static int print_js_template(const char *line, size_t len, size_t *i, int colored)
{
    size_t start = *i;
    size_t j = *i;
    while (j < len) {
        char c = line[j];
        if (c == '`') {
            j++;
            print_token(colored, COL_STRING, line + start, j - start);
            *i = j;
            return 1;
        }
        if (c == '\\' && j + 1 < len) {
            print_token(colored, COL_STRING, line + start, j - start);
            print_token(colored, COL_ESCAPE, line + j, 2);
            j += 2;
            start = j;
            continue;
        }
        if (c == '$' && j + 1 < len && line[j + 1] == '{') {
            print_token(colored, COL_STRING, line + start, j - start);
            print_token(colored, COL_KEYWORD, line + j, 2);
            size_t expr = j + 2;
            size_t k = expr;
            int depth = 1;
            while (k < len) {
                if (line[k] == '{') {
                    depth++;
                } else if (line[k] == '}' && --depth == 0) {
                    break;
                }
                k++;
            }
            print_token(colored, COL_VARIABLE, line + expr, k - expr);
            j = k;
            if (j < len) {
                print_token(colored, COL_KEYWORD, line + j, 1);
                j++;
            }
            start = j;
            continue;
        }
        j++;
    }
    print_token(colored, COL_STRING, line + start, len - start);
    *i = len;
    return 0;
}

/*
 * Returns the length of a regular expression literal /.../flags starting
 * at line[i], or 0 if it does not end on this line.
 */
static size_t js_regex_length(const char *line, size_t len, size_t i)
{
    size_t j = i + 1;
    int in_class = 0;
    while (j < len) {
        char c = line[j];
        if (c == '\\') {
            j += 2;
            continue;
        }
        if (c == '[') {
            in_class = 1;
        } else if (c == ']') {
            in_class = 0;
        } else if (c == '/' && !in_class) {
            j++;
            while (j < len && isalpha((unsigned char)line[j])) {
                j++; /* flags: g, i, m, s, u, y, d, v */
            }
            return j - i;
        }
        j++;
    }
    return 0;
}

static void colorize_js(const char *line, size_t len, int colored)
{
    size_t i = 0;
    int regex_ok = 1; /* a '/' here would start a regular expression */

    if (js_in_block_comment) {
        js_in_block_comment = !print_block_comment(line, len, &i, 0, colored);
    } else if (js_in_template) {
        js_in_template = !print_js_template(line, len, &i, colored);
        regex_ok = 0;
    }

    /* Shebang (#!/usr/bin/env node) on the first line: a comment. */
    if (i == 0 && len >= 2 && line[0] == '#' && line[1] == '!') {
        print_token(colored, COL_COMMENT, line, len);
        return;
    }

    while (i < len) {
        char c = line[i];

        if (c == ' ' || c == '\t') {
            emit(&c, 1);
            i++;
            continue;
        }

        /* Comments. */
        if (c == '/' && i + 1 < len && line[i + 1] == '/') {
            print_token(colored, COL_COMMENT, line + i, len - i);
            break;
        }
        if (c == '/' && i + 1 < len && line[i + 1] == '*') {
            js_in_block_comment = !print_block_comment(line, len, &i, 2, colored);
            continue;
        }

        /* Regular expression literal. */
        if (c == '/' && regex_ok) {
            size_t n = js_regex_length(line, len, i);
            if (n > 0) {
                print_token(colored, COL_REGEX, line + i, n);
                i += n;
                regex_ok = 0;
                continue;
            }
        }

        /* Strings and template literals. */
        if (c == '"' || c == '\'') {
            print_js_string(line, len, &i, colored);
            regex_ok = 0;
            js_expect = 0;
            continue;
        }
        if (c == '`') {
            print_token(colored, COL_STRING, line + i, 1);
            i++;
            js_in_template = !print_js_template(line, len, &i, colored);
            regex_ok = 0;
            js_expect = 0;
            continue;
        }

        /* Identifier (also $name, _name and #private). */
        if (isalpha((unsigned char)c) || c == '_' || c == '$' || c == '#' ||
            (unsigned char)c >= 0x80) {
            size_t start = i++;
            while (i < len && (isalnum((unsigned char)line[i]) || line[i] == '_' ||
                               line[i] == '$' || (unsigned char)line[i] >= 0x80)) {
                i++;
            }
            size_t n = i - start;
            const char *w = line + start;
            size_t k = i;
            while (k < len && (line[k] == ' ' || line[k] == '\t')) {
                k++;
            }
            int call = (k < len && line[k] == '(');
            int member = (start > 0 && line[start - 1] == '.');

            int color;
            if (js_expect == 'f') {
                color = COL_FUNCTION;              /* function name */
            } else if (js_expect == 't' && !WORD_IN(js_keywords, w, n)) {
                color = COL_TYPE;                  /* class / extends / new Name */
            } else if (!member && WORD_IN(js_control, w, n)) {
                color = COL_CONTROL;
            } else if (!member && WORD_IN(js_keywords, w, n)) {
                color = COL_KEYWORD;
            } else if (!member && WORD_IN(js_types, w, n)) {
                color = COL_TYPE;
            } else if (call) {
                color = COL_FUNCTION;
            } else if (is_constant_name(w, n)) {
                color = COL_CONSTANT;
            } else {
                color = COL_VARIABLE;
            }

            js_expect = 0;
            if (!member) {
                if (n == 8 && strncmp(w, "function", 8) == 0) {
                    js_expect = 'f';
                } else if ((n == 5 && strncmp(w, "class", 5) == 0) ||
                           (n == 7 && strncmp(w, "extends", 7) == 0) ||
                           (n == 3 && strncmp(w, "new", 3) == 0)) {
                    js_expect = 't';
                }
            }
            regex_ok = !member && WORD_IN(js_regex_after, w, n);
            print_token(colored, color, w, n);
            continue;
        }

        /* Number: 42, 1_000, 0xFF, 0b101, 0o17, 3.14, .5, 1e-3, 10n. */
        if (isdigit((unsigned char)c) ||
            (c == '.' && i + 1 < len && isdigit((unsigned char)line[i + 1]))) {
            size_t start = i;
            int hex = (c == '0' && i + 1 < len && (line[i + 1] == 'x' || line[i + 1] == 'X'));
            while (i < len) {
                char d = line[i];
                if (isalnum((unsigned char)d) || d == '.' || d == '_') {
                    i++;
                } else if ((d == '+' || d == '-') && !hex &&
                           (line[i - 1] == 'e' || line[i - 1] == 'E')) {
                    i++;
                } else {
                    break;
                }
            }
            print_token(colored, COL_NUMBER, line + start, i - start);
            regex_ok = 0;
            js_expect = 0;
            continue;
        }

        /* Arrow function: => in blue. */
        if (c == '=' && i + 1 < len && line[i + 1] == '>') {
            print_token(colored, COL_KEYWORD, line + i, 2);
            i += 2;
            regex_ok = 1;
            js_expect = 0;
            continue;
        }

        /* Run of operators and punctuation. */
        {
            size_t start = i;
            while (i < len) {
                char d = line[i];
                if (d == ' ' || d == '\t' || d == '"' || d == '\'' || d == '`' ||
                    d == '_' || d == '$' || d == '#' || isalnum((unsigned char)d) ||
                    !ispunct((unsigned char)d)) {
                    break;
                }
                if (d == '/' && i > start) {
                    break; /* a comment or regex may start here */
                }
                if (d == '=' && i + 1 < len && line[i + 1] == '>' && i > start) {
                    break;
                }
                i++;
                if (d == '/') {
                    break;
                }
            }
            if (i == start) {
                emit(line + i, 1); /* any other byte: print it as is */
                i++;
                continue;
            }
            /* After ")" or "]" a '/' divides; after other punctuation it
               starts a regular expression. */
            char last = line[i - 1];
            regex_ok = (last != ')' && last != ']' && last != '/');
            if (last == '.') {
                regex_ok = 0;
            }
            js_expect = 0;
            print_token(colored, COL_PUNCT, line + start, i - start);
        }
    }
}

/* ------------------------------------------------------------------------
 * Rust (.rs)
 *
 * Same palette, mapped the way VS Code Dark+ colors Rust:
 *   - control flow (if, match, for, loop, return...) purple, and attributes
 *     #[...] / #![...] purple too, like C preprocessor directives;
 *   - other keywords (fn, let, mut, struct, impl, pub, use...), true /
 *     false, self and lifetimes ('a, 'static) blue;
 *   - primitive and standard types (i32, str, String, Vec, Option...),
 *     Self, Some / None / Ok / Err and every CamelCase name teal;
 *   - the name after "fn", calls and macros (println!, vec!) yellow;
 *   - strings "..." (also over several lines), byte and C strings b"..."
 *     c"...", raw strings r"..." r#"..."#, chars 'x' '\n' b'x', with
 *     escape sequences; numbers with suffixes (1_000u32, 2.5f64);
 *     comments // /// //! and nested block comments.
 * An open string or block comment is carried over to the next line.
 * ---------------------------------------------------------------------- */

/* Control flow (purple in Dark+). */
static const char *const rs_control[] = {
    "if", "else", "match", "for", "while", "loop", "break", "continue",
    "return", "in", "yield"
};

/* Other keywords (blue in Dark+). */
static const char *const rs_keywords[] = {
    "fn", "let", "mut", "const", "static", "struct", "enum", "trait",
    "impl", "type", "pub", "use", "mod", "crate", "super", "self", "where",
    "unsafe", "extern", "ref", "move", "dyn", "async", "await", "as",
    "true", "false", "union", "macro_rules"
};

/* Primitive and common standard types (teal in Dark+). */
static const char *const rs_types[] = {
    "i8", "i16", "i32", "i64", "i128", "isize", "u8", "u16", "u32", "u64",
    "u128", "usize", "f32", "f64", "bool", "char", "str"
};

static int rs_comment_depth; /* open (nested) block comments */
static int rs_string;        /* 0 none, 1 "..." string, 2 raw string open */
static int rs_raw_hashes;    /* number of # of the open raw string */
static int rs_expect;        /* 'f' after fn */

static void colorize_rs_reset(void)
{
    rs_comment_depth = 0;
    rs_string = 0;
    rs_raw_hashes = 0;
    rs_expect = 0;
}

/*
 * Prints a (possibly nested) block comment from line[*i]; rs_comment_depth
 * counts the comments still open, including the one starting here.
 */
static void print_rs_comment(const char *line, size_t len, size_t *i, int colored)
{
    size_t start = *i;
    size_t j = *i;
    while (j < len && rs_comment_depth > 0) {
        if (line[j] == '/' && j + 1 < len && line[j + 1] == '*') {
            rs_comment_depth++;
            j += 2;
        } else if (line[j] == '*' && j + 1 < len && line[j + 1] == '/') {
            rs_comment_depth--;
            j += 2;
        } else {
            j++;
        }
    }
    print_token(colored, COL_COMMENT, line + start, j - start);
    *i = j;
}

/* Prints an escape sequence starting at the backslash line[*j]. */
static void print_rs_escape(const char *line, size_t len, size_t *j, int colored)
{
    size_t esc = *j;
    size_t k = esc + 2;
    if (k > len) {
        k = len;
    }
    char kind = line[esc + 1 < len ? esc + 1 : esc];
    if (kind == 'x') {
        for (int n = 0; n < 2 && k < len && isxdigit((unsigned char)line[k]); n++) {
            k++;
        }
    } else if (kind == 'u' && k < len && line[k] == '{') {
        while (k < len && line[k] != '}') {
            k++;
        }
        if (k < len) {
            k++;
        }
    }
    print_token(colored, COL_ESCAPE, line + esc, k - esc);
    *j = k;
}

/*
 * Prints the body of a string from line[*i] up to and including its end:
 * '"' for a normal string, '"' followed by rs_raw_hashes '#' for a raw one.
 * Returns 1 if the string was closed on this line.
 */
static int print_rs_string(const char *line, size_t len, size_t *i, int raw, int colored)
{
    size_t start = *i;
    size_t j = *i;
    while (j < len) {
        if (line[j] == '"') {
            size_t h = 0;
            while (raw && h < (size_t)rs_raw_hashes && j + 1 + h < len && line[j + 1 + h] == '#') {
                h++;
            }
            if (!raw || h == (size_t)rs_raw_hashes) {
                j += 1 + h;
                print_token(colored, COL_STRING, line + start, j - start);
                *i = j;
                return 1;
            }
        }
        if (!raw && line[j] == '\\' && j + 1 < len) {
            print_token(colored, COL_STRING, line + start, j - start);
            print_rs_escape(line, len, &j, colored);
            start = j;
            continue;
        }
        j++;
    }
    print_token(colored, COL_STRING, line + start, len - start);
    *i = len;
    return 0;
}

/*
 * Length of a char literal starting at the quote line[i] ('x', '\n',
 * '\u{e8}', 'è'), or 0 if the quote starts a lifetime such as 'a.
 */
static size_t rs_char_length(const char *line, size_t len, size_t i)
{
    size_t j = i + 1;
    if (j >= len) {
        return 0;
    }
    if (line[j] == '\\') {
        j += 2;
        while (j < len && line[j] != '\'' && j - i < 12) {
            j++;
        }
        return (j < len && line[j] == '\'') ? j + 1 - i : 0;
    }
    /* One character (1 to 4 UTF-8 bytes) followed by the closing quote. */
    size_t n = 1;
    unsigned char c = (unsigned char)line[j];
    if (c >= 0xF0) {
        n = 4;
    } else if (c >= 0xE0) {
        n = 3;
    } else if (c >= 0xC0) {
        n = 2;
    }
    return (j + n < len && line[j + n] == '\'') ? n + 2 : 0;
}

static void colorize_rs(const char *line, size_t len, int colored)
{
    size_t i = 0;

    if (rs_comment_depth > 0) {
        print_rs_comment(line, len, &i, colored);
    } else if (rs_string != 0) {
        if (print_rs_string(line, len, &i, rs_string == 2, colored)) {
            rs_string = 0;
        }
    }

    while (i < len) {
        char c = line[i];

        if (c == ' ' || c == '\t') {
            emit(&c, 1);
            i++;
            continue;
        }

        /* Comments: //, ///, //! and nested block comments. */
        if (c == '/' && i + 1 < len && line[i + 1] == '/') {
            print_token(colored, COL_COMMENT, line + i, len - i);
            break;
        }
        if (c == '/' && i + 1 < len && line[i + 1] == '*') {
            rs_comment_depth = 1;
            size_t start = i;
            i += 2;
            print_token(colored, COL_COMMENT, line + start, 2);
            print_rs_comment(line, len, &i, colored);
            continue;
        }

        /* Attribute: #[...] or #![...], up to the matching bracket. */
        if (c == '#' && i + 1 < len && (line[i + 1] == '[' || line[i + 1] == '!')) {
            size_t start = i;
            size_t j = i + 1;
            if (line[j] == '!') {
                j++;
            }
            if (j < len && line[j] == '[') {
                int depth = 0;
                while (j < len) {
                    if (line[j] == '[') {
                        depth++;
                    } else if (line[j] == ']' && --depth == 0) {
                        j++;
                        break;
                    }
                    j++;
                }
                print_token(colored, COL_CONTROL, line + start, j - start);
                i = j;
                continue;
            }
        }

        /* String prefixes: b"..", c"..", r"..", r#".."#, br"..", b'x'. */
        {
            size_t p = i;
            int raw = 0;
            if (p < len && (line[p] == 'b' || line[p] == 'c')) {
                p++;
            }
            if (p < len && line[p] == 'r') {
                raw = 1;
                p++;
            }
            size_t hashes = 0;
            while (raw && p < len && line[p] == '#') {
                hashes++;
                p++;
            }
            int is_string = (p < len && line[p] == '"') && (p > i || c == '"');
            int is_byte_char = (c == 'b' && p == i + 1 && p < len && line[p] == '\'');
            if (is_string) {
                print_token(colored, COL_KEYWORD, line + i, p - i);  /* prefix */
                print_token(colored, COL_STRING, line + p, 1);       /* quote */
                i = p + 1;
                rs_raw_hashes = (int)hashes;
                if (!print_rs_string(line, len, &i, raw, colored)) {
                    rs_string = raw ? 2 : 1;
                }
                rs_expect = 0;
                continue;
            }
            if (is_byte_char) {
                size_t n = rs_char_length(line, len, p);
                if (n > 0) {
                    print_token(colored, COL_KEYWORD, line + i, 1);
                    size_t j = p;
                    size_t start = j;
                    if (line[j + 1] == '\\') {
                        print_token(colored, COL_STRING, line + j, 1);
                        j++;
                        print_rs_escape(line, len, &j, colored);
                        start = j;
                    }
                    print_token(colored, COL_STRING, line + start, p + n - start);
                    i = p + n;
                    continue;
                }
            }
        }

        /* Char literal or lifetime. */
        if (c == '\'') {
            size_t n = rs_char_length(line, len, i);
            if (n > 0) {
                size_t j = i;
                if (line[i + 1] == '\\') {
                    print_token(colored, COL_STRING, line + i, 1);
                    j = i + 1;
                    print_rs_escape(line, len, &j, colored);
                    print_token(colored, COL_STRING, line + j, i + n - j);
                } else {
                    print_token(colored, COL_STRING, line + i, n);
                }
                i += n;
                continue;
            }
            size_t start = i++;
            while (i < len && (isalnum((unsigned char)line[i]) || line[i] == '_')) {
                i++;
            }
            print_token(colored, COL_KEYWORD, line + start, i - start); /* 'a */
            continue;
        }

        /* Identifier, keyword, type or macro. */
        if (isalpha((unsigned char)c) || c == '_' || (unsigned char)c >= 0x80) {
            size_t start = i;
            while (i < len && (isalnum((unsigned char)line[i]) || line[i] == '_' ||
                               (unsigned char)line[i] >= 0x80)) {
                i++;
            }
            size_t n = i - start;
            const char *w = line + start;

            /* Raw identifier r#name: shown as a plain name. */
            if (n == 1 && w[0] == 'r' && i + 1 < len && line[i] == '#' &&
                (isalpha((unsigned char)line[i + 1]) || line[i + 1] == '_')) {
                i++;
                while (i < len && (isalnum((unsigned char)line[i]) || line[i] == '_')) {
                    i++;
                }
                print_token(colored, COL_VARIABLE, w, i - start);
                continue;
            }

            int is_macro = (i < len && line[i] == '!' && !(i + 1 < len && line[i + 1] == '='));
            size_t k = i;
            while (k < len && (line[k] == ' ' || line[k] == '\t')) {
                k++;
            }
            int call = (k < len && line[k] == '(');
            int generic_call = (k + 1 < len && line[k] == ':' && line[k + 1] == ':' &&
                                k + 2 < len && line[k + 2] == '<');

            int color;
            if (rs_expect == 'f') {
                color = COL_FUNCTION;
            } else if (is_macro) {
                color = COL_FUNCTION;
                i++; /* include the '!' */
                n++;
            } else if (WORD_IN(rs_control, w, n)) {
                color = COL_CONTROL;
            } else if (WORD_IN(rs_keywords, w, n)) {
                color = COL_KEYWORD;
            } else if (WORD_IN(rs_types, w, n)) {
                color = COL_TYPE;
            } else if (is_constant_name(w, n)) {
                color = COL_CONSTANT;
            } else if (isupper((unsigned char)w[0])) {
                color = COL_TYPE;     /* CamelCase: types, traits, variants */
            } else if (call || generic_call) {
                color = COL_FUNCTION;
            } else {
                color = COL_VARIABLE;
            }
            rs_expect = (n == 2 && strncmp(w, "fn", 2) == 0) ? 'f' : 0;
            print_token(colored, color, w, n);
            continue;
        }
        rs_expect = 0;

        /* Number: 42, 1_000u32, 0xFF_u8, 0b1010, 0o17, 2.5f64, 1e-3.
           "1..10" is a range: the dots are not part of the number. */
        if (isdigit((unsigned char)c)) {
            size_t start = i;
            int hex = (c == '0' && i + 1 < len && (line[i + 1] == 'x' || line[i + 1] == 'X'));
            int dot = 0;
            while (i < len) {
                char d = line[i];
                if (isalnum((unsigned char)d) || d == '_') {
                    i++;
                } else if (d == '.' && !dot && !hex && i + 1 < len &&
                           isdigit((unsigned char)line[i + 1])) {
                    dot = 1;
                    i++;
                } else if ((d == '+' || d == '-') && !hex &&
                           (line[i - 1] == 'e' || line[i - 1] == 'E')) {
                    i++;
                } else {
                    break;
                }
            }
            print_token(colored, COL_NUMBER, line + start, i - start);
            continue;
        }

        /* Run of operators and punctuation. */
        {
            size_t start = i;
            while (i < len) {
                char d = line[i];
                if (d == ' ' || d == '\t' || d == '"' || d == '\'' || d == '_' ||
                    d == '#' || isalnum((unsigned char)d) || !ispunct((unsigned char)d)) {
                    break;
                }
                if (d == '/' && i + 1 < len && (line[i + 1] == '/' || line[i + 1] == '*')) {
                    break;
                }
                i++;
            }
            if (i == start) {
                emit(line + i, 1); /* any other byte: print it as is */
                i++;
                continue;
            }
            print_token(colored, COL_PUNCT, line + start, i - start);
        }
    }
}

/* ------------------------------------------------------------------------
 * PowerShell (.ps1, .psm1, .psd1)
 *
 * Same palette, mapped the way VS Code Dark+ colors PowerShell. Keywords
 * and operators are case-insensitive, as in PowerShell itself:
 *   - control flow (if, foreach, switch, return, try, throw...) purple;
 *   - other keywords (function, param, begin, class...), $true / $false /
 *     $null and the operators -eq, -like, -match, -and, -f... blue;
 *   - variables ($name, $env:PATH, ${name}, $_, @splat) light blue, and
 *     inside "..." strings too, with $(...) subexpressions;
 *   - cmdlets (Verb-Noun such as Get-ChildItem), the name after
 *     "function" and method calls yellow;
 *   - type literals and attributes ([string], [System.IO.Path],
 *     [CmdletBinding()]) teal; parameters (-Path, -Recurse) bright blue;
 *   - strings '...' and "..." (also over several lines), here-strings
 *     @"..."@ and @'...'@, escapes `n `t ``; comments # and <# ... #>;
 *     numbers (42, 0xFF, 1.5, 10MB).
 * An open block comment, string or here-string goes on to the next line.
 * ---------------------------------------------------------------------- */

/* Control flow (purple in Dark+). */
static const char *const ps_control[] = {
    "if", "elseif", "else", "switch", "foreach", "for", "while", "do",
    "until", "break", "continue", "return", "try", "catch", "finally",
    "throw", "trap", "exit"
};

/* Other keywords (blue in Dark+). */
static const char *const ps_keywords[] = {
    "function", "filter", "param", "begin", "process", "end", "clean",
    "class", "enum", "using", "in", "data", "dynamicparam", "hidden",
    "static", "workflow", "configuration", "parallel", "sequence",
    "inlinescript"
};

/* Operators written as words, after the '-' (blue in Dark+). */
static const char *const ps_operators[] = {
    "eq", "ne", "gt", "ge", "lt", "le", "like", "notlike", "match",
    "notmatch", "contains", "notcontains", "in", "notin", "replace",
    "ieq", "ine", "igt", "ige", "ilt", "ile", "ilike", "inotlike",
    "imatch", "inotmatch", "icontains", "inotcontains", "iin", "inotin",
    "ireplace", "ceq", "cne", "cgt", "cge", "clt", "cle", "clike",
    "cnotlike", "cmatch", "cnotmatch", "ccontains", "cnotcontains", "cin",
    "cnotin", "creplace", "and", "or", "xor", "not", "band", "bor", "bxor",
    "bnot", "shl", "shr", "is", "isnot", "as", "split", "isplit", "csplit",
    "join", "f"
};

/* Like word_in(), but ignoring case (PowerShell keywords). */
static int word_in_ci(const char *const *list, size_t count, const char *s, size_t n)
{
    for (size_t k = 0; k < count; k++) {
        if (strlen(list[k]) != n) {
            continue;
        }
        size_t m = 0;
        while (m < n && tolower((unsigned char)s[m]) == list[k][m]) {
            m++;
        }
        if (m == n) {
            return 1;
        }
    }
    return 0;
}

#define WORD_IN_CI(list, s, n) word_in_ci((list), sizeof(list) / sizeof((list)[0]), (s), (n))

/* Keywords followed by the name of a function. */
static const char *const ps_function_words[] = { "function", "filter" };

static int ps_in_comment;  /* a <# ... #> comment is open */
static char ps_string;     /* open string: '"', '\'', 'H' (@"), 'h' (@'), 0 */
static int ps_expect;      /* 'f' after function / filter */

static void colorize_ps_reset(void)
{
    ps_in_comment = 0;
    ps_string = 0;
    ps_expect = 0;
}

static int ps_name_char(char c)
{
    return isalnum((unsigned char)c) || c == '_' || (unsigned char)c >= 0x80;
}

/* Length of the variable starting at the '$' or '@' line[i], or 0. */
static size_t ps_variable_length(const char *line, size_t len, size_t i)
{
    size_t j = i + 1;
    if (j >= len) {
        return 0;
    }
    if (line[i] == '$' && line[j] == '{') {        /* ${any name} */
        while (j < len && line[j] != '}') {
            j++;
        }
        return (j < len ? j + 1 : len) - i;
    }
    if (line[i] == '$' && strchr("_?$^", line[j]) != NULL &&
        !(line[j] == '_' && j + 1 < len && ps_name_char(line[j + 1]))) {
        return 2;                                   /* $_ $? $$ $^ */
    }
    if (!ps_name_char(line[j])) {
        return 0;
    }
    while (j < len && ps_name_char(line[j])) {
        j++;
    }
    /* Scope or drive: $env:PATH, $script:count. */
    if (j + 1 < len && line[j] == ':' && ps_name_char(line[j + 1])) {
        j++;
        while (j < len && ps_name_char(line[j])) {
            j++;
        }
    }
    return j - i;
}

/* Color of the variable line[i..i+n): $true, $false and $null are blue. */
static int ps_variable_color(const char *line, size_t i, size_t n)
{
    static const char *const constants[] = { "true", "false", "null" };
    return WORD_IN_CI(constants, line + i + 1, n - 1) ? COL_KEYWORD : COL_VARIABLE;
}

/*
 * Prints the body of a string from line[*i] up to and including its end.
 * kind: '\'' literal ('' is a quote), '"' expandable, 'h' / 'H' the same
 * as here-strings, which end only at a line starting with '@ or "@.
 * Expandable strings show `escapes, $variables and $(...) subexpressions.
 * Returns 1 if the string was closed on this line.
 */
static int print_ps_string(const char *line, size_t len, size_t *i, char kind, int colored)
{
    int here = (kind == 'h' || kind == 'H');
    int expand = (kind == '"' || kind == 'H');
    char quote = (kind == '\'' || kind == 'h') ? '\'' : '"';
    size_t start = *i;
    size_t j = *i;

    if (here && j == 0 && len >= 2 && line[0] == quote && line[1] == '@') {
        print_token(colored, COL_STRING, line, 2);
        *i = 2;
        return 1;
    }
    while (j < len) {
        char c = line[j];
        if (!here && c == quote) {
            if (j + 1 < len && line[j + 1] == quote) {  /* doubled quote */
                print_token(colored, COL_STRING, line + start, j - start);
                print_token(colored, COL_ESCAPE, line + j, 2);
                j += 2;
                start = j;
                continue;
            }
            j++;
            print_token(colored, COL_STRING, line + start, j - start);
            *i = j;
            return 1;
        }
        if (expand && c == '`' && j + 1 < len) {
            print_token(colored, COL_STRING, line + start, j - start);
            print_token(colored, COL_ESCAPE, line + j, 2);
            j += 2;
            start = j;
            continue;
        }
        if (expand && c == '$' && j + 1 < len && line[j + 1] == '(') {
            print_token(colored, COL_STRING, line + start, j - start);
            size_t k = j + 2;
            int depth = 1;
            while (k < len) {
                if (line[k] == '(') {
                    depth++;
                } else if (line[k] == ')' && --depth == 0) {
                    break;
                }
                k++;
            }
            print_token(colored, COL_KEYWORD, line + j, 2);
            print_token(colored, COL_VARIABLE, line + j + 2, k - j - 2);
            j = k;
            if (j < len) {
                print_token(colored, COL_KEYWORD, line + j, 1);
                j++;
            }
            start = j;
            continue;
        }
        if (expand && c == '$') {
            size_t n = ps_variable_length(line, len, j);
            if (n > 0) {
                print_token(colored, COL_STRING, line + start, j - start);
                print_token(colored, ps_variable_color(line, j, n), line + j, n);
                j += n;
                start = j;
                continue;
            }
        }
        j++;
    }
    print_token(colored, COL_STRING, line + start, len - start);
    *i = len;
    return 0;
}

static void colorize_ps(const char *line, size_t len, int colored)
{
    size_t i = 0;
    int type_ok = 1; /* a '[' here starts a type literal, not an index */

    if (ps_in_comment) {
        size_t j = 0;
        while (j + 1 < len && !(line[j] == '#' && line[j + 1] == '>')) {
            j++;
        }
        if (j + 1 < len) {
            j += 2;
            ps_in_comment = 0;
        } else {
            j = len;
        }
        print_token(colored, COL_COMMENT, line, j);
        i = j;
    } else if (ps_string != 0) {
        if (print_ps_string(line, len, &i, ps_string, colored)) {
            ps_string = 0;
        }
    }

    while (i < len) {
        char c = line[i];

        if (c == ' ' || c == '\t') {
            emit(&c, 1);
            i++;
            continue;
        }

        /* Block comment <# ... #> and line comment #. */
        if (c == '<' && i + 1 < len && line[i + 1] == '#') {
            size_t j = i + 2;
            while (j + 1 < len && !(line[j] == '#' && line[j + 1] == '>')) {
                j++;
            }
            if (j + 1 < len) {
                j += 2;
            } else {
                j = len;
                ps_in_comment = 1;
            }
            print_token(colored, COL_COMMENT, line + i, j - i);
            i = j;
            continue;
        }
        if (c == '#') {
            print_token(colored, COL_COMMENT, line + i, len - i);
            break;
        }

        /* Here-strings @" ... "@ and @' ... '@ (the opener ends the line). */
        if (c == '@' && i + 1 < len && (line[i + 1] == '"' || line[i + 1] == '\'')) {
            ps_string = line[i + 1] == '"' ? 'H' : 'h';
            print_token(colored, COL_STRING, line + i, len - i);
            break;
        }

        /* Strings. */
        if (c == '"' || c == '\'') {
            print_token(colored, COL_STRING, line + i, 1);
            i++;
            if (!print_ps_string(line, len, &i, c, colored)) {
                ps_string = c;
            }
            type_ok = 0;
            continue;
        }

        /* Variables: $name, ${name}, $env:PATH, $_, and @splat. */
        if (c == '$' || (c == '@' && i + 1 < len && ps_name_char(line[i + 1]))) {
            size_t n = ps_variable_length(line, len, i);
            if (n > 0) {
                print_token(colored, ps_variable_color(line, i, n), line + i, n);
                i += n;
                type_ok = 0;
                continue;
            }
        }

        /* Type literal or attribute: [string], [System.IO.Path], [Parameter(...)]. */
        if (c == '[' && type_ok) {
            size_t j = i + 1;
            if (j < len && (isalpha((unsigned char)line[j]) || line[j] == '_')) {
                while (j < len && (ps_name_char(line[j]) || line[j] == '.')) {
                    j++;
                }
                print_token(colored, COL_PUNCT, line + i, 1);
                print_token(colored, COL_TYPE, line + i + 1, j - i - 1);
                i = j;
                continue;
            }
        }

        /* Parameter (-Path) or word operator (-eq, -and, -f). */
        if (c == '-' && i + 1 < len && isalpha((unsigned char)line[i + 1]) &&
            (i == 0 || !ps_name_char(line[i - 1]))) {
            size_t j = i + 1;
            while (j < len && (ps_name_char(line[j]) || line[j] == '-')) {
                j++;
            }
            int op = WORD_IN_CI(ps_operators, line + i + 1, j - i - 1);
            print_token(colored, op ? COL_KEYWORD : COL_CONSTANT, line + i, j - i);
            i = j;
            type_ok = 1;
            continue;
        }

        /* Word: keyword, cmdlet (Verb-Noun), function, method or member. */
        if (isalpha((unsigned char)c) || c == '_' || (unsigned char)c >= 0x80) {
            size_t start = i;
            int cmdlet = 0;
            while (i < len && (ps_name_char(line[i]) ||
                               (line[i] == '-' && i + 1 < len && isalpha((unsigned char)line[i + 1])))) {
                if (line[i] == '-') {
                    cmdlet = 1;
                }
                i++;
            }
            size_t n = i - start;
            const char *w = line + start;
            int member = (start > 0 && line[start - 1] == '.');
            int call = (i < len && line[i] == '(');

            int color;
            if (ps_expect == 'f') {
                color = COL_FUNCTION;
            } else if (cmdlet) {
                color = COL_FUNCTION;
            } else if (member) {
                color = call ? COL_FUNCTION : COL_VARIABLE;
            } else if (WORD_IN_CI(ps_control, w, n)) {
                color = COL_CONTROL;
            } else if (WORD_IN_CI(ps_keywords, w, n)) {
                color = COL_KEYWORD;
            } else if (call) {
                color = COL_FUNCTION;
            } else {
                color = COL_PUNCT;     /* plain words, commands, arguments */
            }
            ps_expect = (!member && WORD_IN_CI(ps_function_words, w, n)) ? 'f' : 0;
            print_token(colored, color, w, n);
            type_ok = 0;
            continue;
        }
        ps_expect = 0;

        /* Number: 42, 0xFF, 1.5, 1e3, 10MB, 5l. */
        if (isdigit((unsigned char)c) ||
            (c == '.' && i + 1 < len && isdigit((unsigned char)line[i + 1]))) {
            size_t start = i;
            int dot = 0;
            while (i < len) {
                char d = line[i];
                if (isalnum((unsigned char)d)) {
                    i++;
                } else if (d == '.' && !dot && i + 1 < len && isdigit((unsigned char)line[i + 1])) {
                    dot = 1;
                    i++;
                } else {
                    break;
                }
            }
            print_token(colored, COL_NUMBER, line + start, i - start);
            type_ok = 0;
            continue;
        }

        /* Run of operators and punctuation. */
        {
            size_t start = i;
            while (i < len) {
                char d = line[i];
                if (d == ' ' || d == '\t' || d == '"' || d == '\'' || d == '$' ||
                    d == '#' || d == '_' || isalnum((unsigned char)d) ||
                    !ispunct((unsigned char)d)) {
                    break;
                }
                if ((d == '@' || d == '[' || d == '-' || d == '<') && i > start) {
                    break; /* may start a here-string, type, parameter, comment */
                }
                i++;
                if (d == '[' || d == '-' || d == '@') {
                    break;
                }
            }
            if (i == start) {
                emit(line + i, 1); /* any other byte: print it as is */
                i++;
                continue;
            }
            char last = line[i - 1];
            type_ok = (last != ')' && last != ']');
            print_token(colored, COL_PUNCT, line + start, i - start);
        }
    }
}

/* ------------------------------------------------------------------------
 * Batch files (.bat, .cmd)
 *
 * Same palette, mapped the way VS Code Dark+ colors batch files; keywords
 * and commands are case-insensitive, as in cmd itself:
 *   - control flow (if, else, for, in, do, goto, call, exit) purple;
 *   - built-in commands (echo, set, setlocal, cd, del...) and the
 *     operators not, exist, defined, equ, neq, lss... blue;
 *   - external commands (the first word of a command, e.g. git) and
 *     labels (:loop, goto :eof, call :sub) yellow;
 *   - variables %NAME%, %NAME:~0,5%, %1, %~dp0, %*, %%i, %%~nxi and
 *     !NAME! light blue, also inside strings and echo text;
 *   - switches (/a, /s, /b) bright blue, strings "..." orange, the escape
 *     character ^ and the character after it gold;
 *   - comments: REM ... and :: ... green.
 * The text after "echo" is shown plain, with its variables colored.
 * Nothing is carried over from one line to the next.
 * ---------------------------------------------------------------------- */

/* Control flow (purple in Dark+). */
static const char *const bat_control[] = {
    "if", "else", "for", "in", "do", "goto", "call", "exit"
};

/* Built-in commands and word operators (blue in Dark+). */
static const char *const bat_keywords[] = {
    "echo", "set", "setlocal", "endlocal", "shift", "cd", "chdir", "pushd",
    "popd", "start", "title", "pause", "cls", "copy", "xcopy", "move",
    "del", "erase", "ren", "rename", "md", "mkdir", "rd", "rmdir", "type",
    "dir", "color", "ver", "vol", "path", "prompt", "verify", "assoc",
    "ftype", "break", "mklink", "date", "time", "not", "exist", "defined",
    "errorlevel", "cmdextversion", "equ", "neq", "lss", "leq", "gtr", "geq",
    "enabledelayedexpansion", "disabledelayedexpansion", "enableextensions",
    "disableextensions", "nul", "con", "aux", "prn"
};

static int bat_name_char(char c)
{
    return isalnum((unsigned char)c) || c == '_' || c == '-' || c == '.' ||
           c == '$' || c == '#' || (unsigned char)c >= 0x80;
}

/*
 * Length of the variable starting at line[i] ('%' or '!'), or 0:
 * %%i %%~nxi (for loops), %1 %* %~dp0 (arguments), %NAME% %NAME:~0,5%
 * and !NAME! (delayed expansion).
 */
static size_t bat_variable_length(const char *line, size_t len, size_t i)
{
    size_t j = i + 1;
    if (j >= len) {
        return 0;
    }
    if (line[i] == '%' && line[j] == '%') {                 /* %%i, %%~nxi */
        j++;
        if (j < len && line[j] == '~') {
            j++;
        }
        size_t start = j;
        while (j < len && isalpha((unsigned char)line[j])) {
            j++;
        }
        return j > start ? j - i : 0;
    }
    if (line[i] == '%' && (isdigit((unsigned char)line[j]) || line[j] == '*')) {
        return 2;                                           /* %1, %* */
    }
    if (line[i] == '%' && line[j] == '~') {                 /* %~dp0, %~1 */
        j++;
        while (j < len && isalpha((unsigned char)line[j]) && !isdigit((unsigned char)line[j])) {
            j++;
        }
        if (j < len && isdigit((unsigned char)line[j])) {
            return j + 1 - i;
        }
        return 0;
    }
    /* %NAME% / !NAME!, with an optional :~start,len or :old=new part. */
    char close = line[i];
    if (!bat_name_char(line[j])) {
        return 0;
    }
    while (j < len && line[j] != close && line[j] != ' ' && line[j] != '\t' &&
           line[j] != '"' && (bat_name_char(line[j]) || line[j] == ':' ||
                              line[j] == '~' || line[j] == ',' || line[j] == '=')) {
        j++;
    }
    return (j < len && line[j] == close) ? j + 1 - i : 0;
}

/*
 * Prints text where only variables and ^escapes are colored (strings and
 * echo text), from line[*i] until a character in `stop` (not printed) or
 * the end of the line.
 */
static void print_bat_text(const char *line, size_t len, size_t *i, int base,
                           const char *stop, int colored)
{
    size_t start = *i;
    size_t j = *i;
    while (j < len && strchr(stop, line[j]) == NULL) {
        if (line[j] == '%' || line[j] == '!') {
            size_t n = bat_variable_length(line, len, j);
            if (n > 0) {
                print_token(colored, base, line + start, j - start);
                print_token(colored, COL_VARIABLE, line + j, n);
                j += n;
                start = j;
                continue;
            }
        }
        if (line[j] == '^' && j + 1 < len && base != COL_STRING) {
            print_token(colored, base, line + start, j - start);
            print_token(colored, COL_ESCAPE, line + j, 2);
            j += 2;
            start = j;
            continue;
        }
        j++;
    }
    print_token(colored, base, line + start, j - start);
    *i = j;
}

static void colorize_bat(const char *line, size_t len, int colored)
{
    size_t i = 0;
    int command_start = 1; /* the next word is a command */
    int expect_label = 0;  /* after goto / call: a label may follow */
    int list_next = 0;     /* after "in": the next ( opens a list, not a block */

    while (i < len) {
        char c = line[i];

        if (c == ' ' || c == '\t') {
            emit(&c, 1);
            i++;
            continue;
        }

        /* "@" before a command (@echo off). */
        if (c == '@' && command_start) {
            print_token(colored, COL_PUNCT, line + i, 1);
            i++;
            continue;
        }

        /* Comment: ":: ..." */
        if (c == ':' && command_start && i + 1 < len && line[i + 1] == ':') {
            print_token(colored, COL_COMMENT, line + i, len - i);
            break;
        }

        /* Label: ":name" as a command, or after goto / call. */
        if (c == ':' && (command_start || expect_label)) {
            size_t j = i + 1;
            while (j < len && line[j] != ' ' && line[j] != '\t' && line[j] != '&' &&
                   line[j] != '|' && line[j] != '>' && line[j] != '<') {
                j++;
            }
            print_token(colored, COL_FUNCTION, line + i, j - i);
            i = j;
            command_start = 0;
            expect_label = 0;
            continue;
        }

        /* Variables. */
        if (c == '%' || c == '!') {
            size_t n = bat_variable_length(line, len, i);
            if (n > 0) {
                print_token(colored, COL_VARIABLE, line + i, n);
                i += n;
                command_start = 0;
                expect_label = 0;
                continue;
            }
        }

        /* String: "..." (variables inside are colored). */
        if (c == '"') {
            print_token(colored, COL_STRING, line + i, 1);
            i++;
            print_bat_text(line, len, &i, COL_STRING, "\"", colored);
            if (i < len) {
                print_token(colored, COL_STRING, line + i, 1); /* closing quote */
                i++;
            }
            command_start = 0;
            expect_label = 0;
            continue;
        }

        /* Escape character: ^ and the character after it. */
        if (c == '^' && i + 1 < len) {
            print_token(colored, COL_ESCAPE, line + i, 2);
            i += 2;
            continue;
        }

        /* Switch: /a, /s, /? (after a space, not part of a path). */
        if (c == '/' && i > 0 && (line[i - 1] == ' ' || line[i - 1] == '\t') &&
            i + 1 < len && (isalnum((unsigned char)line[i + 1]) || line[i + 1] == '?')) {
            size_t j = i + 1;
            while (j < len && (isalnum((unsigned char)line[j]) || line[j] == '?' || line[j] == ':' ||
                               line[j] == '-')) {
                j++;
            }
            if (j >= len || line[j] == ' ' || line[j] == '\t' || line[j] == '"' ||
                line[j] == '&' || line[j] == '|' || line[j] == '>' || line[j] == ')') {
                print_token(colored, COL_CONSTANT, line + i, j - i);
                i = j;
                continue;
            }
        }

        /* Word: command, keyword, label name or argument. */
        if (bat_name_char(c) || c == '\\' || c == ':' || c == '/' || c == '*' || c == '?') {
            size_t start = i;
            while (i < len && (bat_name_char(line[i]) || line[i] == '\\' || line[i] == ':' ||
                               line[i] == '/' || line[i] == '*' || line[i] == '?')) {
                i++;
            }
            size_t n = i - start;
            const char *w = line + start;

            /* REM: the rest of the line is a comment. */
            if (command_start && n == 3 && _strnicmp(w, "rem", 3) == 0) {
                print_token(colored, COL_COMMENT, w, len - start);
                break;
            }

            int color;
            if (expect_label) {
                color = WORD_IN_CI(bat_control, w, n) || WORD_IN_CI(bat_keywords, w, n)
                        ? COL_KEYWORD : COL_FUNCTION;   /* goto end, call sub */
            } else if (WORD_IN_CI(bat_control, w, n)) {
                color = COL_CONTROL;
            } else if (WORD_IN_CI(bat_keywords, w, n)) {
                color = COL_KEYWORD;
            } else if (command_start) {
                color = COL_FUNCTION;   /* external command, e.g. git */
            } else if (isdigit((unsigned char)w[0]) && strspn(w, "0123456789") == n) {
                color = COL_NUMBER;
            } else {
                color = COL_PUNCT;      /* argument */
            }
            print_token(colored, color, w, n);
            list_next = (n == 2 && _strnicmp(w, "in", 2) == 0);

            int is_echo = (n == 4 && _strnicmp(w, "echo", 4) == 0) ||
                          (n == 5 && _strnicmp(w, "echo.", 5) == 0);
            int is_jump = (n == 4 && _strnicmp(w, "goto", 4) == 0) ||
                          (n == 4 && _strnicmp(w, "call", 4) == 0);
            int keeps_command = WORD_IN_CI(bat_control, w, n) &&
                                !is_jump && _strnicmp(w, "exit", 4) != 0;
            expect_label = is_jump ? 1 : (expect_label && color == COL_KEYWORD);
            command_start = keeps_command;  /* if / else / do: a command follows */

            /* echo: the rest of the command is plain text. */
            if (is_echo && command_start == 0) {
                print_bat_text(line, len, &i, COL_PUNCT, "&|<>", colored);
            }
            continue;
        }

        /* Operators: & && | || > >> < ( ) == and others. */
        {
            size_t start = i;
            while (i < len && strchr("&|<>()=,;+*-", line[i]) != NULL) {
                i++;
            }
            if (i == start) {
                emit(line + i, 1); /* any other byte: print it as is */
                i++;
                continue;
            }
            char last = line[i - 1];
            int redirect = memchr(line + start, '>', i - start) != NULL ||
                           memchr(line + start, '<', i - start) != NULL;
            print_token(colored, COL_PUNCT, line + start, i - start);
            /* After & && | || or a block's "(", a new command starts; not
               after a redirection (2>&1) or the "(" of a for list. */
            command_start = !redirect && (last == '&' || last == '|' ||
                                          (last == '(' && !list_next));
            list_next = 0;
            expect_label = 0;
        }
    }
}

/* ------------------------------------------------------------------------
 * C# (.cs, .csx)
 *
 * Same palette, mapped the way VS Code Dark+ colors C#:
 *   - control flow (if, foreach, switch, return, try, await, yield...)
 *     and preprocessor directives (#region, #if) purple;
 *   - all other keywords, built-in types included (int, string, var,
 *     public, class, new, null, true...) blue;
 *   - type names teal: after class / struct / interface / enum / record /
 *     new / is / as, generic types (List<int>), declarations (Person p),
 *     attributes ([Serializable]) and well-known .NET types (Console,
 *     Task, Exception...);
 *   - method names and calls yellow; UPPER_CASE constants bright blue;
 *   - strings "..." with escapes, verbatim @"..." and raw """...""" over
 *     several lines, interpolated $"...{expr}..." with blue braces, chars
 *     'x'; numbers (1_000, 0xFF, 2.5m, 10L); comments //, /// and block
 *     comments over several lines.
 * An open block comment, verbatim or raw string goes on to the next line.
 * ---------------------------------------------------------------------- */

/* Control flow (purple in Dark+). */
static const char *const cs_control[] = {
    "if", "else", "switch", "case", "default", "for", "foreach", "while",
    "do", "break", "continue", "return", "goto", "try", "catch", "finally",
    "throw", "yield", "await", "when"
};

/* Other keywords and built-in types (blue in Dark+). */
static const char *const cs_keywords[] = {
    "abstract", "as", "base", "bool", "byte", "char", "checked", "class",
    "const", "decimal", "delegate", "double", "enum", "event", "explicit",
    "extern", "false", "fixed", "float", "implicit", "in", "int",
    "interface", "internal", "is", "lock", "long", "namespace", "new",
    "null", "object", "operator", "out", "override", "params", "private",
    "protected", "public", "readonly", "ref", "sbyte", "sealed", "short",
    "sizeof", "stackalloc", "static", "string", "struct", "this", "true",
    "typeof", "uint", "ulong", "unchecked", "unsafe", "ushort", "using",
    "virtual", "void", "volatile", "var", "dynamic", "async", "record",
    "init", "get", "set", "value", "nameof", "where", "global", "partial",
    "required", "nint", "nuint", "with", "and", "or", "not", "file",
    "scoped", "add", "remove", "select", "from", "orderby", "group", "into",
    "join", "let", "on", "equals", "by", "ascending", "descending"
};

/* Well-known .NET types (teal in Dark+). */
static const char *const cs_types[] = {
    "Console", "String", "Object", "Math", "Convert", "DateTime",
    "TimeSpan", "Guid", "Task", "List", "Dictionary", "HashSet", "Queue",
    "Stack", "IEnumerable", "IList", "IDictionary", "Exception",
    "ArgumentException", "ArgumentNullException", "InvalidOperationException",
    "NotImplementedException", "File", "Path", "Directory", "Stream",
    "StringBuilder", "Encoding", "Regex", "Environment", "Thread",
    "CancellationToken", "Action", "Func", "Span", "Nullable", "Enumerable",
    "Array", "Int32", "Int64", "Boolean", "Double", "Decimal", "Char",
    "Byte", "Type", "Attribute", "EventArgs", "EventHandler"
};

/* Keywords after which a type name follows. */
static const char *const cs_type_after[] = {
    "class", "struct", "interface", "enum", "record", "new", "is", "as",
    "typeof", "nameof", "where"
};

static int cs_in_block_comment; /* a block comment is open */
static int cs_string;           /* open string: 'v' verbatim, 'r' raw, 0 none */
static int cs_string_interp;    /* the open string is interpolated */
static int cs_raw_quotes;       /* number of quotes closing the raw string */
static int cs_expect_type;      /* after class, new...: a type name follows */

static void colorize_cs_reset(void)
{
    cs_in_block_comment = 0;
    cs_string = 0;
    cs_string_interp = 0;
    cs_raw_quotes = 0;
    cs_expect_type = 0;
}

/*
 * Prints the body of a C# string from line[*i] up to and including its
 * end. kind: 'n' normal "..." (backslash escapes), 'v' verbatim @"..."
 * ("" is a quote), 'r' raw """...""" (cs_raw_quotes quotes close it).
 * With interp, {expr} holes get blue braces and {{ }} are escapes.
 * Returns 1 if the string was closed on this line.
 */
static int print_cs_string(const char *line, size_t len, size_t *i, char kind,
                           int interp, int colored)
{
    size_t start = *i;
    size_t j = *i;
    while (j < len) {
        char c = line[j];
        if (c == '"') {
            if (kind == 'v' && j + 1 < len && line[j + 1] == '"') {
                print_token(colored, COL_STRING, line + start, j - start);
                print_token(colored, COL_ESCAPE, line + j, 2);
                j += 2;
                start = j;
                continue;
            }
            size_t q = 1;
            if (kind == 'r') {
                while (j + q < len && line[j + q] == '"') {
                    q++;
                }
                if ((int)q < cs_raw_quotes) {
                    j += q;
                    continue;
                }
                q = (size_t)cs_raw_quotes;
            }
            j += q;
            print_token(colored, COL_STRING, line + start, j - start);
            *i = j;
            return 1;
        }
        if (kind == 'n' && c == '\\' && j + 1 < len) {
            print_token(colored, COL_STRING, line + start, j - start);
            size_t esc = j;
            j += 2;
            char e = line[j - 1];
            int digits = (e == 'x') ? 4 : (e == 'u') ? 4 : (e == 'U') ? 8 : 0;
            for (int k = 0; k < digits && j < len && isxdigit((unsigned char)line[j]); k++) {
                j++;
            }
            print_token(colored, COL_ESCAPE, line + esc, j - esc);
            start = j;
            continue;
        }
        if (interp && (c == '{' || c == '}')) {
            print_token(colored, COL_STRING, line + start, j - start);
            if (kind != 'r' && j + 1 < len && line[j + 1] == c) {
                print_token(colored, COL_ESCAPE, line + j, 2);  /* {{ }} */
                j += 2;
            } else if (c == '{') {
                size_t k = j + 1;
                int depth = 1;
                while (k < len) {
                    if (line[k] == '{') {
                        depth++;
                    } else if (line[k] == '}' && --depth == 0) {
                        break;
                    } else if (line[k] == '"' && kind == 'n') {
                        break;
                    }
                    k++;
                }
                print_token(colored, COL_KEYWORD, line + j, 1);
                print_token(colored, COL_VARIABLE, line + j + 1, k - j - 1);
                j = k;
                if (j < len && line[j] == '}') {
                    print_token(colored, COL_KEYWORD, line + j, 1);
                    j++;
                }
            } else {
                print_token(colored, COL_STRING, line + j, 1);
                j++;
            }
            start = j;
            continue;
        }
        j++;
    }
    print_token(colored, COL_STRING, line + start, len - start);
    *i = len;
    return 0;
}

static void colorize_cs(const char *line, size_t len, int colored)
{
    size_t i = 0;
    int at_line_start = 1;

    if (cs_in_block_comment) {
        cs_in_block_comment = !print_block_comment(line, len, &i, 0, colored);
        at_line_start = 0;
    } else if (cs_string != 0) {
        if (print_cs_string(line, len, &i, (char)cs_string, cs_string_interp, colored)) {
            cs_string = 0;
        }
        at_line_start = 0;
    }

    while (i < len) {
        char c = line[i];

        if (c == ' ' || c == '\t') {
            emit(&c, 1);
            i++;
            continue;
        }

        /* Comments. */
        if (c == '/' && i + 1 < len && line[i + 1] == '/') {
            print_token(colored, COL_COMMENT, line + i, len - i);
            break;
        }
        if (c == '/' && i + 1 < len && line[i + 1] == '*') {
            cs_in_block_comment = !print_block_comment(line, len, &i, 2, colored);
            at_line_start = 0;
            continue;
        }

        /* Preprocessor directive: the whole line (#region Name, #if DEBUG). */
        if (c == '#' && at_line_start) {
            print_token(colored, COL_CONTROL, line + i, len - i);
            break;
        }

        /* Attribute at the start of a line: [Serializable], [Fact]. */
        if (c == '[' && at_line_start && i + 1 < len &&
            (isalpha((unsigned char)line[i + 1]) || line[i + 1] == '_')) {
            size_t j = i + 1;
            while (j < len && (isalnum((unsigned char)line[j]) || line[j] == '_' || line[j] == '.' ||
                               line[j] == ':')) {
                j++;
            }
            print_token(colored, COL_PUNCT, line + i, 1);
            print_token(colored, COL_TYPE, line + i + 1, j - i - 1);
            i = j;
            at_line_start = 0;
            continue;
        }
        at_line_start = 0;

        /* Strings: "...", @"...", $"...", $@"...", @$"...", """...""". */
        if (c == '"' || ((c == '@' || c == '$') && i + 1 < len)) {
            size_t p = i;
            int verbatim = 0, interp = 0;
            while (p < len && (line[p] == '@' || line[p] == '$') && p - i < 4) {
                if (line[p] == '@') {
                    verbatim = 1;
                } else {
                    interp = 1;
                }
                p++;
            }
            if (p < len && line[p] == '"') {
                size_t q = 0;
                while (p + q < len && line[p + q] == '"') {
                    q++;
                }
                char kind = verbatim ? 'v' : 'n';
                size_t open_len = 1;
                if (q >= 3) {                 /* raw string literal */
                    kind = 'r';
                    cs_raw_quotes = (int)q;
                    open_len = q;
                } else if (q == 2 && kind == 'n') {
                    open_len = 2;             /* "" : an empty string */
                }
                print_token(colored, COL_KEYWORD, line + i, p - i);   /* @ $ */
                print_token(colored, COL_STRING, line + p, open_len);
                i = p + open_len;
                if (open_len == 2) {
                    continue;
                }
                if (!print_cs_string(line, len, &i, kind, interp, colored) && kind != 'n') {
                    cs_string = kind;
                    cs_string_interp = interp;
                }
                cs_expect_type = 0;
                continue;
            }
        }

        /* Char literal: 'x', '\n', '\u00e8'. */
        if (c == '\'') {
            size_t j = i + 1;
            if (j < len && line[j] == '\\') {
                j += 2;
            } else {
                j++;
            }
            while (j < len && line[j] != '\'' && j - i < 10) {
                j++;
            }
            if (j < len) {
                j++;
            }
            print_token(colored, COL_STRING, line + i, j - i);
            i = j;
            continue;
        }

        /* Identifier (also @keyword used as a name). */
        if (isalpha((unsigned char)c) || c == '_' || (unsigned char)c >= 0x80 ||
            (c == '@' && i + 1 < len && (isalpha((unsigned char)line[i + 1]) || line[i + 1] == '_'))) {
            size_t start = i++;
            while (i < len && (isalnum((unsigned char)line[i]) || line[i] == '_' ||
                               (unsigned char)line[i] >= 0x80)) {
                i++;
            }
            size_t n = i - start;
            const char *w = line + start;
            size_t k = i;
            while (k < len && (line[k] == ' ' || line[k] == '\t')) {
                k++;
            }
            char next = k < len ? line[k] : '\0';
            int member = (start > 0 && line[start - 1] == '.');
            /* "Name ident" with a space between: a declaration, Name is a type. */
            int declaration = (k > i && (isalpha((unsigned char)next) || next == '_'));
            /* A capitalized name right after '<' is a generic argument: List<Person>. */
            size_t b = start;
            while (b > 0 && (line[b - 1] == ' ' || line[b - 1] == '\t')) {
                b--;
            }
            int generic_arg = (b > 0 && line[b - 1] == '<' && isupper((unsigned char)w[0]));

            int color;
            if (!member && WORD_IN(cs_control, w, n)) {
                color = COL_CONTROL;
            } else if (!member && WORD_IN(cs_keywords, w, n)) {
                color = COL_KEYWORD;
            } else if (cs_expect_type) {
                color = COL_TYPE;
            } else if (next == '(') {
                color = COL_FUNCTION;
            } else if (is_constant_name(w, n)) {
                color = COL_CONSTANT;
            } else if (WORD_IN(cs_types, w, n) || next == '<' || generic_arg ||
                       (declaration && isupper((unsigned char)w[0]) && !member)) {
                color = COL_TYPE;
            } else {
                color = COL_VARIABLE;
            }
            cs_expect_type = !member && WORD_IN(cs_type_after, w, n);
            print_token(colored, color, w, n);
            continue;
        }
        cs_expect_type = 0;

        /* Number: 42, 1_000, 0xFF, 0b1010, 2.5m, 3.14f, 10L, 1e-3. */
        if (isdigit((unsigned char)c) ||
            (c == '.' && i + 1 < len && isdigit((unsigned char)line[i + 1]))) {
            size_t start = i;
            int hex = (c == '0' && i + 1 < len && (line[i + 1] == 'x' || line[i + 1] == 'X'));
            int dot = 0;
            while (i < len) {
                char d = line[i];
                if (isalnum((unsigned char)d) || d == '_') {
                    i++;
                } else if (d == '.' && !dot && !hex && i + 1 < len && isdigit((unsigned char)line[i + 1])) {
                    dot = 1;
                    i++;
                } else if ((d == '+' || d == '-') && !hex && (line[i - 1] == 'e' || line[i - 1] == 'E')) {
                    i++;
                } else {
                    break;
                }
            }
            print_token(colored, COL_NUMBER, line + start, i - start);
            continue;
        }

        /* Run of operators and punctuation. */
        {
            size_t start = i;
            while (i < len) {
                char d = line[i];
                if (d == ' ' || d == '\t' || d == '"' || d == '\'' || d == '_' || d == '@' ||
                    d == '$' || isalnum((unsigned char)d) || !ispunct((unsigned char)d)) {
                    break;
                }
                if (d == '/' && i + 1 < len && (line[i + 1] == '/' || line[i + 1] == '*')) {
                    break;
                }
                i++;
            }
            if (i == start) {
                emit(line + i, 1); /* any other byte: print it as is */
                i++;
                continue;
            }
            print_token(colored, COL_PUNCT, line + start, i - start);
        }
    }
}

/* ------------------------------------------------------------------------
 * Go (.go)
 *
 * Same palette, mapped the way VS Code Dark+ colors Go:
 *   - control flow (if, for, range, switch, select, return, go, defer...)
 *     purple;
 *   - other keywords (package, import, func, var, const, type, struct,
 *     interface, map, chan) and true, false, nil, iota blue;
 *   - built-in types (int, string, error, any...) and type names teal: the
 *     name after "type", pointer and slice element types (*Node, []byte),
 *     declared types (var count Counter, w http.ResponseWriter) and
 *     composite literals (Point{...});
 *   - function and method names, calls and built-in functions (len, make,
 *     append...) yellow;
 *   - strings "..." with escapes, raw strings `...` over several lines,
 *     runes 'x'; numbers (1_000, 0xFF, 0b1010, 1e9, 2i); comments // and
 *     block comments over several lines.
 * An open block comment or raw string goes on to the next line.
 * ---------------------------------------------------------------------- */

/* Control flow (purple in Dark+). */
static const char *const go_control[] = {
    "if", "else", "for", "range", "switch", "case", "default", "select",
    "break", "continue", "return", "goto", "fallthrough", "go", "defer"
};

/* Other keywords and predeclared constants (blue in Dark+). */
static const char *const go_keywords[] = {
    "package", "import", "func", "var", "const", "type", "struct",
    "interface", "map", "chan", "true", "false", "nil", "iota"
};

/* Predeclared types (teal in Dark+). */
static const char *const go_types[] = {
    "bool", "string", "int", "int8", "int16", "int32", "int64", "uint",
    "uint8", "uint16", "uint32", "uint64", "uintptr", "byte", "rune",
    "float32", "float64", "complex64", "complex128", "error", "any",
    "comparable"
};

static int go_in_block_comment; /* a block comment is open */
static int go_in_raw_string;    /* a raw `...` string is open */
static int go_expect_type;      /* the next name is a type */

static void colorize_go_reset(void)
{
    go_in_block_comment = 0;
    go_in_raw_string = 0;
    go_expect_type = 0;
}

/* Prints a raw string body from line[*i] to its closing backtick; returns
   1 if the string was closed on this line. */
static int print_go_raw(const char *line, size_t len, size_t *i, int colored)
{
    size_t start = *i;
    size_t j = *i;
    while (j < len && line[j] != '`') {
        j++;
    }
    if (j < len) {
        j++;
        print_token(colored, COL_STRING, line + start, j - start);
        *i = j;
        return 1;
    }
    print_token(colored, COL_STRING, line + start, len - start);
    *i = len;
    return 0;
}

/* Prints a "..." string or 'x' rune starting at the quote line[*i]. */
static void print_go_literal(const char *line, size_t len, size_t *i, int colored)
{
    char quote = line[*i];
    size_t start = *i;
    size_t j = *i + 1;
    while (j < len && line[j] != quote) {
        if (line[j] == '\\' && j + 1 < len) {
            print_token(colored, COL_STRING, line + start, j - start);
            size_t esc = j;
            j += 2;
            char e = line[j - 1];
            int digits = (e == 'x') ? 2 : (e == 'u') ? 4 : (e == 'U') ? 8 : 0;
            for (int k = 0; k < digits && j < len && isxdigit((unsigned char)line[j]); k++) {
                j++;
            }
            if (e >= '0' && e <= '7') {
                while (j < len && j - esc < 4 && line[j] >= '0' && line[j] <= '7') {
                    j++;
                }
            }
            print_token(colored, COL_ESCAPE, line + esc, j - esc);
            start = j;
            continue;
        }
        j++;
    }
    if (j < len) {
        j++;
    }
    print_token(colored, COL_STRING, line + start, j - start);
    *i = j;
}

static void colorize_go(const char *line, size_t len, int colored)
{
    size_t i = 0;
    int prev_name = 0; /* the previous token was a plain name (not a keyword) */

    if (go_in_block_comment) {
        go_in_block_comment = !print_block_comment(line, len, &i, 0, colored);
    } else if (go_in_raw_string) {
        go_in_raw_string = !print_go_raw(line, len, &i, colored);
    }

    while (i < len) {
        char c = line[i];

        if (c == ' ' || c == '\t') {
            emit(&c, 1);
            i++;
            continue;
        }

        /* Comments. */
        if (c == '/' && i + 1 < len && line[i + 1] == '/') {
            print_token(colored, COL_COMMENT, line + i, len - i);
            break;
        }
        if (c == '/' && i + 1 < len && line[i + 1] == '*') {
            go_in_block_comment = !print_block_comment(line, len, &i, 2, colored);
            continue;
        }

        /* Strings and runes. */
        if (c == '`') {
            print_token(colored, COL_STRING, line + i, 1);
            i++;
            go_in_raw_string = !print_go_raw(line, len, &i, colored);
            prev_name = 0;
            go_expect_type = 0;
            continue;
        }
        if (c == '"' || c == '\'') {
            print_go_literal(line, len, &i, colored);
            prev_name = 0;
            go_expect_type = 0;
            continue;
        }

        /* Identifier. */
        if (isalpha((unsigned char)c) || c == '_' || (unsigned char)c >= 0x80) {
            size_t start = i;
            while (i < len && (isalnum((unsigned char)line[i]) || line[i] == '_' ||
                               (unsigned char)line[i] >= 0x80)) {
                i++;
            }
            size_t n = i - start;
            const char *w = line + start;
            char next = i < len ? line[i] : '\0';
            int member = (start > 0 && line[start - 1] == '.');
            /* Declaration "name Type": a name after a plain name and a space. */
            int declared = prev_name && start > 0 &&
                           (line[start - 1] == ' ' || line[start - 1] == '\t');

            int color;
            int keyword = 0;
            if (!member && WORD_IN(go_control, w, n)) {
                color = COL_CONTROL;
                keyword = 1;
            } else if (!member && WORD_IN(go_keywords, w, n)) {
                color = COL_KEYWORD;
                keyword = 1;
            } else if (!member && WORD_IN(go_types, w, n)) {
                color = COL_TYPE;
            } else if ((go_expect_type || declared) && next == '.') {
                color = COL_VARIABLE;    /* package of a qualified type */
                go_expect_type = 2;      /* the name after the dot is the type */
                print_token(colored, color, w, n);
                prev_name = 0;
                continue;
            } else if (go_expect_type || declared) {
                color = COL_TYPE;
            } else if (next == '(') {
                color = COL_FUNCTION;
            } else if (next == '{' && isupper((unsigned char)w[0])) {
                color = COL_TYPE;        /* composite literal: Point{1, 2} */
            } else if (is_constant_name(w, n)) {
                color = COL_CONSTANT;
            } else {
                color = COL_VARIABLE;
            }
            go_expect_type = (n == 4 && strncmp(w, "type", 4) == 0) && !member;
            if (go_expect_type == 0 && !member && n == 4 && strncmp(w, "chan", 4) == 0) {
                go_expect_type = 1;
            }
            prev_name = !keyword && color != COL_TYPE && color != COL_FUNCTION;
            print_token(colored, color, w, n);
            continue;
        }

        /* Number: 42, 1_000, 0xFF, 0b1010, 0o17, 3.14, 1e9, 2i, 0x1p-2. */
        if (isdigit((unsigned char)c) ||
            (c == '.' && i + 1 < len && isdigit((unsigned char)line[i + 1]))) {
            size_t start = i;
            int hex = (c == '0' && i + 1 < len && (line[i + 1] == 'x' || line[i + 1] == 'X'));
            while (i < len) {
                char d = line[i];
                if (isalnum((unsigned char)d) || d == '_' || d == '.') {
                    i++;
                } else if ((d == '+' || d == '-') &&
                           (line[i - 1] == (hex ? 'p' : 'e') || line[i - 1] == (hex ? 'P' : 'E'))) {
                    i++;
                } else {
                    break;
                }
            }
            print_token(colored, COL_NUMBER, line + start, i - start);
            prev_name = 0;
            go_expect_type = 0;
            continue;
        }

        /* Run of operators and punctuation. */
        {
            size_t start = i;
            while (i < len) {
                char d = line[i];
                if (d == ' ' || d == '\t' || d == '"' || d == '\'' || d == '`' || d == '_' ||
                    isalnum((unsigned char)d) || !ispunct((unsigned char)d)) {
                    break;
                }
                if (d == '/' && i + 1 < len && (line[i + 1] == '/' || line[i + 1] == '*')) {
                    break;
                }
                i++;
            }
            if (i == start) {
                emit(line + i, 1); /* any other byte: print it as is */
                i++;
                continue;
            }
            print_token(colored, COL_PUNCT, line + start, i - start);

            /* A type follows "[]", "]" (map[K]V, [N]T), a pointer "*"
               written next to the name (*Node, not a * b) and the "." of
               a qualified type (kept from the package name). */
            char last = line[i - 1];
            int pointer = (last == '*' && i < len && (isalpha((unsigned char)line[i]) || line[i] == '_') &&
                           (start == 0 || line[start - 1] == ' ' || line[start - 1] == '(' ||
                            line[start - 1] == '[' || line[start - 1] == ']' || i - start > 1));
            if (go_expect_type == 2 && i - start == 1 && last == '.') {
                go_expect_type = 1;
            } else {
                go_expect_type = (last == ']' && i < len && (isalpha((unsigned char)line[i]) || line[i] == '*')) ||
                                 pointer;
            }
            prev_name = 0;
        }
    }
}

/* ------------------------------------------------------------------------
 * CSS (.css)
 *
 * Colors as in VS Code Dark+:
 *   - selectors (tags, .classes, #ids, :hover, ::before) gold;
 *   - at-rules (@media, @import, @keyframes) purple;
 *   - property names (color, --custom) light blue;
 *   - values orange, numbers with units (10px, 1.5em, 50%) light green,
 *     functions (rgb(, var(, calc() yellow, !important blue;
 *   - strings orange, comments green (also over several lines).
 * The colorizer keeps track of the { } blocks, so it knows whether a name
 * is a selector or a property, also inside @media blocks.
 * ---------------------------------------------------------------------- */

/* At-rules whose block contains rules (selectors), not declarations. */
static const char *const css_rule_blocks[] = {
    "media", "supports", "container", "layer", "document", "scope",
    "keyframes", "-webkit-keyframes", "starting-style"
};

static int css_in_comment;          /* a block comment is open */
static int css_depth;               /* nesting depth of { } blocks */
static unsigned char css_decl[64];  /* block at depth d holds declarations */
static int css_in_value;            /* after "property:" until ";" */
static int css_next_rules;          /* the next { opens a block of rules */
static int css_in_prelude;          /* after an at-rule, until { or ; */

static void colorize_css_reset(void)
{
    css_in_comment = 0;
    css_depth = 0;
    css_in_value = 0;
    css_next_rules = 0;
    css_in_prelude = 0;
}

static int css_name_char(char c)
{
    return isalnum((unsigned char)c) || c == '-' || c == '_' || (unsigned char)c >= 0x80;
}

static void colorize_css(const char *line, size_t len, int colored)
{
    size_t i = 0;

    if (css_in_comment) {
        css_in_comment = !print_block_comment(line, len, &i, 0, colored);
    }

    while (i < len) {
        char c = line[i];
        int in_decl = css_depth > 0 && css_decl[css_depth < 64 ? css_depth : 63];

        if (c == ' ' || c == '\t') {
            emit(&c, 1);
            i++;
            continue;
        }
        if (c == '/' && i + 1 < len && line[i + 1] == '*') {
            css_in_comment = !print_block_comment(line, len, &i, 2, colored);
            continue;
        }
        if (c == '"' || c == '\'') {
            print_literal(line, len, &i, colored);
            continue;
        }
        if (c == '{') {
            print_token(colored, COL_PUNCT, line + i, 1);
            i++;
            css_depth++;
            if (css_depth < 64) {
                css_decl[css_depth] = !css_next_rules;
            }
            css_next_rules = 0;
            css_in_value = 0;
            css_in_prelude = 0;
            continue;
        }
        if (c == '}') {
            print_token(colored, COL_PUNCT, line + i, 1);
            i++;
            if (css_depth > 0) {
                css_depth--;
            }
            css_in_value = 0;
            continue;
        }

        /* At-rule: @media, @import, @font-face... */
        if (c == '@') {
            size_t start = i++;
            while (i < len && css_name_char(line[i])) {
                i++;
            }
            css_next_rules = word_in_ci(css_rule_blocks, sizeof(css_rule_blocks) / sizeof(css_rule_blocks[0]),
                                        line + start + 1, i - start - 1);
            print_token(colored, COL_CONTROL, line + start, i - start);
            css_in_prelude = 1;
            continue;
        }

        /* At-rule prelude: @media screen and (max-width: 600px), @import url(...). */
        if (css_in_prelude) {
            if (c == ';') {
                css_in_prelude = 0;
                css_next_rules = 0;
                print_token(colored, COL_PUNCT, line + i, 1);
                i++;
                continue;
            }
            if (isdigit((unsigned char)c) || (c == '.' && i + 1 < len && isdigit((unsigned char)line[i + 1]))) {
                size_t start = i++;
                while (i < len && (isalnum((unsigned char)line[i]) || line[i] == '.' || line[i] == '%')) {
                    i++;
                }
                print_token(colored, COL_NUMBER, line + start, i - start);
                continue;
            }
            if (css_name_char(c) && !(c == '-' && !(i + 1 < len && css_name_char(line[i + 1])))) {
                static const char *const logic[] = { "and", "not", "only", "or" };
                size_t start = i;
                while (i < len && css_name_char(line[i])) {
                    i++;
                }
                size_t n = i - start;
                int color = (i < len && line[i] == '(') ? COL_FUNCTION :
                            (i < len && line[i] == ':') ? COL_VARIABLE :
                            word_in_ci(logic, 4, line + start, n) ? COL_KEYWORD : COL_STRING;
                print_token(colored, color, line + start, n);
                continue;
            }
            print_token(colored, COL_PUNCT, line + i, 1);
            i++;
            continue;
        }

        if (in_decl) {
            if (!css_in_value) {
                /* Property name, up to the ':'. */
                if (css_name_char(c)) {
                    size_t start = i;
                    while (i < len && css_name_char(line[i])) {
                        i++;
                    }
                    print_token(colored, COL_VARIABLE, line + start, i - start);
                    continue;
                }
                if (c == ':') {
                    css_in_value = 1;
                }
                if (c == ';') {
                    css_in_value = 0;
                }
                print_token(colored, COL_PUNCT, line + i, 1);
                i++;
                continue;
            }

            /* Value. */
            if (c == ';') {
                css_in_value = 0;
                print_token(colored, COL_PUNCT, line + i, 1);
                i++;
                continue;
            }
            if (c == '!' ) {
                size_t start = i++;
                while (i < len && isalpha((unsigned char)line[i])) {
                    i++;
                }
                print_token(colored, COL_KEYWORD, line + start, i - start);  /* !important */
                continue;
            }
            if (c == '#' && i + 1 < len && isxdigit((unsigned char)line[i + 1])) {
                size_t start = i++;
                while (i < len && isalnum((unsigned char)line[i])) {
                    i++;
                }
                print_token(colored, COL_STRING, line + start, i - start);   /* #ff8800 */
                continue;
            }
            if (isdigit((unsigned char)c) || (c == '.' && i + 1 < len && isdigit((unsigned char)line[i + 1])) ||
                ((c == '-' || c == '+') && i + 1 < len &&
                 (isdigit((unsigned char)line[i + 1]) || line[i + 1] == '.'))) {
                size_t start = i++;
                while (i < len && (isalnum((unsigned char)line[i]) || line[i] == '.' || line[i] == '%')) {
                    i++;
                }
                print_token(colored, COL_NUMBER, line + start, i - start);   /* 10px 50% */
                continue;
            }
            if (css_name_char(c)) {
                size_t start = i;
                while (i < len && css_name_char(line[i])) {
                    i++;
                }
                size_t n = i - start;
                if (i < len && line[i] == '(') {
                    print_token(colored, COL_FUNCTION, line + start, n);
                    /* url(...) without quotes: the address is a string. */
                    if (n == 3 && _strnicmp(line + start, "url", 3) == 0 &&
                        i + 1 < len && line[i + 1] != '"' && line[i + 1] != '\'') {
                        print_token(colored, COL_PUNCT, line + i, 1);
                        size_t a = ++i;
                        while (i < len && line[i] != ')') {
                            i++;
                        }
                        print_token(colored, COL_STRING, line + a, i - a);
                    }
                } else if (n > 2 && line[start] == '-' && line[start + 1] == '-') {
                    print_token(colored, COL_VARIABLE, line + start, n);     /* var(--x) */
                } else if (n == 1 && line[start] == '-') {
                    print_token(colored, COL_PUNCT, line + start, n);        /* a - b */
                } else {
                    print_token(colored, COL_STRING, line + start, n);       /* bold, auto */
                }
                continue;
            }
            print_token(colored, COL_PUNCT, line + i, 1);
            i++;
            continue;
        }

        /* Selector (outside declaration blocks). */
        if (c == '.' || c == '#' || c == ':' || css_name_char(c) || c == '*' || c == '&') {
            size_t start = i++;
            if (c == ':' && i < len && line[i] == ':') {
                i++;
            }
            while (i < len && css_name_char(line[i])) {
                i++;
            }
            /* Keyframe selectors such as 50% are numbers. */
            if (isdigit((unsigned char)c)) {
                while (i < len && (line[i] == '%' || line[i] == '.')) {
                    i++;
                }
                print_token(colored, COL_NUMBER, line + start, i - start);
            } else {
                print_token(colored, COL_SELECTOR, line + start, i - start);
            }
            continue;
        }
        if (c == '[') {                 /* attribute selector [type="text"] */
            print_token(colored, COL_PUNCT, line + i, 1);
            size_t a = ++i;
            while (i < len && css_name_char(line[i])) {
                i++;
            }
            print_token(colored, COL_VARIABLE, line + a, i - a);
            continue;
        }
        print_token(colored, COL_PUNCT, line + i, 1);
        i++;
    }
}

/* ------------------------------------------------------------------------
 * HTML (.html, .htm)
 *
 * Colors as in VS Code Dark+: tag brackets < > / gray, tag names blue,
 * attribute names light blue, attribute values orange, entities (&amp;)
 * blue, comments green, text plain. The content of <script> elements is
 * colored as JavaScript and the content of <style> elements as CSS.
 * Tags, attribute values and comments may span several lines.
 * ---------------------------------------------------------------------- */

enum { HTML_TEXT, HTML_TAG, HTML_COMMENT, HTML_SCRIPT, HTML_STYLE };

static int html_mode;          /* HTML_* */
static char html_quote;        /* quote of an open attribute value, or 0 */
static int html_after_tag;     /* HTML_SCRIPT / HTML_STYLE once the tag ends */

static void colorize_html_reset(void)
{
    html_mode = HTML_TEXT;
    html_quote = 0;
    html_after_tag = HTML_TEXT;
}

/* Finds "</name" (any case) in line[from..len); returns its offset or len. */
static size_t html_find_close(const char *line, size_t len, size_t from, const char *name)
{
    size_t n = strlen(name);
    for (size_t k = from; k + 2 + n <= len; k++) {
        if (line[k] == '<' && line[k + 1] == '/' && _strnicmp(line + k + 2, name, n) == 0) {
            return k;
        }
    }
    return len;
}

static void colorize_html(const char *line, size_t len, int colored)
{
    size_t i = 0;

    while (i < len) {
        char c = line[i];

        /* Inside <script> or <style>: color the content as JS or CSS. */
        if (html_mode == HTML_SCRIPT || html_mode == HTML_STYLE) {
            size_t end = html_find_close(line, len, i, html_mode == HTML_SCRIPT ? "script" : "style");
            if (html_mode == HTML_SCRIPT) {
                colorize_js(line + i, end - i, colored);
            } else {
                colorize_css(line + i, end - i, colored);
            }
            i = end;
            if (end < len) {
                html_mode = HTML_TEXT;   /* the closing tag follows */
            }
            continue;
        }

        if (html_mode == HTML_COMMENT) {
            size_t j = i;
            while (j + 2 < len && !(line[j] == '-' && line[j + 1] == '-' && line[j + 2] == '>')) {
                j++;
            }
            if (j + 2 < len) {
                j += 3;
                html_mode = HTML_TEXT;
            } else {
                j = len;
            }
            print_token(colored, COL_COMMENT, line + i, j - i);
            i = j;
            continue;
        }

        if (html_mode == HTML_TAG) {
            if (html_quote != 0) {               /* attribute value */
                size_t j = i;
                while (j < len && line[j] != html_quote) {
                    j++;
                }
                if (j < len) {
                    j++;
                    html_quote = 0;
                }
                print_token(colored, COL_STRING, line + i, j - i);
                i = j;
                continue;
            }
            if (c == ' ' || c == '\t') {
                emit(&c, 1);
                i++;
                continue;
            }
            if (c == '>' || (c == '/' && i + 1 < len && line[i + 1] == '>')) {
                size_t n = (c == '/') ? 2 : 1;
                print_token(colored, COL_TAG, line + i, n);
                i += n;
                html_mode = (c == '>') ? html_after_tag : HTML_TEXT;
                if (html_mode == HTML_SCRIPT) {
                    colorize_js_reset();
                } else if (html_mode == HTML_STYLE) {
                    colorize_css_reset();
                }
                html_after_tag = HTML_TEXT;
                continue;
            }
            if (c == '"' || c == '\'') {
                html_quote = c;
                print_token(colored, COL_STRING, line + i, 1);
                i++;
                continue;
            }
            if (c == '=') {
                print_token(colored, COL_PUNCT, line + i, 1);
                i++;
                /* Unquoted value: up to a space or '>'. */
                if (i < len && line[i] != '"' && line[i] != '\'' && line[i] != ' ' && line[i] != '>') {
                    size_t start = i;
                    while (i < len && line[i] != ' ' && line[i] != '\t' && line[i] != '>') {
                        i++;
                    }
                    print_token(colored, COL_STRING, line + start, i - start);
                }
                continue;
            }
            size_t start = i;                    /* attribute name */
            while (i < len && line[i] != ' ' && line[i] != '\t' && line[i] != '=' &&
                   line[i] != '>' && line[i] != '"' && line[i] != '\'' &&
                   !(line[i] == '/' && i + 1 < len && line[i + 1] == '>')) {
                i++;
            }
            if (i == start) {
                emit(line + i, 1);
                i++;
                continue;
            }
            print_token(colored, COL_VARIABLE, line + start, i - start);
            continue;
        }

        /* Text. */
        if (c == '<' && i + 3 < len && strncmp(line + i, "<!--", 4) == 0) {
            html_mode = HTML_COMMENT;
            continue;
        }
        if (c == '<' && i + 1 < len &&
            (isalpha((unsigned char)line[i + 1]) || line[i + 1] == '!' ||
             (line[i + 1] == '/' && i + 2 < len && isalpha((unsigned char)line[i + 2])))) {
            size_t start = i++;
            int closing = 0;
            if (line[i] == '/' || line[i] == '!') {
                closing = (line[i] == '/');
                i++;
            }
            print_token(colored, COL_TAG, line + start, i - start);
            size_t name = i;
            while (i < len && (isalnum((unsigned char)line[i]) || line[i] == '-' || line[i] == ':' ||
                               line[i] == '_')) {
                i++;
            }
            print_token(colored, COL_KEYWORD, line + name, i - name);
            size_t n = i - name;
            html_after_tag = HTML_TEXT;
            if (!closing && n == 6 && _strnicmp(line + name, "script", 6) == 0) {
                html_after_tag = HTML_SCRIPT;
            } else if (!closing && n == 5 && _strnicmp(line + name, "style", 5) == 0) {
                html_after_tag = HTML_STYLE;
            }
            html_mode = HTML_TAG;
            continue;
        }
        if (c == '&') {                          /* entity: &amp; &#160; */
            size_t j = i + 1;
            while (j < len && (isalnum((unsigned char)line[j]) || line[j] == '#') && j - i < 32) {
                j++;
            }
            if (j < len && line[j] == ';' && j > i + 1) {
                print_token(colored, COL_KEYWORD, line + i, j + 1 - i);
                i = j + 1;
                continue;
            }
        }
        {
            size_t start = i++;
            while (i < len && line[i] != '<' && line[i] != '&') {
                i++;
            }
            emit(line + start, i - start);       /* plain text */
        }
    }
}

/* ------------------------------------------------------------------------
 * PHP (.php, .phtml)
 *
 * A PHP file is HTML with PHP code between <?php (or <?=, <?) and ?>: the
 * HTML parts are colored by the HTML colorizer (with its CSS and
 * JavaScript), the code parts as in VS Code Dark+:
 *   - control flow (if, foreach, return, match, include, require...)
 *     purple; other keywords (function, class, public, new, echo, array,
 *     true, null...) blue; keywords are case-insensitive, as in PHP;
 *   - variables ($name) light blue, $this blue; properties after ->;
 *   - functions, methods and calls yellow; class names (after class,
 *     new, extends, implements, before ::, attributes #[...]) teal;
 *   - strings '...' and "..." (also over several lines) with escapes and,
 *     in "..." and heredocs, $variables and {$expressions}; heredoc and
 *     nowdoc <<<EOT ... EOT; numbers; comments //, # and block comments.
 * ---------------------------------------------------------------------- */

/* Control flow and file inclusion (purple in Dark+). */
static const char *const php_control[] = {
    "if", "else", "elseif", "endif", "while", "endwhile", "do", "for",
    "endfor", "foreach", "endforeach", "switch", "endswitch", "case",
    "default", "break", "continue", "return", "try", "catch", "finally",
    "throw", "match", "yield", "goto", "include", "include_once",
    "require", "require_once"
};

/* Other keywords, built-in types and constants (blue in Dark+). */
static const char *const php_keywords[] = {
    "function", "fn", "class", "interface", "trait", "enum", "extends",
    "implements", "new", "public", "private", "protected", "static",
    "abstract", "final", "readonly", "const", "var", "echo", "print",
    "namespace", "use", "as", "instanceof", "insteadof", "global", "array",
    "list", "isset", "unset", "empty", "true", "false", "null", "self",
    "parent", "clone", "declare", "and", "or", "xor", "int", "float",
    "string", "bool", "void", "mixed", "never", "object", "iterable",
    "callable", "this", "die", "exit", "eval"
};

/* Keywords after which a class name follows. */
static const char *const php_type_after[] = {
    "class", "new", "extends", "implements", "instanceof", "interface",
    "trait", "enum", "use", "insteadof", "namespace"
};

static int php_in_code;        /* inside <?php ... ?> */
static int php_in_comment;     /* a block comment is open */
static char php_string;        /* open string: '"', '\'', 'h' heredoc, 'n' nowdoc */
static char php_label[64];     /* label closing the heredoc / nowdoc */
static int php_expect;         /* 'f' after function, 't' after class... */

static void colorize_php_reset(void)
{
    php_in_code = 0;
    php_in_comment = 0;
    php_string = 0;
    php_label[0] = '\0';
    php_expect = 0;
    colorize_html_reset();
    colorize_js_reset();
    colorize_css_reset();
}

static int php_name_char(char c)
{
    return isalnum((unsigned char)c) || c == '_' || (unsigned char)c >= 0x80;
}

/* Prints $name (with $this in blue) at line[*j]; returns 0 if not a variable. */
static int print_php_variable(const char *line, size_t len, size_t *j, int colored)
{
    size_t k = *j + 1;
    if (k >= len || !(isalpha((unsigned char)line[k]) || line[k] == '_' ||
                      (unsigned char)line[k] >= 0x80)) {
        return 0;
    }
    while (k < len && php_name_char(line[k])) {
        k++;
    }
    int is_this = (k - *j == 5 && strncmp(line + *j + 1, "this", 4) == 0);
    print_token(colored, is_this ? COL_KEYWORD : COL_VARIABLE, line + *j, k - *j);
    *j = k;
    return 1;
}

/*
 * Prints a string body from line[*i]. kind: '\'' single-quoted, '"'
 * double-quoted, 'h' heredoc, 'n' nowdoc (the last two end at a line that
 * starts with php_label). Returns 1 if the string was closed.
 */
static int print_php_string(const char *line, size_t len, size_t *i, char kind, int colored)
{
    size_t start = *i;
    size_t j = *i;
    int interpolate = (kind == '"' || kind == 'h');

    if (kind == 'h' || kind == 'n') {            /* closing label line */
        size_t k = j;
        while (k < len && (line[k] == ' ' || line[k] == '\t')) {
            k++;
        }
        size_t n = strlen(php_label);
        if (j == 0 && k + n <= len && strncmp(line + k, php_label, n) == 0 &&
            (k + n == len || !php_name_char(line[k + n]))) {
            emit(line, k);
            print_token(colored, COL_STRING, line + k, n);
            *i = k + n;
            return 1;
        }
    }
    while (j < len) {
        char c = line[j];
        if (c == kind && (kind == '"' || kind == '\'')) {
            j++;
            print_token(colored, COL_STRING, line + start, j - start);
            *i = j;
            return 1;
        }
        if (c == '\\' && j + 1 < len && kind != 'n' &&
            (kind != '\'' || line[j + 1] == '\'' || line[j + 1] == '\\')) {
            print_token(colored, COL_STRING, line + start, j - start);
            print_token(colored, COL_ESCAPE, line + j, 2);
            j += 2;
            start = j;
            continue;
        }
        if (interpolate && c == '$') {
            size_t at = j;
            print_token(colored, COL_STRING, line + start, j - start);
            if (print_php_variable(line, len, &j, colored)) {
                start = j;
                continue;
            }
            j = at;
            start = at;
        }
        if (interpolate && c == '{' && j + 1 < len && line[j + 1] == '$') {
            print_token(colored, COL_STRING, line + start, j - start);
            size_t k = j + 1;
            while (k < len && line[k] != '}') {
                k++;
            }
            print_token(colored, COL_KEYWORD, line + j, 1);
            print_token(colored, COL_VARIABLE, line + j + 1, k - j - 1);
            j = k;
            if (j < len) {
                print_token(colored, COL_KEYWORD, line + j, 1);
                j++;
            }
            start = j;
            continue;
        }
        j++;
    }
    print_token(colored, COL_STRING, line + start, len - start);
    *i = len;
    return 0;
}

/*
 * Colors PHP code from line[*i] until the end of the line or a closing
 * ?> (printed; php_in_code is then cleared).
 */
static void colorize_php_code(const char *line, size_t len, size_t *pi, int colored)
{
    size_t i = *pi;

    if (php_in_comment) {
        php_in_comment = !print_block_comment(line, len, &i, 0, colored);
    } else if (php_string != 0) {
        if (print_php_string(line, len, &i, php_string, colored)) {
            php_string = 0;
        }
    }

    while (i < len) {
        char c = line[i];

        if (c == ' ' || c == '\t') {
            emit(&c, 1);
            i++;
            continue;
        }

        /* End of the PHP block. */
        if (c == '?' && i + 1 < len && line[i + 1] == '>') {
            print_token(colored, COL_KEYWORD, line + i, 2);
            i += 2;
            php_in_code = 0;
            break;
        }

        /* Comments: // and # stop at the end of the line or before ?>. */
        if ((c == '/' && i + 1 < len && line[i + 1] == '/') ||
            (c == '#' && !(i + 1 < len && line[i + 1] == '['))) {
            size_t j = i;
            while (j < len && !(line[j] == '?' && j + 1 < len && line[j + 1] == '>')) {
                j++;
            }
            print_token(colored, COL_COMMENT, line + i, j - i);
            i = j;
            continue;
        }
        if (c == '/' && i + 1 < len && line[i + 1] == '*') {
            php_in_comment = !print_block_comment(line, len, &i, 2, colored);
            continue;
        }

        /* Attribute #[Route('/home')]: the name in teal. */
        if (c == '#' && i + 1 < len && line[i + 1] == '[') {
            print_token(colored, COL_PUNCT, line + i, 2);
            i += 2;
            php_expect = 't';
            continue;
        }

        /* Heredoc / nowdoc: <<<EOT, <<<"EOT", <<<'EOT'. */
        if (c == '<' && i + 3 < len && strncmp(line + i, "<<<", 3) == 0) {
            size_t j = i + 3;
            while (j < len && line[j] == ' ') {
                j++;
            }
            char q = (j < len && (line[j] == '\'' || line[j] == '"')) ? line[j] : 0;
            if (q) {
                j++;
            }
            size_t name = j;
            while (j < len && php_name_char(line[j])) {
                j++;
            }
            if (j > name && j - name < sizeof(php_label)) {
                memcpy(php_label, line + name, j - name);
                php_label[j - name] = '\0';
                if (q && j < len && line[j] == q) {
                    j++;
                }
                print_token(colored, COL_STRING, line + i, j - i);
                print_token(colored, COL_STRING, line + j, len - j);
                php_string = (q == '\'') ? 'n' : 'h';
                i = len;
                continue;
            }
        }

        /* Strings. */
        if (c == '"' || c == '\'') {
            print_token(colored, COL_STRING, line + i, 1);
            i++;
            if (!print_php_string(line, len, &i, c, colored)) {
                php_string = c;
            }
            php_expect = 0;
            continue;
        }

        /* Variable. */
        if (c == '$') {
            if (print_php_variable(line, len, &i, colored)) {
                php_expect = 0;
                continue;
            }
        }

        /* Name: keyword, function, class (also App\Models\User). */
        if (isalpha((unsigned char)c) || c == '_' || c == '\\' || (unsigned char)c >= 0x80) {
            size_t start = i;
            while (i < len && (php_name_char(line[i]) ||
                               (line[i] == '\\' && i + 1 < len && php_name_char(line[i + 1])))) {
                i++;
            }
            if (i == start) {               /* a lone backslash */
                print_token(colored, COL_PUNCT, line + i, 1);
                i++;
                continue;
            }
            size_t n = i - start;
            const char *w = line + start;
            size_t k = i;
            while (k < len && (line[k] == ' ' || line[k] == '\t')) {
                k++;
            }
            char next = k < len ? line[k] : '\0';
            int arrow = (start >= 2 && line[start - 1] == '>' && line[start - 2] == '-') ||
                        (start >= 3 && line[start - 1] == '>' && line[start - 2] == '-' && line[start - 3] == '?');
            int static_member = (start >= 2 && line[start - 1] == ':' && line[start - 2] == ':');
            int is_static_call = (k + 1 < len && line[k] == ':' && line[k + 1] == ':');

            int color;
            if (arrow || static_member) {
                color = (next == '(') ? COL_FUNCTION :
                        is_constant_name(w, n) ? COL_CONSTANT : COL_VARIABLE;
            } else if (php_expect == 'f') {
                color = COL_FUNCTION;
            } else if (php_expect == 't' && !WORD_IN_CI(php_keywords, w, n)) {
                color = COL_TYPE;
            } else if (WORD_IN_CI(php_control, w, n)) {
                color = COL_CONTROL;
            } else if (WORD_IN_CI(php_keywords, w, n)) {
                color = COL_KEYWORD;
            } else if (is_static_call) {
                color = COL_TYPE;        /* ClassName:: */
            } else if (next == '(') {
                color = COL_FUNCTION;
            } else if (is_constant_name(w, n)) {
                color = COL_CONSTANT;
            } else {
                color = COL_VARIABLE;
            }
            if (!arrow && !static_member) {
                if (WORD_IN_CI(php_type_after, w, n)) {
                    php_expect = 't';
                } else if ((n == 8 && _strnicmp(w, "function", 8) == 0) ||
                           (n == 2 && _strnicmp(w, "fn", 2) == 0)) {
                    php_expect = 'f';
                } else if (php_expect == 't' && next == ',') {
                    /* implements A, B: keep expecting class names */
                } else {
                    php_expect = 0;
                }
            }
            print_token(colored, color, w, n);
            continue;
        }

        /* Number: 42, 1_000, 0xFF, 0b101, 3.14, 1e-3. */
        if (isdigit((unsigned char)c) ||
            (c == '.' && i + 1 < len && isdigit((unsigned char)line[i + 1]))) {
            size_t start = i;
            int hex = (c == '0' && i + 1 < len && (line[i + 1] == 'x' || line[i + 1] == 'X'));
            int dot = 0;
            while (i < len) {
                char d = line[i];
                if (isalnum((unsigned char)d) || d == '_') {
                    i++;
                } else if (d == '.' && !dot && !hex && i + 1 < len && isdigit((unsigned char)line[i + 1])) {
                    dot = 1;
                    i++;
                } else if ((d == '+' || d == '-') && !hex && (line[i - 1] == 'e' || line[i - 1] == 'E')) {
                    i++;
                } else {
                    break;
                }
            }
            print_token(colored, COL_NUMBER, line + start, i - start);
            continue;
        }

        /* Run of operators and punctuation (stopping before ?> and #). */
        {
            size_t start = i;
            while (i < len) {
                char d = line[i];
                if (d == ' ' || d == '\t' || d == '"' || d == '\'' || d == '$' || d == '#' ||
                    d == '_' || d == '\\' || isalnum((unsigned char)d) || !ispunct((unsigned char)d)) {
                    break;
                }
                if (d == '?' && i + 1 < len && line[i + 1] == '>' &&
                    !(i > start && line[i - 1] == '-')) {
                    break;
                }
                if (d == '/' && i + 1 < len && (line[i + 1] == '/' || line[i + 1] == '*')) {
                    break;
                }
                if (d == '<' && i + 2 < len && line[i + 1] == '<' && line[i + 2] == '<' && i > start) {
                    break;
                }
                i++;
            }
            if (i == start) {
                emit(line + i, 1); /* any other byte: print it as is */
                i++;
                continue;
            }
            print_token(colored, COL_PUNCT, line + start, i - start);
            if (php_expect == 't' && !(i - start == 1 && line[start] == ',')) {
                php_expect = 0;
            }
        }
    }
    *pi = i;
}

static void colorize_php(const char *line, size_t len, int colored)
{
    size_t i = 0;
    while (i < len) {
        if (php_in_code) {
            colorize_php_code(line, len, &i, colored);
            continue;
        }
        /* HTML up to the next <?php, <?= or <? */
        size_t j = i;
        while (j + 1 < len && !(line[j] == '<' && line[j + 1] == '?')) {
            j++;
        }
        if (j + 1 >= len) {
            j = len;
        }
        colorize_html(line + i, j - i, colored);
        i = j;
        if (i < len) {
            size_t n = 2;
            if (i + 5 <= len && _strnicmp(line + i, "<?php", 5) == 0) {
                n = 5;
            } else if (i + 2 < len && line[i + 2] == '=') {
                n = 3;
            }
            print_token(colored, COL_KEYWORD, line + i, n);
            i += n;
            php_in_code = 1;
        }
    }
}

/*
 * Language table: maps a file extension (matched case-insensitively against
 * the end of the path) to a colorize function. "name" is a human-readable
 * label. Additional languages can be added by appending entries to this table.
 *
 * A colorize function receives the content of one line, without its
 * terminator, and must print it through print_token() / emit(); "colored"
 * tells it whether ANSI escape codes may be emitted. Lines always arrive
 * whole, however long they are (see read_line).
 *
 * A reset function, if not NULL, is called before each file to clear any
 * state carried from one line to the next (such as an open block comment).
 */
typedef void (*ColorizeFunc)(const char *line, size_t len, int colored);
typedef void (*ResetFunc)(void);

static const struct Language {
    const char *ext;
    const char *name;
    ColorizeFunc colorize;
    ResetFunc reset;
} languages[] = {
    { ".c",   "C",      colorize_c,  colorize_c_reset  },
    { ".h",   "C",      colorize_c,  colorize_c_reset  },
    { ".cpp", "C++",    colorize_c,  colorize_c_reset  },
    { ".cc",  "C++",    colorize_c,  colorize_c_reset  },
    { ".cxx", "C++",    colorize_c,  colorize_c_reset  },
    { ".hpp", "C++",    colorize_c,  colorize_c_reset  },
    { ".py",  "Python", colorize_py, colorize_py_reset },
    { ".pyw", "Python", colorize_py, colorize_py_reset },
    { ".pyi", "Python", colorize_py, colorize_py_reset },
    { ".js",  "JavaScript", colorize_js, colorize_js_reset },
    { ".mjs", "JavaScript", colorize_js, colorize_js_reset },
    { ".cjs", "JavaScript", colorize_js, colorize_js_reset },
    { ".rs",  "Rust",   colorize_rs, colorize_rs_reset },
    { ".ps1", "PowerShell", colorize_ps, colorize_ps_reset },
    { ".psm1", "PowerShell", colorize_ps, colorize_ps_reset },
    { ".psd1", "PowerShell", colorize_ps, colorize_ps_reset },
    { ".bat", "Batch",  colorize_bat, NULL },
    { ".cmd", "Batch",  colorize_bat, NULL },
    { ".cs",  "C#",     colorize_cs, colorize_cs_reset },
    { ".csx", "C#",     colorize_cs, colorize_cs_reset },
    { ".go",  "Go",     colorize_go, colorize_go_reset },
    { ".html", "HTML",  colorize_html, colorize_html_reset },
    { ".htm", "HTML",   colorize_html, colorize_html_reset },
    { ".css", "CSS",    colorize_css, colorize_css_reset },
    { ".php", "PHP",    colorize_php, colorize_php_reset },
    { ".phtml", "PHP",  colorize_php, colorize_php_reset },
};

/* Returns the language matching the file extension, or NULL. */
static const struct Language *find_language(const char *file_path)
{
    size_t path_len = strlen(file_path);
    for (size_t k = 0; k < sizeof(languages) / sizeof(languages[0]); k++) {
        size_t ext_len = strlen(languages[k].ext);
        if (ext_len <= path_len &&
            _stricmp(file_path + path_len - ext_len, languages[k].ext) == 0) {
            return &languages[k];
        }
    }
    return NULL;
}

/*
 * Output state shared by all files, as in Unix cat: line numbers continue
 * from one file to the next, and -s squeezes blank lines across files.
 */
static unsigned long line_number = 0;
static int output_at_line_start = 1;   /* the next byte starts a new output line */
static int prev_blank = 0;      /* the last line printed was empty */

/*
 * Copies a stream to standard output, applying the line options
 * (-n, -b, -s, -E) and, when lang is not NULL, syntax highlighting.
 */
/*
 * Reads one whole line, terminator included, into a buffer that grows as
 * needed, so the colorizers always see complete lines however long they
 * are. Returns the number of bytes read (0 at end of file); embedded NUL
 * bytes are kept.
 */
static size_t read_line(FILE *in, char **buf, size_t *cap)
{
    size_t len = 0;
    int c;
    while ((c = getc(in)) != EOF) {
        if (len + 1 >= *cap) {
            size_t new_cap = *cap ? *cap * 2 : 1024;
            char *grown = realloc(*buf, new_cap);
            if (grown == NULL) {
                ungetc(c, in);
                break; /* out of memory: return the line read so far */
            }
            *buf = grown;
            *cap = new_cap;
        }
        (*buf)[len++] = (char)c;
        if (c == '\n') {
            break;
        }
    }
    return len;
}

static void print_stream(FILE *in, const struct Language *lang, int colored)
{
    char *buf = NULL;
    size_t cap = 0;
    size_t len;
    while ((len = read_line(in, &buf, &cap)) > 0) {
        int has_newline = (buf[len - 1] == '\n');

        /* Split the chunk into content and line terminator ("\n" or "\r\n"). */
        size_t content = has_newline ? len - 1 : len;
        if (has_newline && content > 0 && buf[content - 1] == '\r') {
            content--;
        }

        if (output_at_line_start) {
            int blank = (content == 0 && has_newline);
            if (blank && opt.squeeze_blank && prev_blank) {
                continue; /* -s: drop repeated empty lines */
            }
            prev_blank = blank;

            int numbered = opt.number_nonblank ? !blank : opt.number;
            if (numbered) {
                out_printf("%6lu\t", ++line_number);
            }
        }

        if (lang != NULL) {
            lang->colorize(buf, content, colored);
        } else {
            emit(buf, content);
        }

        if (has_newline) {
            if (opt.show_ends) {
                out_char('$');
            }
            out_write(buf + content, len - content);
        }
        output_at_line_start = has_newline;
    }
    free(buf);
}

/*
 * Prints one file ("-" is standard input), preceded by a header line with
 * its path unless -q was given. Files are separated by a blank line.
 * In pager mode each file is captured on its own, without header (the
 * pager shows the name in its tab bar) and with line numbers starting
 * again from 1.
 * Returns EXIT_OK, EXIT_OPEN_ERROR or EXIT_READ_ERROR.
 */
static int print_file(const char *file_path, int colored)
{
    int is_stdin = (strcmp(file_path, "-") == 0);
    const char *display_name = is_stdin ? "(standard input)" : file_path;

    FILE *file = is_stdin ? stdin : fopen(file_path, "r");
    if (file == NULL) {
        fprintf(stderr, PROGRAM_NAME ": %s: cannot open file\n", file_path);
        return EXIT_OPEN_ERROR;
    }

    if (capturing) {
        memset(&capture, 0, sizeof(capture));
        line_number = 0;
        output_at_line_start = 1;
        prev_blank = 0;
    } else if (!opt.no_header) {
        /* Finish a last line without terminator before the next header. */
        if (!output_at_line_start) {
            out_char('\n');
            output_at_line_start = 1;
        }
        static int headers_printed = 0;
        if (headers_printed++ > 0) {
            out_char('\n');
        }
        out_printf("--- Contents of \"%s\" ---\n", display_name);
    }

    const struct Language *lang = (colored && !is_stdin) ? find_language(file_path) : NULL;
    if (lang != NULL && lang->reset != NULL) {
        lang->reset();
    }

    print_stream(file, lang, colored);

    int result = EXIT_OK;
    if (ferror(file)) {
        fprintf(stderr, PROGRAM_NAME ": %s: read error\n", display_name);
        result = EXIT_READ_ERROR;
    }
    if (!is_stdin) {
        fclose(file);
    }
    if (capturing) {
        capture_finish(display_name);
    }
    return result;
}

/* ------------------------------------------------------------------------
 * Wildcard expansion ("*.c", "src\*.h", "test?.txt")
 *
 * On Unix the shell expands wildcards before the program starts. Neither
 * cmd nor PowerShell does this for external programs, so cat expands them
 * itself: '*' matches any sequence of characters, '?' exactly one. Wildcards
 * are allowed only in the last path component; matching is case-insensitive
 * as in the Windows file system. Directories are skipped, and, as in Unix
 * shells, names beginning with '.' match only a pattern beginning with '.'.
 * Matches are printed in alphabetical order.
 * ------------------------------------------------------------------------ */

/* MinGW: disable the runtime's own argument globbing, cat does it itself. */
#ifdef __MINGW32__
int _dowildcard = 0;
#endif

#ifdef _WIN32
#define EXPAND_WILDCARDS 1
#else
#define EXPAND_WILDCARDS 0 /* the shell has already expanded them */
#endif

static int has_wildcard(const char *arg)
{
    return strpbrk(arg, "*?") != NULL;
}

/* Case-insensitive match of name against pattern ('*' and '?'). */
static int wild_match(const char *pattern, const char *name)
{
    const char *star = NULL;  /* position after the last '*' seen */
    const char *resume = NULL; /* name position to retry from */

    while (*name != '\0') {
        if (*pattern == '*') {
            star = ++pattern;
            resume = name;
        } else if (*pattern == '?' ||
                   tolower((unsigned char)*pattern) == tolower((unsigned char)*name)) {
            pattern++;
            name++;
        } else if (star != NULL) {
            pattern = star;   /* let the last '*' absorb one more char */
            name = ++resume;
        } else {
            return 0;
        }
    }
    while (*pattern == '*') {
        pattern++;
    }
    return *pattern == '\0';
}

static int compare_names(const void *a, const void *b)
{
    return _stricmp(*(const char *const *)a, *(const char *const *)b);
}

/*
 * Prints every file matching the wildcard pattern. Returns EXIT_OK, or
 * EXIT_OPEN_ERROR when no file matches, or the worst result of print_file().
 */
static int print_pattern(const char *pattern, int colored)
{
    /* Split "dir\name": wildcards are expanded in the name part only. */
    const char *base = pattern;
    for (const char *p = pattern; *p != '\0'; p++) {
        if (*p == '/' || *p == '\\' || *p == ':') {
            base = p + 1;
        }
    }
    size_t dir_len = (size_t)(base - pattern);
    if (memchr(pattern, '*', dir_len) != NULL ||
        memchr(pattern, '?', dir_len) != NULL) {
        fprintf(stderr, PROGRAM_NAME ": %s: wildcards are supported only in "
                "the file name, not in directory names\n", pattern);
        return EXIT_OPEN_ERROR;
    }

    char **names = NULL;
    size_t count = 0, capacity = 0;

#ifdef _WIN32
    WIN32_FIND_DATAA data;
    HANDLE find = FindFirstFileA(pattern, &data);
    if (find != INVALID_HANDLE_VALUE) {
        do {
            const char *name = data.cFileName;
            if ((data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ||
                (name[0] == '.' && base[0] != '.') ||
                /* FindFirstFile also matches 8.3 short names ("*.htm"
                   finds "x.html"): check the long name again. */
                !wild_match(base, name)) {
                continue;
            }
            if (count == capacity) {
                capacity = capacity ? capacity * 2 : 16;
                char **grown = realloc(names, capacity * sizeof(*names));
                if (grown == NULL) {
                    break;
                }
                names = grown;
            }
            char *path = malloc(dir_len + strlen(name) + 1);
            if (path == NULL) {
                break;
            }
            memcpy(path, pattern, dir_len);
            strcpy(path + dir_len, name);
            names[count++] = path;
        } while (FindNextFileA(find, &data));
        FindClose(find);
    }
#endif

    if (count == 0) {
        fprintf(stderr, PROGRAM_NAME ": %s: no files match\n", pattern);
        free(names);
        return EXIT_OPEN_ERROR;
    }

    qsort(names, count, sizeof(*names), compare_names);

    int worst = EXIT_OK;
    for (size_t i = 0; i < count; i++) {
        int result = print_file(names[i], colored);
        if (result > worst) {
            worst = result;
        }
        free(names[i]);
    }
    free(names);
    return worst;
}

/* ------------------------------------------------------------------------
 * Pager (-l, --less)
 *
 * In pager mode the whole output (headers, line numbers, colors) is first
 * captured in memory (see out_write), then shown by an interactive viewer
 * modeled on the Unix "less" command:
 *   - it runs on the console's alternate screen, so the original screen is
 *     restored when the pager exits;
 *   - long lines are wrapped to the window width; the window can be resized;
 *   - keys follow less: j/k, Space/b, d/u, g/G, /pattern, ?pattern, n/N,
 *     numeric prefixes, h for help, q to quit (see pager_help_text);
 *   - with several files, each file is a tab in a bar at the top of the
 *     screen: Tab / Shift+Tab (or :n / :p) switch file, Alt+1..9 jump to
 *     file N, x closes the current file. Every tab keeps its own position;
 *     the search pattern is shared, and when a search finds nothing more in
 *     the current file the pager asks whether to search the other files.
 *
 * The pager is available on Windows only. When standard output is not a
 * console (redirected to a file or a pipe), -l is ignored and the text is
 * printed as usual, like less does.
 * ---------------------------------------------------------------------- */

#ifdef _WIN32

/* Key codes returned by pager_read_key() for non-character keys. */
enum {
    KEY_UP = 0x10000, KEY_DOWN, KEY_PGUP, KEY_PGDN, KEY_HOME, KEY_END,
    KEY_RESIZE, KEY_BACKTAB, KEY_NONE,
    KEY_ALT_1, /* KEY_ALT_1 + n - 1 = Alt+n, for n = 1..9 */
    KEY_ALT_9 = KEY_ALT_1 + 8
};

/* One screen row: a slice of a captured line, wrapped to the window width. */
typedef struct {
    size_t start;     /* offset of the row in the text */
    size_t len;       /* length in bytes, escape codes included */
    size_t line;      /* index of the logical line it belongs to */
    char sgr[24];     /* color active at the row start (for wrapped rows) */
} PagerRow;

typedef struct {
    const char *text;   /* captured text */
    size_t text_len;
    const char *title;  /* shown in the status line and in the tab */
    PagerRow *rows;     /* NULL until the text is wrapped */
    size_t row_count;
    size_t line_count;  /* logical lines */
    int width;          /* window size the rows were wrapped for */
    int height;         /* (status line and tab bar included) */
    int bar;            /* screen rows used by the tab bar: 0 or 1 */
    size_t top;         /* index of the first row on screen */
    char message[160];  /* one-shot message for the status line */
} Pager;

static HANDLE pager_in;   /* console input (CONIN$) */
static HANDLE pager_out;  /* console output */

/* The open files (tabs) and the selected one. */
static Pager *tabs;
static int tab_count;
static int tab_current;

/* Search state, shared by all tabs. */
static char search_pattern[256]; /* last search pattern ("" = none) */
static int search_backward;      /* direction of the last search */

/* Gets the size of the visible console window. */
static void pager_window_size(int *width, int *height)
{
    CONSOLE_SCREEN_BUFFER_INFO info;
    if (GetConsoleScreenBufferInfo(pager_out, &info)) {
        *width = info.srWindow.Right - info.srWindow.Left + 1;
        *height = info.srWindow.Bottom - info.srWindow.Top + 1;
    } else {
        *width = 80;
        *height = 25;
    }
    if (*width < 10) {
        *width = 10;
    }
    if (*height < 2) {
        *height = 2;
    }
}

/* Returns the length of the ANSI escape sequence at s (0 if none). */
static size_t escape_length(const char *s, size_t n)
{
    if (n < 2 || s[0] != '\x1b' || s[1] != '[') {
        return 0;
    }
    for (size_t i = 2; i < n; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c >= 0x40 && c <= 0x7e) {
            return i + 1;
        }
    }
    return n;
}

/* Display width of the byte c at column col (UTF-8 continuation bytes = 0). */
static int char_width(unsigned char c, int col)
{
    if (c == '\t') {
        return 8 - col % 8;
    }
    if ((c & 0xC0) == 0x80) {
        return 0;
    }
    return 1;
}

/* Appends a row to the pager's row table. Returns 0 on success. */
static int pager_add_row(Pager *p, size_t *cap, size_t start, size_t len,
                         size_t line, const char *sgr)
{
    if (p->row_count == *cap) {
        size_t new_cap = *cap ? *cap * 2 : 1024;
        PagerRow *rows = realloc(p->rows, new_cap * sizeof(*rows));
        if (rows == NULL) {
            return -1;
        }
        p->rows = rows;
        *cap = new_cap;
    }
    PagerRow *r = &p->rows[p->row_count++];
    r->start = start;
    r->len = len;
    r->line = line;
    snprintf(r->sgr, sizeof(r->sgr), "%s", sgr);
    return 0;
}

/*
 * Splits the text into screen rows of at most p->width columns. The color
 * active where a line is wrapped is remembered, so the continuation row
 * starts with the same color. Returns 0 on success.
 */
static int pager_wrap(Pager *p)
{
    size_t cap = 0;
    p->row_count = 0;
    p->line_count = 0;

    size_t pos = 0;
    while (pos < p->text_len || p->line_count == 0) {
        /* Find the end of this logical line. */
        size_t end = pos;
        while (end < p->text_len && p->text[end] != '\n') {
            end++;
        }
        size_t content_end = end;
        if (content_end > pos && p->text[content_end - 1] == '\r') {
            content_end--;
        }

        char sgr[24] = "";
        char row_sgr[24] = "";
        size_t row_start = pos;
        int col = 0;
        size_t i = pos;
        while (i < content_end) {
            size_t esc = escape_length(p->text + i, content_end - i);
            if (esc > 0) {
                if (p->text[i + esc - 1] == 'm') {
                    if (esc <= 4) {   /* ESC[m or ESC[0m: reset */
                        sgr[0] = '\0';
                    } else if (esc < sizeof(sgr)) {
                        memcpy(sgr, p->text + i, esc);
                        sgr[esc] = '\0';
                    }
                }
                i += esc;
                continue;
            }
            int w = char_width((unsigned char)p->text[i], col);
            if (col > 0 && col + w > p->width) {
                if (pager_add_row(p, &cap, row_start, i - row_start, p->line_count, row_sgr) != 0) {
                    return -1;
                }
                row_start = i;
                memcpy(row_sgr, sgr, sizeof(sgr));
                col = 0;
                w = char_width((unsigned char)p->text[i], col);
            }
            col += w;
            i++;
        }
        if (pager_add_row(p, &cap, row_start, content_end - row_start, p->line_count, row_sgr) != 0) {
            return -1;
        }
        p->line_count++;

        if (end >= p->text_len) {
            break;
        }
        pos = end + 1;
        if (pos >= p->text_len) {
            break; /* text ends with a newline: no extra empty line */
        }
    }
    return 0;
}

/*
 * Number of text rows on screen: the last screen line is the status line,
 * and with several files the first one is the tab bar.
 */
static size_t pager_page(const Pager *p)
{
    int rows = p->height - 1 - p->bar;
    return rows > 0 ? (size_t)rows : 1;
}

/* Largest valid value of p->top. */
static size_t pager_max_top(const Pager *p)
{
    size_t page = pager_page(p);
    return p->row_count > page ? p->row_count - page : 0;
}

static void pager_set_top(Pager *p, long long top)
{
    long long max = (long long)pager_max_top(p);
    if (top > max) {
        top = max;
    }
    if (top < 0) {
        top = 0;
    }
    p->top = (size_t)top;
}

/* Index of the first row of logical line `line` (0-based). */
static size_t pager_row_of_line(const Pager *p, size_t line)
{
    for (size_t r = 0; r < p->row_count; r++) {
        if (p->rows[r].line >= line) {
            return r;
        }
    }
    return p->row_count ? p->row_count - 1 : 0;
}

/*
 * Copies the visible characters of a row (escape codes removed) into plain,
 * at most plain_size - 1 bytes. Returns the number of bytes copied.
 */
static size_t pager_row_plain(const Pager *p, size_t r, char *plain, size_t plain_size)
{
    const PagerRow *row = &p->rows[r];
    const char *s = p->text + row->start;
    size_t n = 0;
    for (size_t i = 0; i < row->len && n + 1 < plain_size; ) {
        size_t esc = escape_length(s + i, row->len - i);
        if (esc > 0) {
            i += esc;
            continue;
        }
        plain[n++] = s[i++];
    }
    plain[n] = '\0';
    return n;
}

/* Searches are case-insensitive when the pattern has no uppercase letter. */
static int pattern_ignores_case(const char *pattern)
{
    for (const char *c = pattern; *c; c++) {
        if (isupper((unsigned char)*c)) {
            return 0;
        }
    }
    return 1;
}

/* Returns the offset of pattern in s at or after `from`, or -1. */
static long find_in(const char *s, size_t n, const char *pattern, size_t from, int icase)
{
    size_t m = strlen(pattern);
    if (m == 0 || m > n) {
        return -1;
    }
    for (size_t i = from; i + m <= n; i++) {
        size_t k = 0;
        while (k < m) {
            unsigned char a = (unsigned char)s[i + k];
            unsigned char b = (unsigned char)pattern[k];
            if (icase) {
                a = (unsigned char)tolower(a);
                b = (unsigned char)tolower(b);
            }
            if (a != b) {
                break;
            }
            k++;
        }
        if (k == m) {
            return (long)i;
        }
    }
    return -1;
}

/*
 * Draws one row: tabs are expanded to spaces and matches of the current
 * search pattern are shown in reverse video.
 */
static void pager_draw_row(const Pager *p, Buffer *frame, size_t r)
{
    const PagerRow *row = &p->rows[r];
    const char *s = p->text + row->start;

    /* Find the matches in the visible text of the row. */
    char plain[4096];
    size_t plain_len = pager_row_plain(p, r, plain, sizeof(plain));
    unsigned char in_match[4096];
    memset(in_match, 0, plain_len);
    if (search_pattern[0] != '\0') {
        int icase = pattern_ignores_case(search_pattern);
        size_t m = strlen(search_pattern);
        long at = find_in(plain, plain_len, search_pattern, 0, icase);
        while (at >= 0) {
            memset(in_match + at, 1, m);
            at = find_in(plain, plain_len, search_pattern, (size_t)at + m, icase);
        }
    }

    buf_write(frame, row->sgr, strlen(row->sgr));
    int col = 0;
    int reverse = 0;
    size_t v = 0; /* index into plain */
    for (size_t i = 0; i < row->len; ) {
        size_t esc = escape_length(s + i, row->len - i);
        if (esc > 0) {
            buf_write(frame, s + i, esc);
            if (reverse) {
                buf_write(frame, "\x1b[7m", 4); /* a color reset clears it */
            }
            i += esc;
            continue;
        }
        int want = (v < plain_len) && in_match[v];
        if (want != reverse) {
            buf_write(frame, want ? "\x1b[7m" : "\x1b[27m", want ? 4 : 5);
            reverse = want;
        }
        unsigned char c = (unsigned char)s[i];
        if (c == '\t') {
            int w = char_width(c, col);
            buf_write(frame, "        ", (size_t)w);
            col += w;
        } else {
            buf_write(frame, s + i, 1);
            col += char_width(c, col);
        }
        i++;
        v++;
    }
    buf_write(frame, "\x1b[0m", 4);
}

/* Name shown in a tab: the file name without its directory. */
static const char *tab_label(const Pager *t)
{
    const char *name = t->title;
    for (const char *c = t->title; *c != '\0'; c++) {
        if (*c == '/' || *c == '\\' || *c == ':') {
            name = c + 1;
        }
    }
    return *name != '\0' ? name : t->title;
}

/* Width of tab i in the bar: " N name " (names longer than 30 cut). */
static int tab_width(int i)
{
    char number[16];
    int digits = snprintf(number, sizeof(number), "%d", i + 1);
    size_t len = strlen(tab_label(&tabs[i]));
    return digits + (int)(len > 30 ? 30 : len) + 3;
}

/*
 * Draws the tab bar on the first screen line: one tab per file, numbered
 * from 1, the current one in reverse video. When the tabs do not fit, the
 * bar scrolls to keep the current tab visible; '<' and '>' mark hidden tabs.
 */
static void pager_draw_tabs(const Pager *p, Buffer *frame)
{
    int avail = p->width - 3; /* room for the '<' and '>' markers */
    int first = 0;
    for (;;) {
        int used = 0;
        for (int i = first; i <= tab_current; i++) {
            used += tab_width(i) + 1;
        }
        if (used <= avail || first == tab_current) {
            break;
        }
        first++;
    }

    buf_write(frame, "\x1b[1;1H\x1b[0m\x1b[2K", 13);
    buf_write(frame, first > 0 ? "\x1b[90m<\x1b[0m" : " ", first > 0 ? 11 : 1);
    int col = 1;
    int last = first;
    for (int i = first; i < tab_count; i++) {
        int w = tab_width(i);
        if (col + w + 1 > avail + 1 && i > first) {
            break;
        }
        const char *label = tab_label(&tabs[i]);
        size_t len = strlen(label);
        buf_write(frame, i == tab_current ? "\x1b[1;7m" : "\x1b[90m", i == tab_current ? 6 : 5);
        if (len > 30) {
            buf_printf(frame, " %d ...%s ", i + 1, label + len - 27);
        } else {
            buf_printf(frame, " %d %s ", i + 1, label);
        }
        buf_write(frame, "\x1b[0m ", 5);
        col += w + 1;
        last = i;
    }
    if (last < tab_count - 1) {
        buf_write(frame, "\x1b[90m>\x1b[0m", 11);
    }
}

/* Redraws the whole screen, ending with the status line. */
static void pager_draw(Pager *p, const char *prompt)
{
    Buffer frame = { NULL, 0, 0 };
    buf_write(&frame, "\x1b[?25l", 6); /* hide the cursor while drawing */

    if (p->bar) {
        pager_draw_tabs(p, &frame);
    }
    size_t page = pager_page(p);
    for (size_t y = 0; y < page; y++) {
        buf_printf(&frame, "\x1b[%u;1H\x1b[0m\x1b[2K", (unsigned)(y + 1 + (size_t)p->bar));
        size_t r = p->top + y;
        if (r < p->row_count) {
            pager_draw_row(p, &frame, r);
        } else {
            buf_write(&frame, "~", 1); /* past the end, as in less */
        }
    }

    /* Status line (never written up to the last column, to avoid scrolling). */
    char status[512];
    if (prompt != NULL) {
        snprintf(status, sizeof(status), "%s", prompt);
    } else if (p->message[0] != '\0') {
        snprintf(status, sizeof(status), "%s", p->message);
    } else {
        size_t last = p->top + page;
        if (last > p->row_count) {
            last = p->row_count;
        }
        size_t first_line = p->row_count ? p->rows[p->top].line + 1 : 0;
        size_t last_line = last ? p->rows[last - 1].line + 1 : 0;
        unsigned percent = p->row_count ? (unsigned)(last * 100 / p->row_count) : 100;
        int at_end = (p->top >= pager_max_top(p));
        char file_of[32] = "";
        if (p->bar) {
            snprintf(file_of, sizeof(file_of), "  (file %d of %d)", tab_current + 1, tab_count);
        }
        snprintf(status, sizeof(status), "%s%s  lines %zu-%zu/%zu  %u%%%s  (h: help, %sq: quit)",
                 p->title, file_of, first_line, last_line, p->line_count, percent,
                 at_end ? "  (END)" : "", p->bar ? "Tab: next file, " : "");
    }
    size_t status_len = strlen(status);
    if (status_len > (size_t)p->width - 1) {
        status_len = (size_t)p->width - 1;
    }
    buf_printf(&frame, "\x1b[%d;1H\x1b[0m\x1b[2K", p->height);
    if (prompt != NULL) {
        buf_write(&frame, status, status_len);
        buf_write(&frame, "\x1b[?25h", 6); /* show the cursor at the prompt */
    } else {
        buf_write(&frame, "\x1b[7m", 4);
        buf_write(&frame, status, status_len);
        buf_write(&frame, "\x1b[0m", 4);
    }

    fwrite(frame.data, 1, frame.len, stdout);
    fflush(stdout);
    free(frame.data);
}

static void pager_fit(Pager *p, int with_tabs);

/* Waits for a key press and returns a character or a KEY_* code. */
static int pager_read_key(void)
{
    for (;;) {
        INPUT_RECORD rec;
        DWORD count = 0;
        if (!ReadConsoleInputW(pager_in, &rec, 1, &count) || count == 0) {
            return 'q'; /* input closed: leave the pager */
        }
        if (rec.EventType == WINDOW_BUFFER_SIZE_EVENT) {
            return KEY_RESIZE;
        }
        if (rec.EventType != KEY_EVENT || !rec.Event.KeyEvent.bKeyDown) {
            continue;
        }
        DWORD state = rec.Event.KeyEvent.dwControlKeyState;
        WORD vk = rec.Event.KeyEvent.wVirtualKeyCode;
        int alt = (state & (LEFT_ALT_PRESSED | RIGHT_ALT_PRESSED)) != 0;
        int ctrl = (state & (LEFT_CTRL_PRESSED | RIGHT_CTRL_PRESSED)) != 0;
        if (alt && !ctrl && vk >= '1' && vk <= '9') {  /* not AltGr */
            return KEY_ALT_1 + (vk - '1');
        }
        if (vk == VK_TAB) {
            return (state & SHIFT_PRESSED) ? KEY_BACKTAB : '\t';
        }
        switch (vk) {
        case VK_UP:    return KEY_UP;
        case VK_DOWN:  return KEY_DOWN;
        case VK_PRIOR: return KEY_PGUP;
        case VK_NEXT:  return KEY_PGDN;
        case VK_HOME:  return KEY_HOME;
        case VK_END:   return KEY_END;
        default:       break;
        }
        WCHAR ch = rec.Event.KeyEvent.uChar.UnicodeChar;
        if (ch != 0) {
            return (int)ch;
        }
    }
}

/*
 * Reads a line on the status line after the prompt character (e.g. '/').
 * Returns 1 if confirmed with Enter, 0 if cancelled (Esc, or Backspace on
 * an empty line). The text is stored in UTF-8.
 */
static int pager_read_line(Pager *p, char prefix, char *out, size_t out_size)
{
    size_t n = 0;
    out[0] = '\0';
    for (;;) {
        char prompt[300];
        snprintf(prompt, sizeof(prompt), "%c%s", prefix, out);
        pager_draw(p, prompt);

        int key = pager_read_key();
        if (key == '\r' || key == '\n') {
            return 1;
        }
        if (key == 27 || key == 3) {          /* Esc, Ctrl+C */
            return 0;
        }
        if (key == 8) {                       /* Backspace */
            if (n == 0) {
                return 0;
            }
            do {                              /* remove one UTF-8 character */
                n--;
            } while (n > 0 && ((unsigned char)out[n] & 0xC0) == 0x80);
            out[n] = '\0';
            continue;
        }
        if (key == KEY_RESIZE) {
            pager_fit(p, p->bar);
            continue;
        }
        if (key >= 32 && key < 0x10000) {
            WCHAR wc = (WCHAR)key;
            char utf8[8];
            int len = WideCharToMultiByte(CP_UTF8, 0, &wc, 1, utf8, sizeof(utf8), NULL, NULL);
            if (len > 0 && n + (size_t)len < out_size) {
                memcpy(out + n, utf8, (size_t)len);
                n += (size_t)len;
                out[n] = '\0';
            }
        }
    }
}

/*
 * Wraps the text of p for the current window size, if not done yet or if
 * the window (or the tab bar) changed, keeping the same top line.
 */
static void pager_fit(Pager *p, int with_tabs)
{
    int width, height;
    pager_window_size(&width, &height);
    int bar = (with_tabs && tab_count > 1) ? 1 : 0;
    if (p->rows != NULL && width == p->width && height == p->height && bar == p->bar) {
        return;
    }
    size_t line = p->rows != NULL && p->row_count ? p->rows[p->top].line : 0;
    p->width = width;
    p->height = height;
    p->bar = bar;
    if (pager_wrap(p) != 0) {
        p->row_count = 0;
    }
    pager_set_top(p, (long long)pager_row_of_line(p, line));
}

/*
 * Searches p for search_pattern from row `from` (included) in the given
 * direction. Returns the row of the first match, or -1.
 */
static long long pager_find_row(const Pager *p, long long from, int backward)
{
    int icase = pattern_ignores_case(search_pattern);
    char plain[4096];
    for (long long r = from; r >= 0 && r < (long long)p->row_count; r += backward ? -1 : 1) {
        size_t n = pager_row_plain(p, (size_t)r, plain, sizeof(plain));
        if (find_in(plain, n, search_pattern, 0, icase) >= 0) {
            return r;
        }
    }
    return -1;
}

/*
 * Searches for search_pattern starting from the row after (or before) the
 * top row, and moves the first match to the top of the screen. Returns 1 if
 * found, 0 if not (p->message then says why).
 */
static int pager_search(Pager *p, int backward)
{
    if (search_pattern[0] == '\0') {
        snprintf(p->message, sizeof(p->message), "No previous search pattern");
        return 0;
    }
    long long r = pager_find_row(p, (long long)p->top + (backward ? -1 : 1), backward);
    if (r >= 0) {
        p->top = (size_t)r;  /* the match goes on the first screen line */
        return 1;
    }
    snprintf(p->message, sizeof(p->message), "Pattern not found");
    return 0;
}

/*
 * Called when a search found nothing more in the current tab: asks whether
 * to search the other files and, if so, opens the next file (in the search
 * direction, wrapping around) that contains the pattern, at its first
 * (or, searching backward, last) match. Returns the tab now selected.
 */
static Pager *pager_search_other_files(Pager *p, int backward)
{
    p->message[0] = '\0'; /* drop the "Pattern not found" of this tab */
    pager_draw(p, "Pattern not found in this file. Search the other files? (y/n)");
    int key;
    do {
        key = pager_read_key();
    } while (key == KEY_RESIZE);
    if (key != 'y' && key != 'Y') {
        snprintf(p->message, sizeof(p->message), "Pattern not found");
        return p;
    }
    for (int k = 1; k < tab_count; k++) {
        int i = backward ? (tab_current - k + tab_count) % tab_count
                         : (tab_current + k) % tab_count;
        Pager *t = &tabs[i];
        pager_fit(t, 1);
        long long r = backward ? pager_find_row(t, (long long)t->row_count - 1, 1)
                               : pager_find_row(t, 0, 0);
        if (r >= 0) {
            tab_current = i;
            t->top = (size_t)r;
            t->message[0] = '\0';
            return t;
        }
    }
    snprintf(p->message, sizeof(p->message), "Pattern not found in any file");
    return p;
}

static const char pager_help_text[] =
"\n"
"                   SUMMARY OF " PACKAGE_NAME " PAGER COMMANDS (" PROGRAM_NAME " -l)\n"
"\n"
"  Commands marked with * may be preceded by a number, N.\n"
"\n"
"  MOVING\n"
"\n"
"  j  e  Down  Enter  ^N  ^E   *  Forward  one line   (or N lines).\n"
"  k  y  Up  ^P  ^Y  ^K        *  Backward one line   (or N lines).\n"
"  f  Space  PgDn  ^F  ^V      *  Forward  one window (or N lines).\n"
"  b  PgUp  ^B                 *  Backward one window (or N lines).\n"
"  d  ^D                          Forward  one half-window.\n"
"  u  ^U                          Backward one half-window.\n"
"  g  <  Home                  *  Go to first line in file (or line N).\n"
"  G  >  End                   *  Go to last line in file  (or line N).\n"
"  p  %                        *  Go to beginning of file  (or N percent into file).\n"
"\n"
"  SEARCHING\n"
"\n"
"  /pattern                       Search forward  for a line containing the pattern.\n"
"  ?pattern                       Search backward for a line containing the pattern.\n"
"  n                              Repeat previous search.\n"
"  N                              Repeat previous search in reverse direction.\n"
"\n"
"  The search ignores case when the pattern has no uppercase letters.\n"
"  An empty pattern repeats the previous search. Matches are highlighted.\n"
"  With several files, when there are no more matches in the current file\n"
"  the pager asks whether to search the other files (y/n).\n"
"\n"
"  FILES (when several files are open, one tab per file)\n"
"\n"
"  Tab  :n                        Go to the next file.\n"
"  Shift+Tab  :p                  Go to the previous file.\n"
"  Alt+1 ... Alt+9                Go to file N of the tab bar.\n"
"  :x                             Go to the first file.\n"
"  x  :d                          Close the current file (the last one: exit).\n"
"\n"
"  Each file keeps its own position; the search pattern is shared.\n"
"\n"
"  OTHER\n"
"\n"
"  h  H                           Display this help.\n"
"  =  ^G                          Print the current position.\n"
"  r  ^R  ^L                      Repaint the screen.\n"
"  q  Q                           Exit (from this help: back to the text).\n";

/* Selects tab i (wrapping around) and returns it, fitted to the window. */
static Pager *pager_select(int i)
{
    tab_current = ((i % tab_count) + tab_count) % tab_count;
    Pager *t = &tabs[tab_current];
    pager_fit(t, 1);
    return t;
}

/*
 * Closes the current tab. Returns the tab now selected, or NULL when the
 * last file was closed.
 */
static Pager *pager_close_current(void)
{
    if (tab_count <= 1) {
        return NULL;
    }
    free(tabs[tab_current].rows);
    memmove(&tabs[tab_current], &tabs[tab_current + 1],
            (size_t)(tab_count - tab_current - 1) * sizeof(*tabs));
    tab_count--;
    if (tab_current >= tab_count) {
        tab_current = tab_count - 1;
    }
    Pager *t = pager_select(tab_current);
    if (tab_count == 1) {
        snprintf(t->message, sizeof(t->message), "File closed: one file left");
    } else {
        snprintf(t->message, sizeof(t->message), "File closed: %d files left", tab_count);
    }
    return t;
}

/*
 * Main loop of the pager. With with_tabs, it shows the open files (tabs[])
 * starting from tabs[tab_current]; otherwise it shows the single text p
 * (used for the help screen, shown over the files).
 */
static void pager_run(Pager *p, int with_tabs)
{
    if (with_tabs) {
        p = pager_select(tab_current);
    } else {
        pager_fit(p, 0);
    }

    long count = 0;      /* numeric prefix being typed, 0 = none */
    for (;;) {
        char prompt[40];
        if (count > 0) {
            snprintf(prompt, sizeof(prompt), ":%ld", count);
            pager_draw(p, prompt);
        } else {
            pager_draw(p, NULL);
        }
        p->message[0] = '\0';

        int key = pager_read_key();
        if (key >= '0' && key <= '9') {
            if (count < 100000000L) {
                count = count * 10 + (key - '0');
            }
            continue;
        }

        long n = count;       /* the number typed before the command */
        count = 0;
        size_t page = pager_page(p);
        size_t half = page / 2 ? page / 2 : 1;

        int multi = with_tabs && tab_count > 1;

        switch (key) {
        case 'q': case 'Q':
            return;

        case '\t':
            if (multi) {
                p = pager_select(tab_current + 1);
            }
            break;

        case KEY_BACKTAB:
            if (multi) {
                p = pager_select(tab_current - 1);
            }
            break;

        case ':': {                     /* less-style file commands */
            if (!with_tabs) {
                break;
            }
            pager_draw(p, ":");
            int sub = pager_read_key();
            if (sub == 'n' && multi) {
                p = pager_select(tab_current + 1);
            } else if (sub == 'p' && multi) {
                p = pager_select(tab_current - 1);
            } else if (sub == 'x' && multi) {
                p = pager_select(0);
            } else if (sub == 'd') {
                p = pager_close_current();
                if (p == NULL) {
                    return;
                }
            }
            break;
        }

        case 'x':
            if (with_tabs) {
                p = pager_close_current();
                if (p == NULL) {
                    return;         /* the last file was closed */
                }
            }
            break;

        case 'j': case 'e': case '\r': case '\n': case 14 /* ^N */: case 5 /* ^E */:
        case KEY_DOWN:
            pager_set_top(p, (long long)p->top + (n ? n : 1));
            break;

        case 'k': case 'y': case 16 /* ^P */: case 25 /* ^Y */: case 11 /* ^K */:
        case KEY_UP:
            pager_set_top(p, (long long)p->top - (n ? n : 1));
            break;

        case 'f': case ' ': case 6 /* ^F */: case 22 /* ^V */: case KEY_PGDN:
            pager_set_top(p, (long long)p->top + (n ? (size_t)n : page));
            break;

        case 'b': case 2 /* ^B */: case KEY_PGUP:
            pager_set_top(p, (long long)p->top - (long long)(n ? (size_t)n : page));
            break;

        case 'd': case 4 /* ^D */:
            pager_set_top(p, (long long)p->top + half);
            break;

        case 'u': case 21 /* ^U */:
            pager_set_top(p, (long long)p->top - (long long)half);
            break;

        case 'g': case '<': case KEY_HOME:
            pager_set_top(p, n ? (long long)pager_row_of_line(p, (size_t)n - 1) : 0);
            break;

        case 'G': case '>': case KEY_END:
            pager_set_top(p, n ? (long long)pager_row_of_line(p, (size_t)n - 1)
                               : (long long)pager_max_top(p));
            break;

        case 'p': case '%':
            pager_set_top(p, (long long)(p->row_count * (size_t)(n > 100 ? 100 : n) / 100));
            break;

        case '/': case '?': case 'n': case 'N': {
            int backward;
            if (key == '/' || key == '?') {
                char pattern[sizeof(search_pattern)];
                if (!pager_read_line(p, (char)key, pattern, sizeof(pattern))) {
                    break;
                }
                if (pattern[0] != '\0') {
                    memcpy(search_pattern, pattern, sizeof(pattern));
                }
                search_backward = (key == '?');
                backward = search_backward;
            } else {
                backward = (key == 'n') ? search_backward : !search_backward;
            }
            if (!pager_search(p, backward) && multi && search_pattern[0] != '\0') {
                p = pager_search_other_files(p, backward);
            }
            break;
        }

        case 'h': case 'H': {
            Pager help;
            memset(&help, 0, sizeof(help));
            help.text = pager_help_text;
            help.text_len = sizeof(pager_help_text) - 1;
            help.title = "HELP -- press q when done";
            pager_run(&help, 0);
            free(help.rows);
            pager_fit(p, with_tabs);
            break;
        }

        case '=': case 7 /* ^G */: {
            size_t line = p->row_count ? p->rows[p->top].line + 1 : 0;
            snprintf(p->message, sizeof(p->message), "%s  line %zu of %zu  byte %zu of %zu",
                     p->title, line, p->line_count,
                     p->row_count ? p->rows[p->top].start : 0, p->text_len);
            break;
        }

        case KEY_RESIZE: case 'r': case 18 /* ^R */: case 12 /* ^L */:
            pager_fit(p, with_tabs);
            break;

        default:
            if (multi && key >= KEY_ALT_1 && key <= KEY_ALT_9) {
                if (key - KEY_ALT_1 < tab_count) {
                    p = pager_select(key - KEY_ALT_1);
                } else {
                    snprintf(p->message, sizeof(p->message),
                             "There is no file %d (%d files open)", key - KEY_ALT_1 + 1, tab_count);
                }
            }
        }
    }
}

/*
 * Shows the captured files in the pager, one tab per file. Returns 1 if the
 * pager ran, 0 if it could not start (the caller then prints the text).
 */
static int pager_show(const PagerDoc *files, int count)
{
    pager_out = GetStdHandle(STD_OUTPUT_HANDLE);
    pager_in = CreateFileA("CONIN$", GENERIC_READ | GENERIC_WRITE,
                           FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                           OPEN_EXISTING, 0, NULL);
    if (pager_in == INVALID_HANDLE_VALUE) {
        return 0;
    }
    DWORD in_mode = 0;
    if (!GetConsoleMode(pager_in, &in_mode) || !enable_console_ansi()) {
        CloseHandle(pager_in);
        return 0;
    }

    /* Raw keyboard input: no line editing, no echo, Ctrl+C read as a key. */
    SetConsoleMode(pager_in, ENABLE_WINDOW_INPUT | ENABLE_EXTENDED_FLAGS);
    fputs("\x1b[?1049h", stdout); /* switch to the alternate screen */

    tabs = calloc((size_t)count, sizeof(*tabs));
    if (tabs == NULL) {
        fputs("\x1b[?1049l", stdout);
        SetConsoleMode(pager_in, in_mode);
        CloseHandle(pager_in);
        return 0;
    }
    for (int i = 0; i < count; i++) {
        tabs[i].text = files[i].text != NULL ? files[i].text : "";
        tabs[i].text_len = files[i].len;
        tabs[i].title = files[i].title;
    }
    tab_count = count;
    tab_current = 0;
    pager_run(&tabs[0], 1);
    for (int i = 0; i < tab_count; i++) {
        free(tabs[i].rows);
    }
    free(tabs);

    fputs("\x1b[0m\x1b[?25h\x1b[?1049l", stdout); /* restore the screen */
    fflush(stdout);
    SetConsoleMode(pager_in, in_mode);
    CloseHandle(pager_in);
    return 1;
}

/* Returns 1 if standard output is a console, where the pager can run. */
static int pager_available(void)
{
    DWORD mode;
    return GetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE), &mode) != 0;
}

#else /* !_WIN32 */

static int pager_available(void)
{
    return 0; /* the pager is implemented for the Windows console only */
}

static int pager_show(const PagerDoc *files, int count)
{
    (void)files; (void)count;
    return 0;
}

#endif /* _WIN32 */

/*
 * Parses the value of --color=WHEN. Returns 0 on success, -1 if invalid.
 */
static int parse_color_mode(const char *value, enum ColorMode *mode)
{
    if (strcmp(value, "auto") == 0) {
        *mode = COLOR_AUTO;
    } else if (strcmp(value, "always") == 0) {
        *mode = COLOR_ALWAYS;
    } else if (strcmp(value, "never") == 0) {
        *mode = COLOR_NEVER;
    } else {
        return -1;
    }
    return 0;
}

/*
 * Entry point.
 *
 * Arguments are parsed Unix-style: options and file names may be mixed,
 * short options may be combined ("-nE"), "--" ends the options and "-" is
 * standard input. With no file names, or with -h/--help, the help text is
 * printed; with -V/--version, the version.
 *
 * Exit code: EXIT_USAGE for a bad option, otherwise EXIT_OK if every file
 * was printed or the highest error code met while printing them.
 */
int main(int argc, char *argv[])
{
    const char **files = malloc(sizeof(*files) * (size_t)argc);
    if (files == NULL) {
        fprintf(stderr, PROGRAM_NAME ": memory exhausted\n");
        return EXIT_USAGE;
    }
    int file_count = 0;
    int show_help = 0;
    int show_version = 0;
    int end_of_options = 0;

    for (int a = 1; a < argc; a++) {
        const char *arg = argv[a];

        /* File name: a plain argument, "-", or anything after "--". */
        if (end_of_options || arg[0] != '-' || arg[1] == '\0') {
            files[file_count++] = arg;
            continue;
        }

        /* Long option. */
        if (arg[1] == '-') {
            const char *name = arg + 2;
            if (*name == '\0') {
                end_of_options = 1;
            } else if (strcmp(name, "help") == 0) {
                show_help = 1;
            } else if (strcmp(name, "version") == 0) {
                show_version = 1;
            } else if (strcmp(name, "number") == 0) {
                opt.number = 1;
            } else if (strcmp(name, "number-nonblank") == 0) {
                opt.number_nonblank = 1;
            } else if (strcmp(name, "squeeze-blank") == 0) {
                opt.squeeze_blank = 1;
            } else if (strcmp(name, "show-ends") == 0) {
                opt.show_ends = 1;
            } else if (strcmp(name, "show-tabs") == 0) {
                opt.show_tabs = 1;
            } else if (strcmp(name, "show-all") == 0) {
                opt.show_ends = opt.show_tabs = 1;
            } else if (strcmp(name, "less") == 0) {
                opt.pager = 1;
            } else if (strcmp(name, "no-header") == 0) {
                opt.no_header = 1;
            } else if (strcmp(name, "color") == 0) {
                opt.color = COLOR_ALWAYS;
            } else if (strncmp(name, "color=", 6) == 0) {
                if (parse_color_mode(name + 6, &opt.color) != 0) {
                    usage_error("invalid argument for --color:", name + 6,
                                "Valid arguments are: 'auto', 'always', 'never'.");
                    free(files);
                    return EXIT_USAGE;
                }
            } else {
                usage_error("unrecognized option", arg, NULL);
                free(files);
                return EXIT_USAGE;
            }
            continue;
        }

        /* One or more short options: "-n", "-nE", ... */
        for (const char *p = arg + 1; *p != '\0'; p++) {
            switch (*p) {
            case 'A': opt.show_ends = opt.show_tabs = 1; break;
            case 'b': opt.number_nonblank = 1;           break;
            case 'E': opt.show_ends = 1;                 break;
            case 'l': opt.pager = 1;                     break;
            case 'n': opt.number = 1;                    break;
            case 'q': opt.no_header = 1;                 break;
            case 's': opt.squeeze_blank = 1;             break;
            case 'T': opt.show_tabs = 1;                 break;
            case 'h': show_help = 1;                     break;
            case 'V': show_version = 1;                  break;
            default: {
                char bad[2] = { *p, '\0' };
                usage_error("invalid option --", bad, NULL);
                free(files);
                return EXIT_USAGE;
            }
            }
        }
    }

    if (show_help || (file_count == 0 && !show_version)) {
        print_help();
        free(files);
        return EXIT_OK;
    }
    if (show_version) {
        print_version();
        free(files);
        return EXIT_OK;
    }

    /* Decide once, at startup, whether colors can be used. */
    int colored = colors_enabled(opt.color);

    /* -l: collect the output in memory, then show it in the pager. */
    int use_pager = opt.pager && pager_available();
    capturing = use_pager;

    int exit_code = EXIT_OK;
    for (int f = 0; f < file_count; f++) {
        int result;
        if (EXPAND_WILDCARDS && strcmp(files[f], "-") != 0 && has_wildcard(files[f])) {
            result = print_pattern(files[f], colored);
        } else {
            result = print_file(files[f], colored);
        }
        if (result > exit_code) {
            exit_code = result;
        }
    }

    if (use_pager) {
        capturing = 0;
        /* One tab per file; if the pager cannot start, print the files. */
        if (doc_count > 0 && !pager_show(docs, doc_count)) {
            for (int d = 0; d < doc_count; d++) {
                if (docs[d].text != NULL) {
                    fwrite(docs[d].text, 1, docs[d].len, stdout);
                }
            }
        }
        for (int d = 0; d < doc_count; d++) {
            free(docs[d].title);
            free(docs[d].text);
        }
        free(docs);
    }

    free(files);
    return exit_code;
}
