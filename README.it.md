# wincat

<a href="README.md"><img src="docs/flags/gb.svg" width="20" height="14" alt="Bandiera del Regno Unito"> English</a>

**wincat** è uno strumento a riga di comando per **Windows** che serve a revisionare uno o più file di testo direttamente nella console. Funziona come l'utility Unix `cat`: stampa a video ogni file, uno dopo l'altro, ed evidenzia la sintassi dei sorgenti C, C++, C#, Go, Python, JavaScript, Rust, PowerShell, batch, HTML, CSS e PHP con i colori del tema *Dark+* di Visual Studio Code.

L'eseguibile è distribuito come **`cat.exe`**: un unico file autonomo, senza installazione, senza DLL e senza file di configurazione.

Versione attuale: **1.11.0** (vedi [CHANGELOG.md](CHANGELOG.md), in inglese).

![Pager di wincat in Windows PowerShell: quattro file C aperti in tab, con evidenziazione della sintassi](docs/screenshot-pager-tabs.png)

*`cat -l *.c` in Windows PowerShell: il pager con un tab per ogni file e l'evidenziazione della sintassi C.*

## Caratteristiche

- Stampa uno o più file di testo sullo standard output, ciascuno preceduto da una riga di intestazione con il suo percorso; `-` legge lo standard input.
- Caratteri jolly nei nomi dei file (`cat *.c`, `cat src\*.h`), espansi dal programma stesso, quindi funzionano sia in cmd sia in PowerShell.
- Pager integrato (`-l`) che funziona come `less` di Unix: scorrimento avanti e indietro, salto a una riga, ricerca con evidenziazione delle corrispondenze. Con più file, ogni file si apre in un proprio tab, in una barra in cima allo schermo.
- Opzioni in stile Unix: numerazione delle righe, compressione delle righe vuote, fine riga e tabulazioni visibili, opzioni brevi combinabili, `--help` e `--version`.
- Evidenziazione della sintassi per i file C e C++ (`.c`, `.h`, `.cpp`, `.cc`, `.cxx`, `.hpp`) Python (`.py`, `.pyw`, `.pyi`), JavaScript (`.js`, `.mjs`, `.cjs`), Rust (`.rs`), PowerShell (`.ps1`, `.psm1`, `.psd1`), batch (`.bat`, `.cmd`), C# (`.cs`, `.csx`), Go (`.go`), HTML (`.html`, `.htm`), CSS (`.css`) e PHP (`.php`, `.phtml`) (estensione riconosciuta senza distinguere maiuscole e minuscole).
- Funziona sia in **PowerShell** sia in **cmd**: il programma attiva da solo il supporto ai colori ANSI nella console di Windows.
- Output pulito quando viene rediretto: `cat file.c > out.txt` scrive testo semplice, senza codici di escape.
- Un file che non si può leggere viene segnalato e saltato; gli altri file vengono stampati comunque.
- Facile da estendere ad altri linguaggi tramite una tabella nel sorgente.

## Struttura del progetto

```
.
├── bin/
│   └── cat.exe      eseguibile Windows pronto all'uso
├── docs/
│   ├── flags/       bandiere per i link alle lingue
│   └── screenshot-pager-tabs.png   screenshot usato nel README
├── src/
│   └── wincat.c     codice sorgente
├── Makefile         compilazione con make (MSYS2 / make POSIX)
├── build.cmd        compilazione da cmd senza make
├── CHANGELOG.md     storico delle versioni
├── LICENSE          licenza MIT
├── README.md        documentazione (inglese)
└── README.it.md     questo file (italiano)
```

## Installazione

Il programma è distribuito già compilato: scarica [`bin/cat.exe`](bin/cat.exe) e mettilo in una cartella qualsiasi, meglio se è una cartella presente nel `PATH`, così puoi lanciarlo da ovunque. Non serve nessuna installazione.

Funziona su Windows 10 e successivi: dipende solo da `KERNEL32.dll` e dalla Universal C Runtime, che fanno parte di Windows.

> **Nota per PowerShell:** in PowerShell `cat` è un alias predefinito di `Get-Content`, che ha la precedenza su `cat.exe`. Lancia il programma come `cat.exe` (con l'estensione) oppure con il suo percorso, ad esempio `.\cat.exe file.c`. In cmd, `cat` funziona così com'è.

## Uso

```
cat [OPTION]... FILE...
```

| Opzione | Descrizione |
|---------|-------------|
| `-A`, `--show-all` | equivale a `-ET` |
| `-b`, `--number-nonblank` | numera le righe non vuote; ha la precedenza su `-n` |
| `-E`, `--show-ends` | mostra `$` alla fine di ogni riga |
| `-l`, `--less` | mostra l'output in un pager interattivo, come `less` (vedi [Pager](#pager)) |
| `-n`, `--number` | numera tutte le righe |
| `-q`, `--no-header` | non stampa la riga di intestazione prima di ogni file |
| `-s`, `--squeeze-blank` | riduce più righe vuote consecutive a una sola |
| `-T`, `--show-tabs` | mostra i caratteri TAB come `^I` |
| `--color[=WHEN]` | colori della sintassi: `auto` (predefinito), `always` o `never`; senza `WHEN`, `always` |
| `-h`, `--help` | mostra l'help ed esce |
| `-V`, `--version` | mostra la versione ed esce |

Come nelle utility Unix, le opzioni brevi si possono combinare (`-nE` equivale a `-n -E`), `--` chiude le opzioni (ogni argomento successivo è un nome di file) e `-` indica lo standard input. La numerazione delle righe prosegue da un file al successivo.

Un nome di file può contenere i caratteri jolly `*` (qualsiasi sequenza di caratteri) e `?` (esattamente un carattere) nella sua ultima parte, ad esempio `*.c`, `test?.txt` o `src\*.h`. Né cmd né PowerShell espandono i caratteri jolly per i programmi esterni, quindi lo fa `cat` stesso: i file trovati vengono stampati in ordine alfabetico (senza distinguere maiuscole e minuscole), le cartelle vengono saltate e, come nelle shell Unix, i nomi che iniziano con `.` corrispondono solo a un modello che inizia con `.`. Un modello che non corrisponde a nessun file viene segnalato come errore (codice di uscita 2); gli altri argomenti vengono stampati comunque. I caratteri jolly nei nomi delle cartelle (`src*\*.c`) non sono supportati.

Lanciato **senza argomenti**, oppure con `-h` / `--help`, il programma stampa l'help completo ed esce con codice 0. L'help e tutti i messaggi del programma sono in inglese.

Esempi:

```
cat main.c                         mostra main.c con l'evidenziazione della sintassi
cat -n main.c utils.c utils.h      mostra tre file con i numeri di riga
cat -qs notes.txt                  senza intestazione e senza righe vuote ripetute
cat *.c *.h                        mostra tutti i sorgenti e gli header C della cartella corrente
cat -l -n main.c utils.c           sfoglia due file nel pager, con i numeri di riga
cat -A script.c                    mostra le tabulazioni come ^I e le fine riga come $
cat --color=never x.c > out.txt    salva x.c senza codici colore
type log.txt | cat -n -            numera le righe dello standard input
```

Con più file, ognuno è preceduto dalla sua intestazione e separato dal precedente da una riga vuota:

```
--- Contents of "main.c" ---
...

--- Contents of "utils.c" ---
...
```

## Pager

Con `-l` (`--less`) il programma non fa scorrere il testo davanti a te: lo mostra in un visualizzatore a schermo intero che funziona come il comando `less` di Unix e aspetta i tuoi tasti. Tutte le altre opzioni restano valide (colori, `-n`, `-s`, caratteri jolly, più file).

Il pager usa lo schermo alternativo della console, quindi quando esci con `q` la console torna esattamente com'era. Le righe lunghe vengono spezzate alla larghezza della finestra, e la finestra si può ridimensionare mentre il pager è aperto.

I comandi segnati con \* accettano un numero digitato prima, `N` (ad esempio `50g` va alla riga 50, `5j` scende di 5 righe):

| Tasti | Azione |
|-------|--------|
| `j` `e` `Giù` `Invio` `Ctrl+N` `Ctrl+E` | \* avanti di una riga (o di N righe) |
| `k` `y` `Su` `Ctrl+P` `Ctrl+Y` `Ctrl+K` | \* indietro di una riga (o di N righe) |
| `f` `Spazio` `PagGiù` `Ctrl+F` `Ctrl+V` | \* avanti di una schermata (o di N righe) |
| `b` `PagSu` `Ctrl+B` | \* indietro di una schermata (o di N righe) |
| `d` `Ctrl+D` / `u` `Ctrl+U` | avanti / indietro di mezza schermata |
| `g` `<` `Home` | \* prima riga (o riga N) |
| `G` `>` `Fine` | \* ultima riga (o riga N) |
| `p` `%` | \* inizio (o N per cento del testo) |
| `/testo` | cerca in avanti |
| `?testo` | cerca all'indietro |
| `n` / `N` | ripete l'ultima ricerca / nella direzione opposta |
| `=` `Ctrl+G` | mostra la posizione corrente |
| `r` `Ctrl+R` `Ctrl+L` | ridisegna lo schermo |
| `h` `H` | mostra l'elenco dei comandi |
| `q` `Q` | esce |

### Più file: i tab

Quando il pager apre due o più file (`cat -l *.c`, `cat -l a.c b.h`), i file non vengono messi uno dopo l'altro: ogni file ha il suo **tab**, e una barra in cima allo schermo li elenca, numerati da 1, con quello aperto evidenziato. Quando i tab non entrano nella finestra, la barra scorre per tenere visibile il tab corrente e mostra `<` / `>` dove ci sono tab nascosti.

```
 1 main.c   2 utils.c   3 utils.h   4 README.md
```

| Tasti | Azione |
|-------|--------|
| `Tab` / `:n` | file successivo (dopo l'ultimo torna al primo) |
| `Shift+Tab` / `:p` | file precedente |
| `Alt+1` ... `Alt+9` | va al file N della barra |
| `:x` | primo file |
| `x` / `:d` | chiude il file corrente; chiudendo l'ultimo il programma esce |

Questi tasti sono stati scelti perché non entrano in conflitto con Windows, cmd, PowerShell o Windows Terminal: `Alt+Tab` appartiene a Windows, `Ctrl+Tab` e `Ctrl+Alt+1..9` cambiano tab in Windows Terminal, e `Alt+frecce` spostano tra i riquadri. I comandi `:n` / `:p` / `:x` / `:d` sono quelli di `less` di Unix.

Ogni tab ricorda la propria posizione, e la riga di stato mostra il nome del file e `(file N of M)`. I numeri di riga (`-n`, `-b`) ripartono da 1 in ogni file, e la riga di intestazione `--- Contents of ...` non viene mostrata, perché il nome del file è già nella barra dei tab.

Il testo cercato è condiviso da tutti i tab. Quando una ricerca (`/`, `?`, `n`, `N`) non trova altre corrispondenze nel file corrente, il pager chiede:

```
Pattern not found in this file. Search the other files? (y/n)
```

Con `y` apre il file successivo (nella direzione della ricerca, ricominciando dal primo dopo l'ultimo) che contiene il testo, alla sua prima corrispondenza (cercando all'indietro, all'ultima); con qualsiasi altro tasto la ricerca si ferma nel file corrente.

Le ricerche cercano testo semplice (non espressioni regolari) e non distinguono maiuscole e minuscole quando il testo cercato non contiene lettere maiuscole, come `less -i`. Le corrispondenze sono evidenziate in video inverso; la riga con la corrispondenza viene portata in cima allo schermo. Mentre scrivi il testo da cercare, `Backspace` cancella, `Esc` annulla e `Invio` con il testo vuoto ripete la ricerca precedente.

La riga di stato in basso mostra il nome del file, le righe visibili, la posizione in percentuale e `(END)` alla fine del testo.

Quando l'output non è una console (rediretto su un file o una pipe), `-l` viene ignorato e il testo viene stampato normalmente, come fa `less`. Si può sfogliare anche lo standard input: `type log.txt | cat -l -` legge il testo dalla pipe e i tasti dalla tastiera.

### Codici di uscita

| Codice | Significato |
|--------|-------------|
| 0      | Tutti i file sono stati stampati (oppure è stato stampato l'help o la versione) |
| 1      | Opzione o argomento non valido |
| 2      | Almeno un file non si è potuto aprire, oppure un modello con caratteri jolly non ha trovato nessun file |
| 3      | Errore di lettura su almeno un file |

Quando durante la stampa si verificano più errori, viene restituito il codice più alto.

## Compilazione dai sorgenti

La versione e le opzioni di compilazione sono le stesse con entrambi i metodi. Serve GCC per Windows, ad esempio da [MSYS2](https://www.msys2.org/) (ambiente UCRT64).

Con **make** (shell MSYS2 UCRT64, o qualsiasi shell con `make` e `gcc` di MSYS2 nel `PATH`):

```
make            # compila bin/cat.exe
make clean      # lo cancella
make rebuild    # clean, poi compila
make version    # stampa la versione
```

Senza make, da **cmd** (con `gcc` nel `PATH`):

```
build.cmd
```

Il sorgente ha una variante POSIX (colori quando l'output è un terminale), ma è sviluppato e provato solo su Windows.

## Versionamento

wincat segue il [Semantic Versioning](https://semver.org/) (`MAJOR.MINOR.PATCH`):

- **MAJOR** per le modifiche che rompono la compatibilità (opzioni o formato dell'output),
- **MINOR** per le nuove funzionalità,
- **PATCH** per le correzioni di bug.

La versione è definita in un solo punto, la macro `WINCAT_VERSION` in `src/wincat.c`; viene mostrata da `cat --version` e letta da `make version`. Ogni versione è elencata in [CHANGELOG.md](CHANGELOG.md) ed è marcata in git con un'etichetta `vMAJOR.MINOR.PATCH` (ad esempio `v1.0.0`).

Per pubblicare una nuova versione:

1. aggiorna `WINCAT_VERSION` in `src/wincat.c`;
2. aggiungi una sezione a `CHANGELOG.md`;
3. esegui `make rebuild` e fai il commit del sorgente insieme al nuovo `bin/cat.exe`;
4. marca il commit: `git tag -a v1.2.0 -m "wincat 1.2.0"`.

## Evidenziazione della sintassi

### Quando vengono usati i colori

La decisione viene presa una sola volta, all'avvio:

- `--color=never` → niente colori; `--color=always` → colori anche quando l'output è rediretto.
- `--color=auto` (predefinito):
  1. se è impostata la variabile d'ambiente `NO_COLOR` → niente colori;
  2. se `COMMTYPE` vale `PowerShell`, `PowerShellCore` o `CMD` → colori (utile per i test);
  3. se lo standard output è rediretto su un file o una pipe → niente colori;
  4. se lo standard output è una console Windows → il programma attiva `ENABLE_VIRTUAL_TERMINAL_PROCESSING` con `SetConsoleMode`, così sia PowerShell sia cmd (Windows 10 e successivi) interpretano i codici ANSI; se la console rifiuta, il testo viene stampato senza colori.

### Tavolozza

I colori sono emessi come sequenze ANSI a 256 colori (`ESC[38;5;<codice>m`), ognuno il più vicino al colore del tema *Dark+* di VS Code:

| Elemento | Codice | Colore Dark+ | Esempi |
|----------|--------|--------------|--------|
| Parole chiave di controllo, preprocessore | 175 | `#C586C0` | `if`, `return`, `#include`, `#define` |
| Parole chiave | 74 | `#569CD6` | `int`, `const`, `static`, `struct`, `true` |
| Tipi di libreria | 79 | `#4EC9B0` | `size_t`, `FILE`, `uint32_t`, `HANDLE` |
| Costanti e macro | 75 | `#4FC1FF` | `NULL`, `EOF`, `MAX_SIZE` |
| Nomi di funzione | 187 | `#DCDCAA` | identificatore seguito da `(` |
| Variabili | 117 | `#9CDCFE` | altri identificatori |
| Stringhe, caratteri, nomi degli header | 174 | `#CE9178` | `"testo"`, `'c'`, `<stdio.h>` |
| Sequenze di escape | 180 | `#D7BA7D` | `\n`, `\t`, `\x1b` |
| Numeri | 151 | `#B5CEA8` | `42`, `0x1F`, `3.14f`, `1e-3` |
| Commenti | 65 | `#6A9955` | `// ...`, `/* ... */` (anche su più righe) |
| Operatori, punteggiatura | 252 | `#D4D4D4` | `(`, `==`, `;` |

Python usa la stessa tavolozza, applicata come fa il tema *Dark+* di VS Code con Python:

| Elemento | Codice | Esempi |
|----------|--------|--------|
| Controllo del flusso e import | 175 | `if`, `for`, `return`, `import`, `from`, `with`, `match` / `case` |
| Altre parole chiave e costanti | 74 | `def`, `class`, `lambda`, `and`, `not`, `True`, `None`, `self` |
| Tipi predefiniti, eccezioni, nomi di classe | 79 | `int`, `str`, `dict`, `ValueError`, `class Point` |
| Funzioni, chiamate, decoratori | 187 | `def main`, `print(`, `@dataclass` |
| Costanti | 75 | `MAX_SIZE` |
| Stringhe (anche `'''...'''` / `"""..."""` su più righe) | 174 | `'a'`, `"testo"`, `r'\d'`, `b".."`, `f"..."` |
| Prefissi delle stringhe, campi delle f-string | 74 | `f`, `rb`, `{` `}` in `f"{x}"` |
| Sequenze di escape | 180 | `\n`, `\x1b`, `\u00e8`, `{{` nelle f-string (non nelle stringhe raw) |
| Numeri | 151 | `42`, `1_000`, `0xFF`, `1e-3`, `2j` |
| Commenti | 65 | `# ...` |

JavaScript usa la stessa tavolozza, più un colore per le espressioni regolari:

| Elemento | Codice | Esempi |
|----------|--------|--------|
| Controllo del flusso, moduli | 175 | `if`, `for`, `return`, `import`, `export`, `from`, `await` |
| Dichiarazioni, operatori a parola, costanti, freccia | 74 | `function`, `const`, `let`, `class`, `new`, `typeof`, `this`, `null`, `true`, `=>` |
| Oggetti predefiniti, nomi di classe | 79 | `Object`, `Promise`, `JSON`, `Math`, `console`, `class Cache`, `new Error` |
| Funzioni e chiamate | 187 | `function main`, `log(` |
| Costanti | 75 | `MAX_SIZE` |
| Stringhe, template literal (anche su più righe) | 174 | `'a'`, `"testo"`, `` `Ciao ${nome}` `` |
| `${` `}` nei template literal | 74 | |
| Sequenze di escape | 180 | `\n`, `\u{1F600}` |
| Espressioni regolari | 167 (`#D16969`) | `/^\d+$/gi` |
| Numeri | 151 | `42`, `0xFF`, `1_000`, `10n` |
| Commenti | 65 | `// ...`, `/* ... */`, `#!/usr/bin/env node` |

Una `/` viene letta come inizio di un'espressione regolare dove ci si aspetta un valore (dopo `(`, `=`, `,`, `return`...) e come divisione dopo un valore (`totale / numero`).

Rust usa la stessa tavolozza:

| Elemento | Codice | Esempi |
|----------|--------|--------|
| Controllo del flusso, attributi | 175 | `if`, `match`, `for`, `loop`, `return`, `#[derive(Debug)]`, `#![allow(...)]` |
| Altre parole chiave, lifetime | 74 | `fn`, `let`, `mut`, `struct`, `impl`, `pub`, `use`, `as`, `true`, `'a`, `'static` |
| Tipi (primitivi, standard, ogni nome CamelCase) | 79 | `i32`, `str`, `String`, `Vec`, `Option`, `Self`, `Some`, `None` |
| Funzioni, chiamate, macro | 187 | `fn new`, `Vec::new(`, `println!`, `vec!` |
| Costanti | 75 | `MAX_LEN` |
| Stringhe e caratteri (anche su più righe) | 174 | `"testo"`, `'x'`, `b"byte"`, `r#"raw "tra virgolette""#` |
| Prefissi delle stringhe | 74 | `b`, `c`, `r#` |
| Sequenze di escape (non nelle stringhe raw) | 180 | `\n`, `\x7f`, `\u{e8}` |
| Numeri, con suffissi | 151 | `1_000`, `0xFF_u8`, `2.5f64` (in `0..10` i punti sono un intervallo) |
| Commenti | 65 | `// ...`, `/// ...`, `//! ...`, `/* /* annidati */ */` |

PowerShell usa la stessa tavolozza; parole chiave e operatori sono riconosciuti con qualsiasi combinazione di maiuscole e minuscole (`ForEach`, `foreach`), come in PowerShell:

| Elemento | Codice | Esempi |
|----------|--------|--------|
| Controllo del flusso | 175 | `if`, `elseif`, `foreach`, `switch`, `return`, `try`, `catch`, `throw` |
| Altre parole chiave, operatori, `$true` / `$false` / `$null` | 74 | `function`, `param`, `begin`, `class`, `-eq`, `-like`, `-match`, `-and`, `-f` |
| Variabili (anche dentro le stringhe `"..."`) | 117 | `$percorso`, `${mia var}`, `$env:PATH`, `$_`, `@splat` |
| Cmdlet, funzioni, metodi | 187 | `Get-ChildItem`, `function Get-Report`, `.GetFileName(` |
| Tipi, attributi | 79 | `[string]`, `[System.IO.Path]`, `[CmdletBinding()]` |
| Parametri | 75 | `-Path`, `-Recurse` |
| Stringhe, here-string (anche su più righe) | 174 | `'letterale'`, `"Ciao $nome"`, `@"..."@`, `@'...'@` |
| Sottoespressioni `$(` `)` nelle stringhe | 74 | `"Dimensione: $($file.Length)"` |
| Sequenze di escape | 180 | `` `n ``, `` `t ``, `''` nelle stringhe tra apici singoli |
| Numeri | 151 | `42`, `0xFF`, `1.5`, `10MB` |
| Commenti | 65 | `# ...`, `<# ... #>` (anche su più righe) |

I file batch (`.bat`, `.cmd`) usano la stessa tavolozza; comandi e parole chiave sono riconosciuti con qualsiasi combinazione di maiuscole e minuscole, come in cmd:

| Elemento | Codice | Esempi |
|----------|--------|--------|
| Controllo del flusso | 175 | `if`, `else`, `for`, `in`, `do`, `goto`, `call`, `exit` |
| Comandi interni, operatori a parola | 74 | `echo`, `set`, `setlocal`, `cd`, `del`, `mkdir`, `not`, `exist`, `defined`, `equ`, `errorlevel` |
| Comandi esterni, etichette | 187 | `gcc`, `findstr`, `:ciclo`, `goto :eof`, `call :sub` |
| Variabili (anche nelle stringhe e nel testo di `echo`) | 117 | `%NOME%`, `%NOME:~0,5%`, `%1`, `%*`, `%~dp0`, `%%i`, `%%~nxi`, `!NOME!` |
| Opzioni | 75 | `/a`, `/b`, `/d`, `/i` |
| Stringhe | 174 | `"%~dp0bin"` |
| Carattere di escape | 180 | `^&`, `^>` |
| Numeri | 151 | `exit /b 0`, `2>&1` |
| Commenti | 65 | `REM ...`, `:: ...` |

Il testo dopo `echo` viene mostrato normale, con colorate solo le variabili e gli escape; la prima parola di ogni comando (anche dopo `&`, `|`, `if ...`, `do (`) viene mostrata come comando.

C# (`.cs`, `.csx`) usa la stessa tavolozza:

| Elemento | Codice | Esempi |
|----------|--------|--------|
| Controllo del flusso, preprocessore | 175 | `if`, `foreach`, `switch`, `return`, `try`, `throw`, `await`, `yield`, `#region`, `#if DEBUG` |
| Altre parole chiave, tipi predefiniti | 74 | `public`, `class`, `static`, `var`, `int`, `string`, `new`, `null`, `true`, `async`, `get`, `set` |
| Nomi di tipo | 79 | `class Person`, `new List<int>()`, `Task<bool>`, `Person p`, `[Serializable]`, `Console` |
| Metodi e chiamate | 187 | `SaveAsync(`, `Console.WriteLine(` |
| Costanti | 75 | `MAX_AGE` |
| Stringhe (verbatim e raw anche su più righe) | 174 | `"testo"`, `@"C:\percorso"`, `$"Ciao {nome}"`, `"""raw"""`, `'c'` |
| Prefissi delle stringhe, `{` `}` delle stringhe interpolate | 74 | `@`, `$`, `$@` |
| Sequenze di escape | 180 | `\n`, `\u00e8`, `""` nelle stringhe verbatim, `{{` `}}` |
| Numeri | 151 | `42`, `1_000L`, `0xFF`, `2.5m`, `3.14f` |
| Commenti | 65 | `// ...`, `/// ...`, `/* ... */` (anche su più righe) |

Go (`.go`) usa la stessa tavolozza:

| Elemento | Codice | Esempi |
|----------|--------|--------|
| Controllo del flusso | 175 | `if`, `for`, `range`, `switch`, `select`, `return`, `go`, `defer` |
| Altre parole chiave, costanti predefinite | 74 | `package`, `import`, `func`, `var`, `const`, `type`, `struct`, `map`, `chan`, `nil`, `true`, `iota` |
| Tipi | 79 | `int`, `string`, `error`, `type Point`, `*Point`, `[]byte`, `map[string]int`, `w http.ResponseWriter`, `Point{X: 1}` |
| Funzioni, metodi, chiamate, funzioni predefinite | 187 | `func Move(`, `fmt.Println(`, `len(`, `make(` |
| Stringhe, stringhe raw (anche su più righe), rune | 174 | `"testo"`, `` `raw` ``, `'x'` |
| Sequenze di escape | 180 | `\n`, `\t`, `\u00e8` |
| Numeri | 151 | `1_000`, `0xFF`, `0b1010`, `2.5e-3`, `2i` |
| Commenti | 65 | `// ...`, `/* ... */` (anche su più righe) |

HTML (`.html`, `.htm`), CSS (`.css`) e PHP (`.php`, `.phtml`) lavorano insieme: in un file HTML il contenuto di `<style>` viene colorato come CSS e quello di `<script>` come JavaScript; un file PHP è HTML con codice PHP tra `<?php` (o `<?=`) e `?>`, quindi tutti e quattro i linguaggi vengono colorati nello stesso file, anche quando il PHP è dentro un attributo (`href="<?= $url ?>"`).

| HTML | Codice | Esempi |
|------|--------|--------|
| Parentesi dei tag | 244 (`#808080`) | `<`, `>`, `</`, `/>` |
| Nomi dei tag, entità | 74 | `div`, `!DOCTYPE`, `&amp;`, `&#160;` |
| Nomi degli attributi | 117 | `class`, `href`, `data-id` |
| Valori degli attributi | 174 | `"main"`, `42` |
| Commenti (anche su più righe) | 65 | `<!-- ... -->` |

| CSS | Codice | Esempi |
|-----|--------|--------|
| Selettori | 180 (`#D7BA7D`) | `body`, `.card`, `#main`, `:hover`, `::before` |
| At-rule | 175 | `@media`, `@import`, `@keyframes` |
| Nomi delle proprietà, proprietà personalizzate | 117 | `color`, `margin`, `--gap`, `max-width` in `@media` |
| Valori, colori, stringhe | 174 | `auto`, `none`, `#ff8800`, `"Segoe UI"` |
| Numeri con unità | 151 | `0`, `1.5em`, `-2px`, `50%` |
| Funzioni | 187 | `rgb(`, `calc(`, `var(`, `url(` |
| `!important`, `and` / `not` nelle at-rule | 74 | |
| Commenti (anche su più righe) | 65 | `/* ... */` |

| PHP | Codice | Esempi |
|-----|--------|--------|
| `<?php`, `<?=`, `?>` | 74 | |
| Controllo del flusso, inclusione di file | 175 | `if`, `foreach`, `match`, `return`, `require_once` |
| Altre parole chiave, tipi, costanti, `$this` | 74 | `function`, `class`, `public`, `new`, `echo`, `array`, `string`, `null`, `self` |
| Variabili, proprietà | 117 | `$utente`, `$this->items` |
| Funzioni, metodi, chiamate | 187 | `function index`, `strtoupper(`, `->render(` |
| Nomi di classe, namespace | 79 | `class HomeController`, `extends BaseController`, `User::find`, `App\Models\User`, `#[Route]` |
| Costanti | 75 | `MAX_ITEMS`, `self::MAX_ITEMS` |
| Stringhe, heredoc / nowdoc (anche su più righe) | 174 | `'testo'`, `"Ciao $nome"`, `<<<HTML ... HTML;` |
| Interpolazione in `"..."` e nelle heredoc | 117 / 74 | `$id`, `{$utente->nome}` |
| Sequenze di escape | 180 | `\n`, `\'` |
| Numeri | 151 | `42`, `1_000`, `0xFF` |
| Commenti | 65 | `// ...`, `# ...`, `/* ... */` (anche su più righe) |

Le parole chiave PHP sono riconosciute con qualsiasi combinazione di maiuscole e minuscole (`FOREACH`, `foreach`), come in PHP.

I codici sono definiti in un unico `enum` all'inizio del colorizzatore in `src/wincat.c`, quindi la tavolozza si cambia in un solo punto.

### Aggiungere un nuovo linguaggio

Aggiungi una voce alla tabella `languages[]` in `src/wincat.c`:

```c
{ ".ext", "Nome del linguaggio", colorize_fn, reset_fn },
```

- `colorize_fn` ha la firma `void colorize_fn(const char *line, size_t len, int colored);`. Riceve il contenuto di una riga, senza il terminatore, e deve stamparlo con `print_token()` (testo colorato) o `emit()` (testo semplice), così che opzioni come `-T` continuino a funzionare.
- `reset_fn` ha la firma `void reset_fn(void);` e viene chiamata prima di ogni file, per azzerare lo stato portato da una riga all'altra (ad esempio un commento a blocco aperto). Usa `NULL` se il colorizzatore non ha stato.

Per i linguaggi simili al C puoi riutilizzare `colorize_c` e `colorize_c_reset`; `colorize_py` è un secondo esempio completo, con uno stato (una stringa tra tripli apici aperta) che passa da una riga alla successiva. Le righe arrivano al colorizzatore sempre intere, per quanto siano lunghe.

I file la cui estensione non è nella tabella vengono stampati esattamente come sono, senza codici colore.

## Autore

**Marco Tosti**

## Licenza

Rilasciato con [licenza MIT](LICENSE). Copyright (c) 2026 Marco Tosti.

## AI utilizzate

Il programma e la sua documentazione sono stati sviluppati con l'aiuto di questi assistenti di programmazione AI:

- **Neutrino-2** (modello `neutrino-2`, provider `neutrino`), nell'ambiente OpenCode
- **Claude Opus 5.5** (modello `claude-opus-5-5`, provider Anthropic), in Claude Code
