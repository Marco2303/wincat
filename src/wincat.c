/*
 * wincat - a Windows command-line tool for reviewing one or more text files
 *          in the console, with syntax highlighting for C/C++ sources.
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
 * Code comments and documentation are in English; the program's user-facing
 * messages and help text are in Italian.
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
 *   - On Windows the program turns on ENABLE_VIRTUAL_TERMINAL_PROCESSING so
 *     that both PowerShell and cmd interpret the ANSI color codes.
 *   - The executable is self-contained: no external files are needed.
 */

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

#ifdef _WIN32
#include <windows.h>
#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif
#else
#include <unistd.h>
#include <strings.h>
#define _stricmp strcasecmp
#endif

/* Version information (Semantic Versioning, see CHANGELOG.md). */
#define PROGRAM_NAME    "cat"
#define PACKAGE_NAME    "wincat"
#define WINCAT_VERSION  "1.0.0"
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
    int no_header;       /* -q: no "--- Contenuto di ..." header */
    enum ColorMode color;
} opt = { 0, 0, 0, 0, 0, 0, COLOR_AUTO };

/*
 * Prints the full help text (Unix style) to standard output.
 */
static void print_help(void)
{
    printf(
"Uso: " PROGRAM_NAME " [OPZIONE]... FILE...\n"
"Stampa il contenuto di uno o piu' FILE sullo standard output, uno dopo\n"
"l'altro, con la sintassi colorata per i sorgenti C/C++ (.c, .cpp).\n"
"Ogni file e' preceduto da una riga di intestazione con il suo percorso.\n"
"\n"
"Se FILE e' -, legge lo standard input.\n"
"\n"
"Opzioni:\n"
"  -A, --show-all           equivale a -ET\n"
"  -b, --number-nonblank    numera le righe non vuote; prevale su -n\n"
"  -E, --show-ends          mostra $ alla fine di ogni riga\n"
"  -n, --number             numera tutte le righe in output\n"
"  -q, --no-header          non stampa l'intestazione prima di ogni file\n"
"  -s, --squeeze-blank      riduce piu' righe vuote consecutive a una sola\n"
"  -T, --show-tabs          mostra i caratteri TAB come ^I\n"
"      --color[=QUANDO]     colora la sintassi: QUANDO e' 'auto' (predefinito),\n"
"                             'always' o 'never'; senza QUANDO vale 'always'\n"
"  -h, --help               mostra questo aiuto ed esce\n"
"  -V, --version            mostra le informazioni sulla versione ed esce\n"
"\n"
"Le opzioni brevi si possono combinare (-nE equivale a -n -E); dopo --\n"
"tutti gli argomenti sono trattati come nomi di file.\n"
"\n"
"Con --color=auto i colori si usano solo se l'output e' la console di\n"
"Windows (PowerShell o cmd); in un file o in una pipe il testo e' in chiaro.\n"
"\n"
"Esempi:\n"
"  " PROGRAM_NAME " main.c            mostra main.c con la sintassi colorata\n"
"  " PROGRAM_NAME " -n a.c b.h        mostra a.c e b.h numerando le righe\n"
"  " PROGRAM_NAME " -qs note.txt      mostra note.txt senza intestazione e\n"
"                        senza righe vuote ripetute\n"
"  " PROGRAM_NAME " --color=never x.c > out.txt\n"
"                        salva x.c in out.txt senza codici colore\n"
"\n"
"Variabili d'ambiente:\n"
"  NO_COLOR      se impostata, disattiva i colori con --color=auto\n"
"\n"
"Stato di uscita:\n"
"  0  tutti i file sono stati stampati\n"
"  1  opzione o argomento non valido\n"
"  2  impossibile aprire almeno un file\n"
"  3  errore di lettura su almeno un file\n"
"\n"
"Sito del progetto: <" PROJECT_URL ">\n");
}

/*
 * Prints the version text (GNU style) to standard output.
 */
static void print_version(void)
{
    printf(
PROGRAM_NAME " (" PACKAGE_NAME ") " WINCAT_VERSION "\n"
"Copyright (c) 2026 Marco Tosti.\n"
"Licenza MIT: <https://opensource.org/licenses/MIT>.\n"
"Questo e' software libero: puoi modificarlo e ridistribuirlo.\n"
"Non c'e' ALCUNA GARANZIA, nei limiti permessi dalla legge.\n"
"\n"
"Scritto da Marco Tosti.\n");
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
    fprintf(stderr, "Usare '" PROGRAM_NAME " --help' per ulteriori informazioni.\n");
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

/*
 * Writes n bytes of file content to standard output. With -T, TAB
 * characters are written as "^I". All file content goes through here.
 */
static void emit(const char *s, size_t n)
{
    if (!opt.show_tabs) {
        fwrite(s, 1, n, stdout);
        return;
    }
    size_t start = 0;
    for (size_t i = 0; i < n; i++) {
        if (s[i] == '\t') {
            fwrite(s + start, 1, i - start, stdout);
            fputs("^I", stdout);
            start = i + 1;
        }
    }
    fwrite(s + start, 1, n - start, stdout);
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
        printf("\x1b[38;5;%dm", color);
    }
    emit(token, len);
    if (colored) {
        fputs("\x1b[0m", stdout);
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
    COL_PUNCT    = 252  /* #D4D4D4  operators and punctuation           */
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

/*
 * Language table: maps a file extension (matched case-insensitively against
 * the end of the path) to a colorize function. "name" is a human-readable
 * label. Additional languages can be added by appending entries to this table.
 *
 * A colorize function receives the content of one line, without its
 * terminator, and must print it through print_token() / emit(); "colored"
 * tells it whether ANSI escape codes may be emitted. Lines longer than the
 * read buffer arrive in several chunks.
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
    { ".c",   "C",   colorize_c, colorize_c_reset },
    { ".cpp", "C++", colorize_c, colorize_c_reset },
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
static void print_stream(FILE *in, const struct Language *lang, int colored)
{
    /*
     * Read line by line with a 1024-byte buffer. Lines longer than 1023
     * characters are read in several chunks and still printed in full.
     */
    char buf[1024];
    while (fgets(buf, sizeof(buf), in) != NULL) {
        size_t len = strlen(buf);
        int has_newline = (len > 0 && buf[len - 1] == '\n');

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
                printf("%6lu\t", ++line_number);
            }
        }

        if (lang != NULL) {
            lang->colorize(buf, content, colored);
        } else {
            emit(buf, content);
        }

        if (has_newline) {
            if (opt.show_ends) {
                putchar('$');
            }
            fwrite(buf + content, 1, len - content, stdout);
        }
        output_at_line_start = has_newline;
    }
}

/*
 * Prints one file ("-" is standard input), preceded by a header line with
 * its path unless -q was given. Files are separated by a blank line.
 * Returns EXIT_OK, EXIT_OPEN_ERROR or EXIT_READ_ERROR.
 */
static int print_file(const char *file_path, int colored)
{
    int is_stdin = (strcmp(file_path, "-") == 0);
    const char *display_name = is_stdin ? "(standard input)" : file_path;

    FILE *file = is_stdin ? stdin : fopen(file_path, "r");
    if (file == NULL) {
        fprintf(stderr, PROGRAM_NAME ": %s: impossibile aprire il file\n", file_path);
        return EXIT_OPEN_ERROR;
    }

    if (!opt.no_header) {
        /* Finish a last line without terminator before the next header. */
        if (!output_at_line_start) {
            putchar('\n');
            output_at_line_start = 1;
        }
        static int headers_printed = 0;
        if (headers_printed++ > 0) {
            putchar('\n');
        }
        printf("--- Contenuto di \"%s\" ---\n", display_name);
    }

    const struct Language *lang = (colored && !is_stdin) ? find_language(file_path) : NULL;
    if (lang != NULL && lang->reset != NULL) {
        lang->reset();
    }

    print_stream(file, lang, colored);

    int result = EXIT_OK;
    if (ferror(file)) {
        fprintf(stderr, PROGRAM_NAME ": %s: errore di lettura\n", display_name);
        result = EXIT_READ_ERROR;
    }
    if (!is_stdin) {
        fclose(file);
    }
    return result;
}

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
        fprintf(stderr, PROGRAM_NAME ": memoria esaurita\n");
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
            } else if (strcmp(name, "no-header") == 0) {
                opt.no_header = 1;
            } else if (strcmp(name, "color") == 0) {
                opt.color = COLOR_ALWAYS;
            } else if (strncmp(name, "color=", 6) == 0) {
                if (parse_color_mode(name + 6, &opt.color) != 0) {
                    usage_error("argomento non valido per --color:", name + 6,
                                "Valori ammessi: 'auto', 'always', 'never'.");
                    free(files);
                    return EXIT_USAGE;
                }
            } else {
                usage_error("opzione non riconosciuta", arg, NULL);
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
            case 'n': opt.number = 1;                    break;
            case 'q': opt.no_header = 1;                 break;
            case 's': opt.squeeze_blank = 1;             break;
            case 'T': opt.show_tabs = 1;                 break;
            case 'h': show_help = 1;                     break;
            case 'V': show_version = 1;                  break;
            default: {
                char bad[2] = { *p, '\0' };
                usage_error("opzione non valida --", bad, NULL);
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

    int exit_code = EXIT_OK;
    for (int f = 0; f < file_count; f++) {
        int result = print_file(files[f], colored);
        if (result > exit_code) {
            exit_code = result;
        }
    }

    free(files);
    return exit_code;
}
