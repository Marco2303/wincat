/*
 * wincat.c - a small Windows command-line tool for reviewing one or more text
 *           files on screen, with syntax highlighting for C/C++ sources.
 *
 * Author:  Marco Tosti
 * AI used: Neutrino-2 (model neutrino-2, provider neutrino), in the OpenCode harness
 *          Claude Opus 5.5 (model claude-opus-5-5, provider Anthropic), in Claude Code
 *
 * License: MIT (see the LICENSE file)
 *
 * Build:   gcc -O2 -s -static src/wincat.c -o bin/wincat.exe   (MSYS2 UCRT64 / MinGW-w64)
 *          or run build.cmd from the project root
 * Usage:   wincat <file> [file ...]
 *
 * Code comments and documentation are in English; the program's user-facing
 * messages and help text are in Italian.
 *
 * Syntax highlighting:
 *   - When the file being printed has a recognized extension (.c, .cpp), the
 *     source is printed with syntax highlighting in the colors of the
 *     Visual Studio Code "Dark+" theme (256-color ANSI approximation).
 *   - Colors are enabled at runtime when standard output is a Windows console
 *     (PowerShell or cmd/DOS): the program turns on
 *     ENABLE_VIRTUAL_TERMINAL_PROCESSING so the console interprets ANSI codes.
 *     When the output is redirected to a file or pipe, the text is plain.
 *     The COMMTYPE variable ("PowerShell", "PowerShellCore", "CMD") forces
 *     colors on; NO_COLOR forces them off.
 *   - The coloring is implemented as a table of languages (extension -> colorize
 *     function), so additional languages can be added by appending entries.
 *   - The executable is atomic: no external files are required for coloring.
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

/*
 * Prints the help message to standard output.
 */
static void print_help(void)
{
    printf("Uso: wincat <file> [file ...]\n\n");
    printf("  Legge uno o piu' file di testo e ne stampa il contenuto a schermo,\n");
    printf("  con la sintassi colorata per i sorgenti C/C++ (.c, .cpp).\n\n");
    printf("Esempi:\n");
    printf("  wincat documento.txt\n");
    printf("  wincat main.c utils.c utils.h\n");
    printf("  wincat C:\\percorso\\file.txt\n");
    printf("\nOpzioni:\n");
    printf("  --help   Mostra questo messaggio\n");
}

/*
 * Decides once, at startup, whether ANSI color codes can be written.
 * Returns 1 if colors are enabled, 0 otherwise.
 *
 *   1. NO_COLOR set                      -> 0 (user explicitly disabled colors)
 *   2. COMMTYPE = PowerShell / PowerShellCore / CMD -> 1 (forced, e.g. tests)
 *   3. stdout is not a console (redirected to a file or pipe) -> 0
 *   4. stdout is a console: enable ENABLE_VIRTUAL_TERMINAL_PROCESSING.
 *      This works in both PowerShell and cmd on Windows 10+; without it the
 *      classic console (conhost) prints the escape codes as garbage.
 *      If the console refuses (very old Windows) -> 0.
 *
 * Note: PSModulePath and ComSpec are not useful for detection, because they
 * are defined in every Windows process regardless of the parent shell.
 */
static int shell_supports_ansi(void)
{
    if (getenv("NO_COLOR") != NULL) {
        return 0;
    }

    const char *comtype = getenv("COMMTYPE");
    if (comtype != NULL &&
        (strcmp(comtype, "PowerShell") == 0 ||
         strcmp(comtype, "PowerShellCore") == 0 ||
         strcmp(comtype, "CMD") == 0)) {
        return 1;
    }

#ifdef _WIN32
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    if (out == INVALID_HANDLE_VALUE || out == NULL || !GetConsoleMode(out, &mode)) {
        return 0; /* Not a console: redirected output stays plain. */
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
 * Prints a single colored token with its ANSI color. Empty tokens print nothing.
 */
static void print_token(int colored, int color, const char *token, size_t len)
{
    if (len == 0) {
        return;
    }
    if (colored) {
        printf("\x1b[38;5;%dm", color);
    }
    printf("%.*s", (int)len, token);
    if (colored) {
        printf("\x1b[0m");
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
            putchar(c);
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
                fwrite(line + start, 1, 1, stdout);
                continue;
            }
            print_token(colored, COL_PUNCT, line + start, i - start);
        }
    }

    fwrite(terminator, 1, terminator_len, stdout);
}

/*
 * Language table: maps a file extension (matched case-insensitively against
 * the end of the path) to a colorize function. "name" is a human-readable
 * label. Additional languages can be added by appending entries to this table.
 *
 * A colorize function receives one line (as read by fgets, including its
 * terminator) and must print it to stdout; "colored" tells it whether ANSI
 * escape codes may be emitted.
 */
typedef void (*ColorizeFunc)(const char *line, size_t len, int colored);
typedef void (*ResetFunc)(void);

static const struct Language {
    const char *ext;
    const char *name;
    ColorizeFunc colorize;
    ResetFunc reset;    /* Called before each file; may be NULL. */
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
 * Prints one file, preceded by a header line with its path.
 * Returns 0 on success, 2 if the file cannot be opened, 3 on a read error.
 */
static int print_file(const char *file_path, int colored)
{
    FILE *file = fopen(file_path, "r");
    if (file == NULL) {
        fprintf(stderr, "Errore: impossibile aprire il file \"%s\".\n", file_path);
        return 2;
    }

    /* Separate this file from the previous one with a blank line. */
    static int files_printed = 0;
    if (files_printed++ > 0) {
        putchar('\n');
    }
    printf("--- Contenuto di \"%s\" ---\n", file_path);

    const struct Language *lang = colored ? find_language(file_path) : NULL;
    if (lang != NULL && lang->reset != NULL) {
        lang->reset();
    }

    /*
     * Read the file line by line with a 1024-byte buffer. Lines longer than
     * 1023 characters are read in several chunks and still printed in full.
     * Colors are applied only to recognized languages and only when ANSI
     * output is enabled; everything else is printed as-is.
     */
    char line[1024];
    while (fgets(line, sizeof(line), file) != NULL) {
        size_t len = strlen(line);
        if (lang != NULL) {
            lang->colorize(line, len, colored);
        } else {
            fputs(line, stdout);
        }
    }

    int result = 0;
    if (ferror(file)) {
        fprintf(stderr, "Errore: lettura del file \"%s\" interrotta.\n", file_path);
        result = 3;
    }
    fclose(file);
    return result;
}

/*
 * Entry point of the program.
 *
 * Argument handling:
 *   - No arguments, or "--help" among them: prints the help message, returns 0.
 *   - One or more file paths: prints each file in order, separated by a blank
 *     line. A file that cannot be read is reported on stderr and skipped.
 *
 * Exit code: 0 if every file was printed, otherwise the highest error code
 * met (2 = a file could not be opened, 3 = read error).
 */
int main(int argc, char *argv[])
{
    if (argc == 1) {
        print_help();
        return 0;
    }
    for (int a = 1; a < argc; a++) {
        if (strcmp(argv[a], "--help") == 0) {
            print_help();
            return 0;
        }
    }

    /* Detect once, at startup, whether colors can be used. */
    int colored = shell_supports_ansi();

    int exit_code = 0;
    for (int a = 1; a < argc; a++) {
        int result = print_file(argv[a], colored);
        if (result > exit_code) {
            exit_code = result;
        }
    }
    return exit_code;
}
