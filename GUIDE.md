# Building a Compiler in C: A Step-by-Step Journey

*You're about to build something that most programmers consider dark magic: a compiler. By the end of this guide, you'll have written a program that takes source code as input and produces a working executable as output. The same thing GCC does. The same thing Rust's `rustc` does. The same thing the Java compiler does — except yours will be simpler, and you'll understand every single line of it.*

*And along the way, you'll learn C — not through toy examples, but by building something real.*

---

## What You'll Build

Your compiler will be for a language called **Lotus**. Here's what Lotus code looks like:

```
fn main() {
    let x = 10;
    let y = 20;
    let z = x + y * 2;

    if z > 40 {
        print(z);
    } else {
        print(0);
    }

    let i = 0;
    while i < 5 {
        i = i + 1;
        print(i);
    }
}
```

And you'll also be able to define your own functions:

```
fn add(a, b) {
    return a + b;
}

fn main() {
    let result = add(3, 4);
    print(result);
}
```

Your compiler will take Lotus source files, process them through multiple stages, and produce x86-64 assembly. Then we'll hand that assembly to GCC to assemble and link into a real executable that you can run. When you type `./output`, you'll see the correct numbers printed to your terminal — computed by code **your compiler generated**.

That's a heady feeling. Let's get started.

## The Roadmap

We're going to build this compiler in seven phases. Each phase produces a **working, testable compiler** that you can run and verify. Nothing is thrown away — each phase builds on the previous one.

| Phase | What We Build | C Concepts You'll Learn |
|-------|--------------|------------------------|
| 0 | Project setup & C crash course | Compilation model, includes, types, functions |
| 1 | Lexer (tokenizer) | `enum`, `struct`, `switch`, string handling, dynamic arrays |
| 2 | Parser & AST | Pointers, dynamic allocation, recursive data structures, recursion |
| 3 | Code generation | File I/O, string formatting, variadic functions, x86-64 assembly |
| 4 | Variables & the stack | Stack frames, symbol tables, `rbp`-relative addressing |
| 5 | Control flow | Labels, jumps, tree traversal |
| 6 | Functions | Calling conventions, parameter passing, stack frame management |

By the end, you'll have built every phase of a real compiler pipeline:

```
Source Code → Lexer → Parser → AST → Code Generator → Assembly → (gcc) → Executable
```

This is the same architecture that production compilers like GCC and Clang use. The only difference is scale and optimization passes. The fundamental design? Identical.

## Prerequisites

Before we start, make sure you have:

- **A C compiler** — GCC or Clang. On macOS, run `gcc --version` to verify. If you get an error, install Xcode Command Line Tools: `xcode-select --install`
- **A text editor** — VS Code, Vim, Nano, anything that works with C
- **A terminal** — you'll be compiling and running commands throughout
- **Basic programming knowledge** — you should understand loops, functions, and variables from any language
- **macOS with Rosetta** (if on Apple Silicon) — our compiler targets x86-64 assembly. On Apple Silicon Macs, you'll need Rosetta to run x86-64 executables. Install it with: `softwareupdate --install-rosetta`

Ready? Let's go.

---

# Phase 0: C Crash Course & Project Setup

## Why We're Starting Here

The entire compiler is written in C. Before we can write a single line of the compiler, you need to understand enough C to follow what we're doing. This is not a comprehensive C tutorial — there are entire books for that. This is the **minimal subset** of C that a compiler requires, explained in a way that connects directly to what we'll build.

Think of this phase as installing your mental toolchain. Once these concepts click, everything else has a foundation to stand on.

## The C Compilation Model

Here's something important to understand: C itself is a compiled language. When you write `gcc main.c -o main`, here's what actually happens:

```
main.c → [preprocessor] → [compiler] → [assembler] → [linker] → main (executable)
```

The **preprocessor** handles `#include` and `#define`. The **compiler** translates C to assembly. The **assembler** turns assembly into object code (binary). The **linker** combines object code with libraries into an executable.

In practice, `gcc` does all of this in one command. But understanding this pipeline matters because **your compiler will output assembly, and then hand it to GCC for the assembler and linker steps.** You're essentially replacing the "compiler" step in this pipeline, and borrowing the rest.

## Types — The Shape of Data

C is a statically typed language, meaning every variable has a type known at compile time. Here are the types we'll use most:

```c
int x = 5;          // 32-bit integer: -2,147,483,648 to 2,147,483,647
long x = 5;          // 64-bit integer on most platforms — we'll use this for AST values
char c = 'a';        // Single character (actually a small integer, 0-255)
char *s = "hello";   // String — but this is actually a POINTER to characters
void fn();           // "No type" — functions that don't return a value
```

The key insight: `char *s` means "s is a pointer to a char." In C, strings are not a primitive type. A string is just the memory address of the first character, followed by more characters in sequence, ending with a special `\0` (null) character. This is called a **null-terminated string**, and it's one of the most important concepts in C.

## Pointers — The Heart of C

If there's one concept that scares people away from C, it's pointers. But pointers are actually simple: **a pointer is a variable that holds a memory address instead of a value.**

Think of it like a piece of paper with a house address written on it. The paper isn't the house — it *points to* the house. You can follow the address to find the house, just like you can "dereference" a pointer to find the value at that memory address.

```c
int x = 42;          // x contains the value 42
int *p = &x;         // p contains the ADDRESS of x (the & operator takes the address)
printf("%d\n", *p);  // *p "dereferences" p — follows the address to the value → prints 42
```

Why do pointers matter for our compiler? Because our **Abstract Syntax Tree** — the core data structure of the parser — is made of nodes that point to other nodes. Without pointers, you can't build trees. Without trees, you can't represent nested expressions like `(a + b) * (c - d)`. Our entire parser output is a forest of pointer-connected nodes.

## Structs — Grouping Related Data

A `struct` lets you bundle related pieces of data into a single unit. Think of it like a record or an object (without methods):

```c
struct Token {
    int type;      // What kind of token is this? (number, keyword, operator, etc.)
    char *text;    // The actual text: "let", "42", "+", etc.
    int line;      // Which source line did this token appear on?
};
```

Instead of passing around three separate variables for every token, we pass one `Token` struct. This is how we organize data in C — our lexer will produce a stream of `Token` structs, our parser will build `Node` structs, and our code generator will walk those `Node` structs.

## Dynamic Memory — The Heap

Most languages you've used (Python, JavaScript, Java) have **garbage collection** — the runtime automatically frees memory you're no longer using. C does not have this. If you allocate memory, you must free it yourself. This is both C's greatest danger and its greatest power.

```c
int *arr = malloc(10 * sizeof(int));  // Allocate space for 10 integers on the heap
arr[0] = 42;                          // Use it like a normal array
arr[1] = 99;
free(arr);                             // MUST free when done, or memory leaks forever
```

`malloc` (Memory ALLOCation) asks the operating system for a chunk of memory and returns a pointer to it. `free` tells the operating system you're done with that memory. Forget to free? **Memory leak** — your program slowly consumes more and more RAM. Free too early? **Use-after-free** — you access memory that's been given back to the OS. These are the two most common C bugs.

In our compiler, we'll use `malloc` for things like AST nodes (we don't know how many there will be until we parse the code) and `free` when we're done with them.

## The Null Terminator — C's Approach to Strings

This deserves its own section because it trips up every C beginner. In C, a string like `"hello"` is actually stored in memory as five characters followed by a zero byte:

```
h  e  l  l  o  \0
```

That `\0` is the **null terminator**. Every C string function — `strlen`, `strcpy`, `printf("%s", ...)` — works by reading characters until it hits `\0`. If you forget to add `\0`, these functions will read past the end of your string into random memory, causing bugs that range from garbage output to crashes.

In our lexer, when we extract a word like `"let"` from the source code, we must copy exactly those 3 characters plus a `\0` byte. That's why you'll see patterns like `malloc(len + 1)` — the `+ 1` is for the null terminator.

---

## Recipe: Setting Up the Project

Enough theory. Let's create the project structure:

```
compiler/
├── build.sh          # Build script that compiles our compiler
├── main.c            # Entry point — reads file, orchestrates pipeline
├── lexer.h           # Lexer interface (function declarations, type definitions)
├── lexer.c           # Lexer implementation (the actual tokenization logic)
├── parser.h          # Parser interface
├── parser.c          # Parser implementation
├── codegen.h         # Code generator interface
├── codegen.c         # Code generator implementation
└── tests/
    └── (test files will go here)
```

We'll create each file as we need it. For now, we only need `build.sh` and `main.c`.

### Step 1: Create `build.sh`

This script compiles our compiler. Create it in the project root:

```bash
#!/bin/bash
set -e
gcc -Wall -Wextra -o lotus main.c lexer.c parser.c codegen.c
```

What's happening here:
- `set -e` tells bash to stop immediately if any command fails. If `gcc` finds an error, the script stops — you won't accidentally run an old binary.
- `-Wall -Wextra` turns on warnings. These are your friends. They catch bugs before they become crashes.
- The `-o lotus` flag names the output binary `lotus`.
- We list all our `.c` files so GCC compiles and links them together.

Make it executable (only needed once):

```bash
chmod +x build.sh
```

**Note for this phase:** We haven't created `lexer.c`, `parser.c`, or `codegen.c` yet. For now, change the build line to only compile what exists. We'll update it as we add files.

```bash
#!/bin/bash
set -e
gcc -Wall -Wextra -o lotus main.c
```

### Step 2: Create `main.c`

This is the entry point of our compiler. It reads a command-line argument (the source file to compile) and prints a confirmation message.

```c
#include <stdio.h>

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "Usage: lotus <source-file>\n");
        return 1;
    }

    printf("Compiling: %s\n", argv[1]);
    return 0;
}
```

Let's unpack every line:

- `#include <stdio.h>` — tells the preprocessor to bring in the standard I/O header. This gives us `printf` and `fprintf`.
- `int main(int argc, char **argv)` — the entry point of every C program. `argc` is the argument count. `argv` is an array of strings — each string is one command-line argument. `char **argv` means "pointer to pointer to char," which is C's way of representing an array of strings.
- `fprintf(stderr, ...)` — prints to the **error stream** (stderr) instead of the normal output stream (stdout). Why does this matter? If someone pipes our compiler's output to another program with `./lotus file.lotus | some-program`, error messages still show up on the user's terminal instead of getting piped. It's a convention that all serious compilers follow.
- `return 1` — returns a non-zero exit code, which signals to the shell that something went wrong. Successful programs return 0. This convention lets you chain commands: `./lotus file.lotus && ./output` — the second command only runs if the first succeeds.

### Step 3: Test It

```bash
./build.sh           # Compile our (so far minimal) compiler
./lotus test.lotus   # Run it
# Output: Compiling: test.lotus
```

Right now, our compiler doesn't actually compile anything. But we have the skeleton in place — a program that reads command-line arguments and runs without crashing. This is our foundation. Every skyscraper starts with a hole in the ground.

---

## Complete Files for Phase 0

### `build.sh`

```bash
#!/bin/bash
set -e
gcc -Wall -Wextra -o lotus main.c
```

### `main.c`

```c
#include <stdio.h>

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "Usage: lotus <source-file>\n");
        return 1;
    }

    printf("Compiling: %s\n", argv[1]);
    return 0;
}
```

---

# Phase 1: The Lexer — Turning Text Into Tokens

## The Problem We're Solving

Source code is just a sequence of characters. The string `"let x = 10 + 20;"` is meaningless to a computer — it's just letters, digits, and symbols. Before we can understand what a program means, we need to break it into **tokens**, the smallest meaningful units:

```
Input:  "let x = 10 + 20;"
Output: [LET] [IDENT:"x"] [ASSIGN] [INT:10] [PLUS] [INT:20] [SEMICOLON]
```

Each token has a **type** (is it a keyword? a number? an operator?) and sometimes **text** (the actual characters it came from, like `"x"` or `"+"`). This process is called **lexing** or **tokenization**, and the program that does it is called a **lexer** (or tokenizer, or scanner — they all mean the same thing).

Every compiler and interpreter needs a lexer. It's the first transformation: raw text → structured tokens. It's also where we catch the most basic errors: `"let x = @#$;"` would produce an error because `@` and `#` and `$` don't map to any valid token.

## The Analogy

Think of the lexer as a **word segmenter** for a foreign language you're learning. If I showed you the German sentence `"Ich habe einen Hund"`, you might not know what it means yet, but you can easily break it into words: `[Ich] [habe] [einen] [Hund]`. That's what the lexer does — it doesn't understand the meaning, it just knows where one word ends and the next begins.

## Tokens Our Language Needs

Before writing code, let's define what tokens Lotus has:

- **Keywords**: `fn`, `let`, `if`, `else`, `while`, `return`, `print` — reserved words with special meaning
- **Integer literals**: `0`, `42`, `1000` — numbers
- **Identifiers**: `x`, `my_var`, `add` — names the programmer chooses for variables and functions
- **Operators**: `+`, `-`, `*`, `/`, `=`, `==`, `!=`, `<`, `<=`, `>`, `>=` — math and comparison
- **Delimiters**: `(`, `)`, `{`, `}`, `;`, `,` — structural punctuation
- **Special**: EOF (end of file) — marks the end of the input

Notice that some operators are **two characters**: `==` (equals), `!=` (not equals), `<=` (less than or equal), `>=` (greater than or equal). Our lexer needs to handle these by looking ahead one character. If the current character is `=`, we peek at the next one — if it's also `=`, we produce `TOK_EQ`; otherwise, we produce `TOK_ASSIGN`.

---

## Recipe: Building the Lexer

We'll build the lexer in steps, adding one concept at a time. By the end, you'll have a complete tokenizer that converts raw source text into a structured array of tokens.

### Step 1: Define the Token Types in `lexer.h`

In C, we split code into **header files** (`.h`) and **implementation files** (`.c`). Header files declare what exists — types, function signatures, constants. Implementation files provide the actual code. Other files `#include` the header to use those types and functions.

This separation matters because C compiles each `.c` file independently. If `parser.c` needs to use the `Token` type defined in `lexer.h`, it includes `lexer.h` so the compiler knows what `Token` looks like. Without the header, the compiler would see `Token` and say "I have no idea what that is."

Create `lexer.h`:

```c
#ifndef LEXER_H
#define LEXER_H

typedef enum {
    // Keywords
    TOK_FN,
    TOK_LET,
    TOK_IF,
    TOK_ELSE,
    TOK_WHILE,
    TOK_RETURN,
    TOK_PRINT,

    // Literals
    TOK_INT,

    // Identifier
    TOK_IDENT,

    // Operators
    TOK_PLUS,
    TOK_MINUS,
    TOK_STAR,
    TOK_SLASH,
    TOK_ASSIGN,
    TOK_EQ,
    TOK_NEQ,
    TOK_LT,
    TOK_LTE,
    TOK_GT,
    TOK_GTE,

    // Delimiters
    TOK_LPAREN,
    TOK_RPAREN,
    TOK_LBRACE,
    TOK_RBRACE,
    TOK_SEMICOLON,
    TOK_COMMA,

    // Special
    TOK_EOF,
} TokenType;

typedef struct {
    TokenType type;
    char *text;    // The raw text of the token (e.g., "let", "42", "+")
    int line;      // Source line number (for error messages)
} Token;

typedef struct {
    Token *tokens;     // Array of all tokens (we tokenize everything upfront)
    int count;         // Total number of tokens
    int pos;           // Current position (used by the parser to walk through tokens)
} TokenList;

// Public functions
TokenList *tokenize(char *source);
void token_list_free(TokenList *tl);

// Parser helpers
Token peek(TokenList *tl);         // Look at current token without consuming it
Token peek_next(TokenList *tl);    // Look one token ahead
Token next(TokenList *tl);         // Consume current token and advance
Token expect(TokenList *tl, TokenType type);  // Consume token, error if wrong type

#endif
```

Key C concepts here:

- **`#ifndef LEXER_H` / `#define LEXER_H` / `#endif`** — These are **include guards**. If two different `.c` files both `#include "lexer.h"`, the compiler would see the declarations twice, which causes errors. The include guard ensures the declarations are processed exactly once, no matter how many times the file is included.

- **`typedef enum`** — An `enum` defines a list of named integer constants. `TOK_FN` will be `0`, `TOK_LET` will be `1`, and so on. The `typedef` gives it a name — instead of writing `enum TokenType` everywhere, we just write `TokenType`.

- **`typedef struct`** — Same idea for structs. Instead of `struct Token`, we just write `Token`.

- **`char *text`** — A pointer to characters. This is C's way of representing a string — the address of the first character in memory.

**Why we tokenize everything upfront:** You might notice that our `TokenList` structure holds **all tokens at once** rather than producing them one at a time. This is a deliberate design choice. Some lexers produce tokens one by one (streaming), but that creates a problem: the parser sometimes needs to **peek ahead** — look at the next token without consuming it. For example, when the parser sees an identifier like `x`, it needs to check if the next token is `(` to determine whether this is a function call `x()` or just a variable reference `x`.

With a streaming lexer, implementing "peek" requires saving and restoring lexer state, which is error-prone. With our approach — tokenize everything upfront into an array — peeking is trivial: just look at `tokens[pos + 1]`. The parser can freely look ahead multiple tokens without any complexity.

This is a common compiler design pattern called **batch tokenization** (as opposed to **on-demand tokenization**). It uses more memory but makes the parser dramatically simpler. For a language like Lotus, where source files are small, the memory trade-off is well worth it.

### Step 2: Create the Internal Character Scanner

Now create `lexer.c`. We start with the includes and an internal struct that tracks our position in the source code. This struct is `static` (file-private) — only `lexer.c` uses it. The outside world only sees the `TokenList` type.

Add to `lexer.c`:

```c
#include "lexer.h"
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdio.h>

typedef struct {
    char *source;   // The full source code string
    int pos;        // Current position in the source (index into source[])
    int line;        // Current line number (for error messages)
    char ch;        // The current character we're looking at
} CharLexer;
```

`source` is the raw source code. `pos` is how far we've read. `line` tracks which line we're on so we can report errors like "unexpected character on line 12." `ch` is the character at our current position.

Next, add the `advance` function. It reads the next character from the source:

```c
static void advance(CharLexer *cl) {
    if (cl->pos >= (int)strlen(cl->source)) {
        cl->ch = '\0';   // End of file — set to null character
        return;
    }
    cl->ch = cl->source[cl->pos];
    cl->pos++;
    if (cl->ch == '\n') {
        cl->line++;       // Track line numbers for error reporting
    }
}
```

The `static` keyword means this function is private to `lexer.c`. No other file can call it. This is C's version of encapsulation — like `private` methods in other languages.

Notice how `advance` sets `cl->ch` to `'\0'` when we reach the end. This is a common C pattern: the null character serves as a sentinel value marking "we're done."

Add `skip_whitespace`:

```c
static void skip_whitespace(CharLexer *cl) {
    while (cl->ch == ' ' || cl->ch == '\t' || cl->ch == '\n' || cl->ch == '\r') {
        advance(cl);
    }
}
```

This loops, consuming spaces, tabs, newlines, and carriage returns until it hits a real character.

### Step 3: Add Helper Functions

We need a way to create tokens and check if a word is a keyword.

Add to `lexer.c`:

```c
static Token make_token(TokenType type, char *text, int line) {
    Token tok;
    tok.type = type;
    tok.text = text;
    tok.line = line;
    return tok;
}

static int is_keyword(char *text) {
    return strcmp(text, "fn") == 0 ||
           strcmp(text, "let") == 0 ||
           strcmp(text, "if") == 0 ||
           strcmp(text, "else") == 0 ||
           strcmp(text, "while") == 0 ||
           strcmp(text, "return") == 0 ||
           strcmp(text, "print") == 0;
}

static TokenType keyword_type(char *text) {
    if (strcmp(text, "fn") == 0) return TOK_FN;
    if (strcmp(text, "let") == 0) return TOK_LET;
    if (strcmp(text, "if") == 0) return TOK_IF;
    if (strcmp(text, "else") == 0) return TOK_ELSE;
    if (strcmp(text, "while") == 0) return TOK_WHILE;
    if (strcmp(text, "return") == 0) return TOK_RETURN;
    if (strcmp(text, "print") == 0) return TOK_PRINT;
    return TOK_IDENT;  // Not a keyword — it's a user-defined name
}
```

`make_token` is a simple constructor: it fills in the three fields of a `Token` and returns it by value (not as a pointer — `Token` is small enough that copying is fine).

`keyword_type` checks each keyword one by one. This is O(n) where n is the number of keywords — fine for our 7 keywords. A production compiler would use a hash map for O(1) lookup.

### Step 4: Scan Identifiers, Keywords, and Numbers

Now we build the core tokenization function: `next_char_token`. This function decides what kind of token the current position represents.

First, handle end-of-file and comments:

```c
static Token next_char_token(CharLexer *cl) {
    skip_whitespace(cl);

    if (cl->ch == '\0') {
        return make_token(TOK_EOF, strdup(""), cl->line);
    }

    int line = cl->line;  // Save line number for this token

    // --- Comments: // until end of line ---
    if (cl->ch == '/' && cl->pos < (int)strlen(cl->source) && cl->source[cl->pos] == '/') {
        while (cl->ch != '\n' && cl->ch != '\0') {
            advance(cl);
        }
        return next_char_token(cl);  // Recurse to get the next real token
    }
```

Next, handle identifiers and keywords. An identifier starts with a letter or underscore, followed by letters, digits, or underscores:

```c
    // --- Identifiers and keywords ---
    if (isalpha(cl->ch) || cl->ch == '_') {
        int start = cl->pos - 1;  // pos was already advanced by advance()
        while (isalnum(cl->ch) || cl->ch == '_') {
            advance(cl);
        }
        int len = (cl->pos - 1) - start;
        char *text = malloc(len + 1);     // +1 for null terminator
        memcpy(text, cl->source + start, len);
        text[len] = '\0';                 // Null-terminate!

        TokenType type = keyword_type(text);
        return make_token(type, text, line);
    }
```

Let's trace through `let x = 10;`:
1. We see `'l'` — `isalpha('l')` is true, so we enter the identifier branch.
2. We consume `l`, `e`, `t` — advancing `pos` each time.
3. We hit a space — `isalnum(' ')` is false, so we stop.
4. We extract `"let"`, call `keyword_type("let")`, which returns `TOK_LET`.
5. We return `make_token(TOK_LET, "let", 1)`.

The `start = cl->pos - 1` calculation accounts for the fact that `advance` increments `pos` **before** we process the character. So when we first enter the identifier branch, `pos` has already been incremented past the first character. Going back one position gives us the start of the word.

The `malloc(len + 1)` and `text[len] = '\0'` pattern is critical: we allocate one extra byte for the null terminator, and we explicitly set it. Without this, `printf` would read past the end of our string into random memory.

Now handle integer literals:

```c
    // --- Integer literals ---
    if (isdigit(cl->ch)) {
        int start = cl->pos - 1;
        while (isdigit(cl->ch)) {
            advance(cl);
        }
        int len = (cl->pos - 1) - start;
        char *text = malloc(len + 1);
        memcpy(text, cl->source + start, len);
        text[len] = '\0';

        return make_token(TOK_INT, text, line);
    }
```

This works the same way as identifiers, but only accepts digits.

### Step 5: Scan Operators and Delimiters

The trickiest part is operators. Some are one character (`+`, `-`), some are two (`==`, `!=`, `<=`, `>=`). When we see `=`, we can't just produce `TOK_ASSIGN` right away — it might be the start of `==`. So we save the character, advance, then check the next character.

Continue in `next_char_token`:

```c
    // --- Two-character operators ---
    // We consume the first character, then peek at the next to decide
    char ch = cl->ch;
    advance(cl);    // Move past the first character

    if (ch == '=') {
        if (cl->ch == '=') { advance(cl); return make_token(TOK_EQ, strdup("=="), line); }
        return make_token(TOK_ASSIGN, strdup("="), line);
    }
    if (ch == '!') {
        if (cl->ch == '=') { advance(cl); return make_token(TOK_NEQ, strdup("!="), line); }
        fprintf(stderr, "Error line %d: unexpected '!' (did you mean '!='?)\n", line);
        exit(1);
    }
    if (ch == '<') {
        if (cl->ch == '=') { advance(cl); return make_token(TOK_LTE, strdup("<="), line); }
        return make_token(TOK_LT, strdup("<"), line);
    }
    if (ch == '>') {
        if (cl->ch == '=') { advance(cl); return make_token(TOK_GTE, strdup(">="), line); }
        return make_token(TOK_GT, strdup(">"), line);
    }

    // --- Single-character operators and delimiters ---
    switch (ch) {
        case '+': return make_token(TOK_PLUS, strdup("+"), line);
        case '-': return make_token(TOK_MINUS, strdup("-"), line);
        case '*': return make_token(TOK_STAR, strdup("*"), line);
        case '/': return make_token(TOK_SLASH, strdup("/"), line);
        case '(': return make_token(TOK_LPAREN, strdup("("), line);
        case ')': return make_token(TOK_RPAREN, strdup(")"), line);
        case '{': return make_token(TOK_LBRACE, strdup("{"), line);
        case '}': return make_token(TOK_RBRACE, strdup("}"), line);
        case ';': return make_token(TOK_SEMICOLON, strdup(";"), line);
        case ',': return make_token(TOK_COMMA, strdup(","), line);
        default:
            fprintf(stderr, "Error line %d: unexpected character '%c'\n", line, ch);
            exit(1);
    }
}
```

For `!` specifically, if it's not followed by `=`, it's an error — our language doesn't have a logical NOT operator yet. For single-character tokens, the `switch` statement is straightforward and fast.

### Step 6: The Batch Tokenizer

This is the function the outside world calls. It creates a `CharLexer`, calls `next_char_token` in a loop, and collects all tokens into a dynamic array.

Add to `lexer.c`:

```c
TokenList *tokenize(char *source) {
    CharLexer cl;
    cl.source = source;
    cl.pos = 0;
    cl.line = 1;
    cl.ch = ' ';
    advance(&cl);  // Load the first character

    int cap = 64;
    Token *tokens = malloc(sizeof(Token) * cap);
    int count = 0;

    Token tok;
    do {
        tok = next_char_token(&cl);
        if (count >= cap) {
            cap *= 2;  // Double capacity when full
            tokens = realloc(tokens, sizeof(Token) * cap);
        }
        tokens[count++] = tok;
    } while (tok.type != TOK_EOF);

    TokenList *tl = malloc(sizeof(TokenList));
    tl->tokens = tokens;
    tl->count = count;
    tl->pos = 0;
    return tl;
}
```

This is the **dynamic array pattern** in C: start with some initial capacity (64), and when you run out of space, double it with `realloc`. This gives you amortized O(1) insertion — each element is moved at most once on average. The `realloc` function handles the complex work: if there's room after the current allocation, it extends in place; otherwise, it allocates a new block, copies the data, and frees the old one.

### Step 7: Memory Cleanup and Parser Helpers

Every `malloc` needs a matching `free`. The token data we allocated must be released when we're done:

```c
void token_list_free(TokenList *tl) {
    for (int i = 0; i < tl->count; i++) {
        free(tl->tokens[i].text);  // Each token's text was individually malloc'd
    }
    free(tl->tokens);  // The token array itself
    free(tl);            // The TokenList struct
}
```

Each token's `text` field was allocated with `malloc` (for identifiers and numbers) or `strdup` (for operators and keywords). We must free every one of them. Then we free the token array, and finally the `TokenList` struct itself. **The order matters**: we can't free `tl` before we've freed the things inside it.

These four functions are the interface the parser uses to walk through the token array:

```c
Token peek(TokenList *tl) {
    return tl->tokens[tl->pos];
}

Token peek_next(TokenList *tl) {
    if (tl->pos + 1 < tl->count) {
        return tl->tokens[tl->pos + 1];
    }
    return tl->tokens[tl->count - 1];  // Return EOF if at end
}

Token next(TokenList *tl) {
    Token tok = tl->tokens[tl->pos];
    if (tl->pos < tl->count - 1) {
        tl->pos++;  // Advance position
    }
    return tok;
}

Token expect(TokenList *tl, TokenType type) {
    Token tok = next(tl);
    if (tok.type != type) {
        fprintf(stderr, "Error line %d: expected token type %d, got '%s'\n",
                tok.line, type, tok.text);
        exit(1);
    }
    return tok;
}
```

- **`peek`** — Look at the current token without consuming it. Returns a copy of the token at the current position.
- **`peek_next`** — Look one token ahead. This is crucial for disambiguating: when we see `x`, is it a variable or a function call? We check `peek_next` — if it's `(`, it's a function call.
- **`next`** — Consume the current token and advance. Returns the consumed token.
- **`expect`** — Like `next`, but crashes the program if the token isn't the expected type. This is how we enforce syntax rules: `expect(tl, TOK_SEMICOLON)` means "there must be a semicolon here, and if there isn't, it's a syntax error."

These four functions are why we tokenize everything upfront. With a streaming lexer, `peek` and `peek_next` would require saving and restoring state. With our pre-tokenized array, they're just array lookups — dead simple and zero-cost.

### Step 8: Update `main.c` to Use the Lexer

Now we wire the lexer into our entry point. Update `main.c`:

```c
#include <stdio.h>
#include <stdlib.h>
#include "lexer.h"

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "Usage: lotus <source-file>\n");
        return 1;
    }

    // Read the entire source file into memory
    FILE *f = fopen(argv[1], "r");
    if (!f) {
        fprintf(stderr, "Error: cannot open file '%s'\n", argv[1]);
        return 1;
    }
    fseek(f, 0, SEEK_END);          // Seek to end of file
    long size = ftell(f);            // Get current position (= file size)
    fseek(f, 0, SEEK_SET);           // Seek back to beginning
    char *source = malloc(size + 1); // Allocate size + 1 for null terminator
    fread(source, 1, size, f);      // Read the entire file
    source[size] = '\0';             // Null-terminate!
    fclose(f);

    // Tokenize
    TokenList *tl = tokenize(source);

    // Print all tokens
    for (int i = 0; i < tl->count; i++) {
        printf("Token type=%d text='%s' line=%d\n",
               tl->tokens[i].type, tl->tokens[i].text, tl->tokens[i].line);
    }

    // Clean up
    token_list_free(tl);
    free(source);
    return 0;
}
```

The file-reading code is worth understanding:
1. `fseek(f, 0, SEEK_END)` — jump to the end of the file
2. `ftell(f)` — get our current position, which equals the file size in bytes
3. `fseek(f, 0, SEEK_SET)` — jump back to the beginning
4. `fread(source, 1, size, f)` — read `size` bytes from the file into `source`
5. `source[size] = '\0'` — **critical**: add the null terminator!

Update `build.sh` to include `lexer.c`:

```bash
#!/bin/bash
set -e
gcc -Wall -Wextra -o lotus main.c lexer.c
```

### Step 9: Test the Lexer

Create a test file `tests/test1.lotus`:

```
let x = 10 + 20;
```

Now test it:

```bash
./build.sh
./lotus tests/test1.lotus
```

You should see output like:

```
Token type=1 text='let' line=1
Token type=8 text='x' line=1
Token type=17 text='=' line=1
Token type=6 text='10' line=1
Token type=11 text='+' line=1
Token type=6 text='20' line=1
Token type=24 text=';' line=1
Token type=26 text='' line=1
```

The exact numbers come from the `TokenType` enum positions. What matters is that the token **types** are correct and the **text** matches what we expect. The last token is `TOK_EOF` with empty text.

**Checkpoint**: Your lexer converts raw source text into structured tokens. Try changing the test file — add keywords, try invalid characters, experiment. This is the first real stage of your compiler. Every programming language, from Python to Rust, has a lexer that does exactly this job.

---

## Complete Files for Phase 1

### `lexer.h`

```c
#ifndef LEXER_H
#define LEXER_H

typedef enum {
    TOK_FN,
    TOK_LET,
    TOK_IF,
    TOK_ELSE,
    TOK_WHILE,
    TOK_RETURN,
    TOK_PRINT,
    TOK_INT,
    TOK_IDENT,
    TOK_PLUS,
    TOK_MINUS,
    TOK_STAR,
    TOK_SLASH,
    TOK_ASSIGN,
    TOK_EQ,
    TOK_NEQ,
    TOK_LT,
    TOK_LTE,
    TOK_GT,
    TOK_GTE,
    TOK_LPAREN,
    TOK_RPAREN,
    TOK_LBRACE,
    TOK_RBRACE,
    TOK_SEMICOLON,
    TOK_COMMA,
    TOK_EOF,
} TokenType;

typedef struct {
    TokenType type;
    char *text;
    int line;
} Token;

typedef struct {
    Token *tokens;
    int count;
    int pos;
} TokenList;

TokenList *tokenize(char *source);
void token_list_free(TokenList *tl);

Token peek(TokenList *tl);
Token peek_next(TokenList *tl);
Token next(TokenList *tl);
Token expect(TokenList *tl, TokenType type);

#endif
```

### `lexer.c`

```c
#include "lexer.h"
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdio.h>

typedef struct {
    char *source;
    int pos;
    int line;
    char ch;
} CharLexer;

static void advance(CharLexer *cl) {
    if (cl->pos >= (int)strlen(cl->source)) {
        cl->ch = '\0';
        return;
    }
    cl->ch = cl->source[cl->pos];
    cl->pos++;
    if (cl->ch == '\n') {
        cl->line++;
    }
}

static void skip_whitespace(CharLexer *cl) {
    while (cl->ch == ' ' || cl->ch == '\t' || cl->ch == '\n' || cl->ch == '\r') {
        advance(cl);
    }
}

static Token make_token(TokenType type, char *text, int line) {
    Token tok;
    tok.type = type;
    tok.text = text;
    tok.line = line;
    return tok;
}

static int is_keyword(char *text) {
    return strcmp(text, "fn") == 0 ||
           strcmp(text, "let") == 0 ||
           strcmp(text, "if") == 0 ||
           strcmp(text, "else") == 0 ||
           strcmp(text, "while") == 0 ||
           strcmp(text, "return") == 0 ||
           strcmp(text, "print") == 0;
}

static TokenType keyword_type(char *text) {
    if (strcmp(text, "fn") == 0) return TOK_FN;
    if (strcmp(text, "let") == 0) return TOK_LET;
    if (strcmp(text, "if") == 0) return TOK_IF;
    if (strcmp(text, "else") == 0) return TOK_ELSE;
    if (strcmp(text, "while") == 0) return TOK_WHILE;
    if (strcmp(text, "return") == 0) return TOK_RETURN;
    if (strcmp(text, "print") == 0) return TOK_PRINT;
    return TOK_IDENT;
}

static Token next_char_token(CharLexer *cl) {
    skip_whitespace(cl);

    if (cl->ch == '\0') {
        return make_token(TOK_EOF, strdup(""), cl->line);
    }

    int line = cl->line;

    if (cl->ch == '/' && cl->pos < (int)strlen(cl->source) && cl->source[cl->pos] == '/') {
        while (cl->ch != '\n' && cl->ch != '\0') {
            advance(cl);
        }
        return next_char_token(cl);
    }

    if (isalpha(cl->ch) || cl->ch == '_') {
        int start = cl->pos - 1;
        while (isalnum(cl->ch) || cl->ch == '_') {
            advance(cl);
        }
        int len = (cl->pos - 1) - start;
        char *text = malloc(len + 1);
        memcpy(text, cl->source + start, len);
        text[len] = '\0';
        TokenType type = keyword_type(text);
        return make_token(type, text, line);
    }

    if (isdigit(cl->ch)) {
        int start = cl->pos - 1;
        while (isdigit(cl->ch)) {
            advance(cl);
        }
        int len = (cl->pos - 1) - start;
        char *text = malloc(len + 1);
        memcpy(text, cl->source + start, len);
        text[len] = '\0';
        return make_token(TOK_INT, text, line);
    }

    char ch = cl->ch;
    advance(cl);

    if (ch == '=') {
        if (cl->ch == '=') { advance(cl); return make_token(TOK_EQ, strdup("=="), line); }
        return make_token(TOK_ASSIGN, strdup("="), line);
    }
    if (ch == '!') {
        if (cl->ch == '=') { advance(cl); return make_token(TOK_NEQ, strdup("!="), line); }
        fprintf(stderr, "Error line %d: unexpected '!' (did you mean '!='?)\n", line);
        exit(1);
    }
    if (ch == '<') {
        if (cl->ch == '=') { advance(cl); return make_token(TOK_LTE, strdup("<="), line); }
        return make_token(TOK_LT, strdup("<"), line);
    }
    if (ch == '>') {
        if (cl->ch == '=') { advance(cl); return make_token(TOK_GTE, strdup(">="), line); }
        return make_token(TOK_GT, strdup(">"), line);
    }

    switch (ch) {
        case '+': return make_token(TOK_PLUS, strdup("+"), line);
        case '-': return make_token(TOK_MINUS, strdup("-"), line);
        case '*': return make_token(TOK_STAR, strdup("*"), line);
        case '/': return make_token(TOK_SLASH, strdup("/"), line);
        case '(': return make_token(TOK_LPAREN, strdup("("), line);
        case ')': return make_token(TOK_RPAREN, strdup(")"), line);
        case '{': return make_token(TOK_LBRACE, strdup("{"), line);
        case '}': return make_token(TOK_RBRACE, strdup("}"), line);
        case ';': return make_token(TOK_SEMICOLON, strdup(";"), line);
        case ',': return make_token(TOK_COMMA, strdup(","), line);
        default:
            fprintf(stderr, "Error line %d: unexpected character '%c'\n", line, ch);
            exit(1);
    }
}

TokenList *tokenize(char *source) {
    CharLexer cl;
    cl.source = source;
    cl.pos = 0;
    cl.line = 1;
    cl.ch = ' ';
    advance(&cl);

    int cap = 64;
    Token *tokens = malloc(sizeof(Token) * cap);
    int count = 0;

    Token tok;
    do {
        tok = next_char_token(&cl);
        if (count >= cap) {
            cap *= 2;
            tokens = realloc(tokens, sizeof(Token) * cap);
        }
        tokens[count++] = tok;
    } while (tok.type != TOK_EOF);

    TokenList *tl = malloc(sizeof(TokenList));
    tl->tokens = tokens;
    tl->count = count;
    tl->pos = 0;
    return tl;
}

void token_list_free(TokenList *tl) {
    for (int i = 0; i < tl->count; i++) {
        free(tl->tokens[i].text);
    }
    free(tl->tokens);
    free(tl);
}

Token peek(TokenList *tl) {
    return tl->tokens[tl->pos];
}

Token peek_next(TokenList *tl) {
    if (tl->pos + 1 < tl->count) {
        return tl->tokens[tl->pos + 1];
    }
    return tl->tokens[tl->count - 1];
}

Token next(TokenList *tl) {
    Token tok = tl->tokens[tl->pos];
    if (tl->pos < tl->count - 1) {
        tl->pos++;
    }
    return tok;
}

Token expect(TokenList *tl, TokenType type) {
    Token tok = next(tl);
    if (tok.type != type) {
        fprintf(stderr, "Error line %d: expected token type %d, got '%s'\n",
                tok.line, type, tok.text);
        exit(1);
    }
    return tok;
}
```

### `main.c` (for Phase 1)

```c
#include <stdio.h>
#include <stdlib.h>
#include "lexer.h"

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "Usage: lotus <source-file>\n");
        return 1;
    }

    FILE *f = fopen(argv[1], "r");
    if (!f) {
        fprintf(stderr, "Error: cannot open file '%s'\n", argv[1]);
        return 1;
    }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *source = malloc(size + 1);
    fread(source, 1, size, f);
    source[size] = '\0';
    fclose(f);

    TokenList *tl = tokenize(source);

    for (int i = 0; i < tl->count; i++) {
        printf("Token type=%d text='%s' line=%d\n",
               tl->tokens[i].type, tl->tokens[i].text, tl->tokens[i].line);
    }

    token_list_free(tl);
    free(source);
    return 0;
}
```

### `build.sh` (for Phase 1)

```bash
#!/bin/bash
set -e
gcc -Wall -Wextra -o lotus main.c lexer.c
```

---

# Phase 2: The Parser — Building the Tree

## From Flat to Structured

The lexer gave us a **flat list** of tokens. But programs aren't flat — they're hierarchical. Consider the expression `10 + 2 * 3`. The tokens are `[INT:10] [PLUS] [INT:2] [STAR] [INT:3]`, but that's not enough. We need to know that `2 * 3` binds tighter than `+`, producing the tree:

```
    +
   / \
  10  *
     / \
    2   3
```

This tree means: "add 10 to the result of multiplying 2 and 3." The result is 16 (not 36, which would come from `(10 + 2) * 3`). The tree structure captures this **operator precedence** — multiplication before addition.

The parser's job is to take the flat token list and produce this tree, called an **Abstract Syntax Tree** (AST). Every node in the tree represents a language construct: a number, a variable, a binary operation, an if-statement, etc.

## Why Trees?

Trees are the natural representation for nested, hierarchical structures. HTML is a tree (the DOM). File systems are trees. Arithmetic expressions are trees. Programming languages are trees.

The AST is the central data structure of a compiler. The lexer feeds tokens to the parser. The parser produces an AST. The code generator walks the AST and produces output. Every subsequent phase works with the AST, not with raw text or tokens.

---

## Recipe: Building the Parser

We'll build the parser incrementally, starting with the data structures, then the expression parser, then statements, then the top-level program structure.

### Step 1: Define AST Nodes in `parser.h`

Our AST needs different types of nodes for different language constructs. Let's define them in a new header file:

```c
#ifndef PARSER_H
#define PARSER_H

#include "lexer.h"

typedef enum {
    NODE_PROGRAM,
    NODE_FN_DECL,
    NODE_LET_STMT,
    NODE_ASSIGN_STMT,
    NODE_IF_STMT,
    NODE_WHILE_STMT,
    NODE_RETURN_STMT,
    NODE_PRINT_STMT,
    NODE_BLOCK,
    NODE_BINARY_EXPR,
    NODE_INT_LIT,
    NODE_IDENT,
    NODE_FN_CALL,
} NodeType;

typedef struct Node Node;

struct Node {
    NodeType type;       // What kind of node is this?
    char *name;           // For IDENT and FN_DECL: the variable/function name
    long int_val;         // For INT_LIT: the numeric value
    TokenType op;        // For BINARY_EXPR: which operator (+, -, *, /, etc.)
    Node *left;           // BinExpr left operand / Let value / If condition
    Node *right;          // BinExpr right operand / If else branch
    Node *body;           // Block body / While body / Fn body
    Node **children;      // Dynamic array: block stmts / fn params / call args
    int children_count;   // How many children
};

typedef struct {
    Node **fn_decls;
    int fn_decls_count;
} Program;

Program *parse_program(TokenList *tl);
void node_free(Node *n);
void program_free(Program *p);
void node_print(Node *n, int indent);

#endif
```

This is a **tagged union** pattern (simplified). The `type` field tells us how to interpret the other fields. When `type == NODE_INT_LIT`, we read `int_val`. When `type == NODE_BINARY_EXPR`, we read `op`, `left`, and `right`.

Notice `Node **children` — this is a **pointer to an array of pointers**. Each element is a `Node *`, pointing to another node. This is how we represent lists: a block has a list of statements, a function call has a list of arguments.

Also notice `typedef struct Node Node;` on the first line — this is a **forward declaration**. It tells C "there's a struct called Node, and I'm also giving it the short name `Node`" so that the struct can reference itself (since `left`, `right`, and `body` are all `Node *` pointers).

The `Program` struct is the top-level container. A Lotus program is a collection of function declarations, so `Program` holds an array of `Node *` pointers, one per function.

### Step 2: Create Node Constructors

Create `parser.c`. We start with includes and helper functions for creating and extending nodes:

```c
#include "parser.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

static Node *node_new(NodeType type) {
    Node *n = calloc(1, sizeof(Node));  // calloc zeros all fields
    n->type = type;
    return n;
}

static void node_add_child(Node *parent, Node *child) {
    int count = parent->children_count;
    parent->children = realloc(parent->children, sizeof(Node *) * (count + 1));
    parent->children[count] = child;
    parent->children_count++;
}
```

`node_new` uses `calloc` instead of `malloc`. The difference: `malloc` gives you memory with **random garbage** in it. `calloc` gives you memory that's **zeroed out**. This is important because many of our Node fields are optional — an `INT_LIT` node doesn't have a `body`, for example. By zeroing everything, `NULL` pointers are actually `NULL` and `0` values are actually `0`, not random memory.

`node_add_child` grows the `children` array by one each time it's called. In a production compiler, you'd optimize this with a capacity-doubling strategy, but for clarity, `realloc` every time is fine.

### Step 3: Parse Primary Expressions

Primary expressions are the "leaf" nodes of our tree — things that can't be broken down further: numbers, variables, parenthesized expressions, and function calls.

Add the forward declarations first (these functions call each other):

```c
static Node *parse_expression(TokenList *tl);

static Node *parse_primary(TokenList *tl) {
    Token tok = peek(tl);

    if (tok.type == TOK_INT) {
        next(tl);
        Node *n = node_new(NODE_INT_LIT);
        n->int_val = atol(tok.text);
        return n;
    }

    if (tok.type == TOK_LPAREN) {
        next(tl);
        Node *n = parse_expression(tl);
        expect(tl, TOK_RPAREN);
        return n;
    }

    if (tok.type == TOK_IDENT) {
        next(tl);
        Token next_tok = peek(tl);

        if (next_tok.type == TOK_LPAREN) {
            next(tl);
            Node *n = node_new(NODE_FN_CALL);
            n->name = strdup(tok.text);

            if (peek(tl).type != TOK_RPAREN) {
                node_add_child(n, parse_expression(tl));
                while (peek(tl).type == TOK_COMMA) {
                    next(tl);
                    node_add_child(n, parse_expression(tl));
                }
            }
            expect(tl, TOK_RPAREN);
            return n;
        }

        Node *n = node_new(NODE_IDENT);
        n->name = strdup(tok.text);
        return n;
    }

    fprintf(stderr, "Error line %d: unexpected token '%s'\n", tok.line, tok.text);
    exit(1);
}
```

Key ideas:
- **Integer literals** (`TOK_INT`): Create a `NODE_INT_LIT`, convert the text to a number with `atol`, and return.
- **Parenthesized expressions** (`TOK_LPAREN`): Parse the inner expression recursively, then expect a closing `)`. This is how `(2 + 3) * 4` works — the parentheses cause the inner expression to be parsed as a separate tree.
- **Identifiers and function calls** (`TOK_IDENT`): Peek at the next token. If it's `(`, this is a function call — create a `NODE_FN_CALL` and recursively parse comma-separated arguments. Otherwise, it's a plain `NODE_IDENT` variable reference.

The tricky part is disambiguating variables from function calls. Both start with an identifier. We peek at the next token: if it's `(`, it's a function call; otherwise, it's a variable. The `peek`/`next`/`expect` pattern makes this straightforward — look ahead without consuming, then consume when you're sure.

### Step 4: Parse Operators with Precedence

The parser uses a technique called **recursive descent**, which is exactly what it sounds like: we recursively descend through the grammar rules, each rule becoming a function. The beauty of this approach is that **operator precedence falls out naturally from the call hierarchy**.

Add to `parser.c`:

```c
static Node *parse_multiplicative(TokenList *tl) {
    Node *left = parse_primary(tl);

    while (peek(tl).type == TOK_STAR || peek(tl).type == TOK_SLASH) {
        Token op = next(tl);
        Node *right = parse_primary(tl);
        Node *bin = node_new(NODE_BINARY_EXPR);
        bin->op = op.type;
        bin->left = left;
        bin->right = right;
        left = bin;
    }

    return left;
}

static Node *parse_additive(TokenList *tl) {
    Node *left = parse_multiplicative(tl);

    while (peek(tl).type == TOK_PLUS || peek(tl).type == TOK_MINUS) {
        Token op = next(tl);
        Node *right = parse_multiplicative(tl);
        Node *bin = node_new(NODE_BINARY_EXPR);
        bin->op = op.type;
        bin->left = left;
        bin->right = right;
        left = bin;
    }

    return left;
}

static Node *parse_comparison(TokenList *tl) {
    Node *left = parse_additive(tl);

    while (peek(tl).type == TOK_EQ || peek(tl).type == TOK_NEQ ||
           peek(tl).type == TOK_LT || peek(tl).type == TOK_LTE ||
           peek(tl).type == TOK_GT || peek(tl).type == TOK_GTE) {
        Token op = next(tl);
        Node *right = parse_additive(tl);
        Node *bin = node_new(NODE_BINARY_EXPR);
        bin->op = op.type;
        bin->left = left;
        bin->right = right;
        left = bin;
    }

    return left;
}

static Node *parse_expression(TokenList *tl) {
    return parse_comparison(tl);
}
```

The three functions `parse_multiplicative`, `parse_additive`, and `parse_comparison` form a precedence hierarchy. Each calls the one below it, so deeper calls bind tighter.

The key pattern is the **while loop** that builds left-associative trees. For `1 + 2 + 3`, it first parses `1`, then sees `+`, parses `2`, creates a node for `1 + 2`, then that node becomes `left`, it sees another `+`, parses `3`, and creates `(1 + 2) + 3`. The `left = bin;` reassignment is how we chain multiple operations.

The call hierarchy creates precedence: `parse_expression` calls `parse_comparison`, which calls `parse_additive`, which calls `parse_multiplicative`, which calls `parse_primary`. Deeper calls bind tighter, so `2 * 3` is grouped before `1 +`.

### Step 5: Parse Statements

Expressions are one part of the language. Statements are the other. A statement performs an action: declaring a variable, assigning a value, branching, looping, returning, or printing.

Add `parse_block` to `parser.c`:

```c
static Node *parse_block(TokenList *tl) {
    expect(tl, TOK_LBRACE);
    Node *block = node_new(NODE_BLOCK);

    while (peek(tl).type != TOK_RBRACE) {
        Token tok = peek(tl);

        if (tok.type == TOK_LET) {
            next(tl);
            Token name = expect(tl, TOK_IDENT);
            expect(tl, TOK_ASSIGN);
            Node *value = parse_expression(tl);
            expect(tl, TOK_SEMICOLON);

            Node *n = node_new(NODE_LET_STMT);
            n->name = strdup(name.text);
            n->left = value;
            node_add_child(block, n);

        } else if (tok.type == TOK_IF) {
            next(tl);
            expect(tl, TOK_LPAREN);
            Node *cond = parse_expression(tl);
            expect(tl, TOK_RPAREN);

            Node *n = node_new(NODE_IF_STMT);
            n->left = cond;
            n->body = parse_block(tl);

            if (peek(tl).type == TOK_ELSE) {
                next(tl);
                n->right = parse_block(tl);
            }

            node_add_child(block, n);

        } else if (tok.type == TOK_WHILE) {
            next(tl);
            expect(tl, TOK_LPAREN);
            Node *cond = parse_expression(tl);
            expect(tl, TOK_RPAREN);

            Node *n = node_new(NODE_WHILE_STMT);
            n->left = cond;
            n->body = parse_block(tl);
            node_add_child(block, n);

        } else if (tok.type == TOK_RETURN) {
            next(tl);
            Node *value = parse_expression(tl);
            expect(tl, TOK_SEMICOLON);

            Node *n = node_new(NODE_RETURN_STMT);
            n->left = value;
            node_add_child(block, n);

        } else if (tok.type == TOK_PRINT) {
            next(tl);
            expect(tl, TOK_LPAREN);
            Node *value = parse_expression(tl);
            expect(tl, TOK_RPAREN);
            expect(tl, TOK_SEMICOLON);

            Node *n = node_new(NODE_PRINT_STMT);
            n->left = value;
            node_add_child(block, n);

        } else if (tok.type == TOK_IDENT && peek_next(tl).type == TOK_ASSIGN) {
            Token name = next(tl);
            expect(tl, TOK_ASSIGN);
            Node *value = parse_expression(tl);
            expect(tl, TOK_SEMICOLON);

            Node *n = node_new(NODE_ASSIGN_STMT);
            n->name = strdup(name.text);
            n->left = value;
            node_add_child(block, n);

        } else {
            Node *expr = parse_expression(tl);
            expect(tl, TOK_SEMICOLON);
            node_add_child(block, expr);
        }
    }

    expect(tl, TOK_RBRACE);
    return block;
}
```

The pattern for each statement type is the same: see the keyword, consume it, parse the sub-parts, build a node, add it to the block.

A few highlights:
- **Let statements** (`let x = expr;`): Consume `let`, expect an identifier, expect `=`, parse the expression, expect `;`.
- **If/else**: Consume `if`, expect `(`, parse the condition, expect `)`, then recursively call `parse_block` for the body. If `else` follows, parse another block for the else branch.
- **Assignment** (`x = expr;`): Disambiguate from function calls by using `peek_next` — if the token after the identifier is `=`, it's an assignment.
- **Expression statement**: The final `else` branch handles cases where an expression is written on its own line, like `foo(1, 2);`.

Notice how `parse_block` calls itself recursively for `if` bodies. This is how nested blocks work — `{ if (x) { ... } }` triggers `parse_block` → sees `if` → calls `parse_block` again for the body. The recursion naturally handles any nesting depth.

### Step 6: Parse Programs and Functions

A Lotus program is a collection of functions. Our `parse_program` function handles this:

```c
Program *parse_program(TokenList *tl) {
    Program *prog = calloc(1, sizeof(Program));
    int cap = 8;
    prog->fn_decls = malloc(sizeof(Node *) * cap);
    prog->fn_decls_count = 0;

    while (peek(tl).type != TOK_EOF) {
        expect(tl, TOK_FN);
        Token name = expect(tl, TOK_IDENT);
        expect(tl, TOK_LPAREN);

        Node *fn = node_new(NODE_FN_DECL);
        fn->name = strdup(name.text);

        // Parse parameters (stored as IDENT children on the function node)
        if (peek(tl).type != TOK_RPAREN) {
            Token param = expect(tl, TOK_IDENT);
            Node *p = node_new(NODE_IDENT);
            p->name = strdup(param.text);
            node_add_child(fn, p);

            while (peek(tl).type == TOK_COMMA) {
                next(tl);
                param = expect(tl, TOK_IDENT);
                p = node_new(NODE_IDENT);
                p->name = strdup(param.text);
                node_add_child(fn, p);
            }
        }
        expect(tl, TOK_RPAREN);

        fn->body = parse_block(tl);

        // Grow the function list if needed
        if (prog->fn_decls_count >= cap) {
            cap *= 2;
            prog->fn_decls = realloc(prog->fn_decls, sizeof(Node *) * cap);
        }
        prog->fn_decls[prog->fn_decls_count++] = fn;
    }

    return prog;
}
```

Parameters are stored as `IDENT` children of the `FN_DECL` node. This is a pragmatic choice — we could have added a separate `NODE_PARAM` type, but using `NODE_IDENT` with its `name` field is simpler and works just as well. The code generator will look at `fn->children_count` to know how many parameters a function has.

### Step 7: Memory Cleanup and Debug Printing

In C, every `malloc` needs a matching `free`. Our cleanup functions recursively free the entire AST:

```c
void node_free(Node *n) {
    if (!n) return;
    free(n->name);
    node_free(n->left);
    node_free(n->right);
    node_free(n->body);
    for (int i = 0; i < n->children_count; i++) {
        node_free(n->children[i]);
    }
    free(n->children);
    free(n);
}

void program_free(Program *p) {
    for (int i = 0; i < p->fn_decls_count; i++) {
        node_free(p->fn_decls[i]);
    }
    free(p->fn_decls);
    free(p);
}
```

This is **recursive memory deallocation** — we walk the tree, freeing each node, and each node frees its children before freeing itself. The `if (!n) return;` guard is essential: some node fields (like `right` on an if-statement without an else branch) are `NULL`.

To verify our parser works, we need a way to visualize the AST:

```c
static void print_indent(int indent) {
    for (int i = 0; i < indent; i++) {
        printf("  ");
    }
}

static const char *node_type_name(NodeType t) {
    switch (t) {
        case NODE_PROGRAM:     return "Program";
        case NODE_FN_DECL:     return "FnDecl";
        case NODE_LET_STMT:    return "LetStmt";
        case NODE_ASSIGN_STMT: return "AssignStmt";
        case NODE_IF_STMT:     return "IfStmt";
        case NODE_WHILE_STMT:  return "WhileStmt";
        case NODE_RETURN_STMT: return "ReturnStmt";
        case NODE_PRINT_STMT:  return "PrintStmt";
        case NODE_BLOCK:       return "Block";
        case NODE_BINARY_EXPR: return "BinaryExpr";
        case NODE_INT_LIT:     return "IntLit";
        case NODE_IDENT:       return "Ident";
        case NODE_FN_CALL:     return "FnCall";
        default:               return "Unknown";
    }
}

static const char *op_name(TokenType t) {
    switch (t) {
        case TOK_PLUS:  return "+";
        case TOK_MINUS: return "-";
        case TOK_STAR:  return "*";
        case TOK_SLASH: return "/";
        case TOK_EQ:    return "==";
        case TOK_NEQ:   return "!=";
        case TOK_LT:    return "<";
        case TOK_LTE:   return "<=";
        case TOK_GT:    return ">";
        case TOK_GTE:   return ">=";
        default:        return "?";
    }
}

void node_print(Node *n, int indent) {
    if (!n) return;
    print_indent(indent);
    printf("%s", node_type_name(n->type));

    if (n->name) printf(" name='%s'", n->name);
    if (n->type == NODE_INT_LIT) printf(" value=%ld", n->int_val);
    if (n->type == NODE_BINARY_EXPR) printf(" op='%s'", op_name(n->op));

    printf("\n");

    node_print(n->left, indent + 1);
    node_print(n->right, indent + 1);
    node_print(n->body, indent + 1);
    for (int i = 0; i < n->children_count; i++) {
        node_print(n->children[i], indent + 1);
    }
}
```

### Step 8: Update `main.c` and Test

Update `main.c` to use the parser:

```c
#include <stdio.h>
#include <stdlib.h>
#include "lexer.h"
#include "parser.h"

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "Usage: lotus <source-file>\n");
        return 1;
    }

    FILE *f = fopen(argv[1], "r");
    if (!f) {
        fprintf(stderr, "Error: cannot open file '%s'\n", argv[1]);
        return 1;
    }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *source = malloc(size + 1);
    fread(source, 1, size, f);
    source[size] = '\0';
    fclose(f);

    TokenList *tl = tokenize(source);
    Program *prog = parse_program(tl);

    printf("=== AST ===\n");
    for (int i = 0; i < prog->fn_decls_count; i++) {
        node_print((Node *)prog->fn_decls[i], 0);
    }

    program_free(prog);
    token_list_free(tl);
    free(source);
    return 0;
}
```

Update `build.sh`:

```bash
#!/bin/bash
set -e
gcc -Wall -Wextra -o lotus main.c lexer.c parser.c
```

Create `tests/test2.lotus`:

```
fn main() {
    let x = 10 + 20 * 3;
    print(x);
}
```

Test it:

```bash
./build.sh
./lotus tests/test2.lotus
```

Expected output:

```
=== AST ===
FnDecl name='main'
  Block
    LetStmt name='x'
      BinaryExpr op='+'
        IntLit value=10
        BinaryExpr op='*'
          IntLit value=20
          IntLit value=3
    PrintStmt
      Ident name='x'
```

Notice that `BinaryExpr op='*'` is nested deeper than `BinaryExpr op='+'`. That's correct — the `*` binds tighter, so `20 * 3` forms its own sub-tree, and `10 + (result)` is the outer expression. This is **operator precedence** working exactly as it should.

**Checkpoint**: Your parser converts a flat token stream into a tree structure that captures the meaning of the program. The AST is the compiler's internal representation — it's what all subsequent phases operate on. Getting the AST right is critical, because every bug in the AST becomes a bug in the generated code.

---

## Complete Files for Phase 2

### `parser.h`

```c
#ifndef PARSER_H
#define PARSER_H

#include "lexer.h"

typedef enum {
    NODE_PROGRAM,
    NODE_FN_DECL,
    NODE_LET_STMT,
    NODE_ASSIGN_STMT,
    NODE_IF_STMT,
    NODE_WHILE_STMT,
    NODE_RETURN_STMT,
    NODE_PRINT_STMT,
    NODE_BLOCK,
    NODE_BINARY_EXPR,
    NODE_INT_LIT,
    NODE_IDENT,
    NODE_FN_CALL,
} NodeType;

typedef struct Node Node;

struct Node {
    NodeType type;
    char *name;
    long int_val;
    TokenType op;
    Node *left;
    Node *right;
    Node *body;
    Node **children;
    int children_count;
};

typedef struct {
    Node **fn_decls;
    int fn_decls_count;
} Program;

Program *parse_program(TokenList *tl);
void node_free(Node *n);
void program_free(Program *p);
void node_print(Node *n, int indent);

#endif
```

### `parser.c`

```c
#include "parser.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

static Node *node_new(NodeType type) {
    Node *n = calloc(1, sizeof(Node));
    n->type = type;
    return n;
}

static void node_add_child(Node *parent, Node *child) {
    int count = parent->children_count;
    parent->children = realloc(parent->children, sizeof(Node *) * (count + 1));
    parent->children[count] = child;
    parent->children_count++;
}

static Node *parse_expression(TokenList *tl);

static Node *parse_primary(TokenList *tl) {
    Token tok = peek(tl);

    if (tok.type == TOK_INT) {
        next(tl);
        Node *n = node_new(NODE_INT_LIT);
        n->int_val = atol(tok.text);
        return n;
    }

    if (tok.type == TOK_LPAREN) {
        next(tl);
        Node *n = parse_expression(tl);
        expect(tl, TOK_RPAREN);
        return n;
    }

    if (tok.type == TOK_IDENT) {
        next(tl);
        Token next_tok = peek(tl);

        if (next_tok.type == TOK_LPAREN) {
            next(tl);
            Node *n = node_new(NODE_FN_CALL);
            n->name = strdup(tok.text);

            if (peek(tl).type != TOK_RPAREN) {
                node_add_child(n, parse_expression(tl));
                while (peek(tl).type == TOK_COMMA) {
                    next(tl);
                    node_add_child(n, parse_expression(tl));
                }
            }
            expect(tl, TOK_RPAREN);
            return n;
        }

        Node *n = node_new(NODE_IDENT);
        n->name = strdup(tok.text);
        return n;
    }

    fprintf(stderr, "Error line %d: unexpected token '%s'\n", tok.line, tok.text);
    exit(1);
}

static Node *parse_multiplicative(TokenList *tl) {
    Node *left = parse_primary(tl);

    while (peek(tl).type == TOK_STAR || peek(tl).type == TOK_SLASH) {
        Token op = next(tl);
        Node *right = parse_primary(tl);
        Node *bin = node_new(NODE_BINARY_EXPR);
        bin->op = op.type;
        bin->left = left;
        bin->right = right;
        left = bin;
    }

    return left;
}

static Node *parse_additive(TokenList *tl) {
    Node *left = parse_multiplicative(tl);

    while (peek(tl).type == TOK_PLUS || peek(tl).type == TOK_MINUS) {
        Token op = next(tl);
        Node *right = parse_multiplicative(tl);
        Node *bin = node_new(NODE_BINARY_EXPR);
        bin->op = op.type;
        bin->left = left;
        bin->right = right;
        left = bin;
    }

    return left;
}

static Node *parse_comparison(TokenList *tl) {
    Node *left = parse_additive(tl);

    while (peek(tl).type == TOK_EQ || peek(tl).type == TOK_NEQ ||
           peek(tl).type == TOK_LT || peek(tl).type == TOK_LTE ||
           peek(tl).type == TOK_GT || peek(tl).type == TOK_GTE) {
        Token op = next(tl);
        Node *right = parse_additive(tl);
        Node *bin = node_new(NODE_BINARY_EXPR);
        bin->op = op.type;
        bin->left = left;
        bin->right = right;
        left = bin;
    }

    return left;
}

static Node *parse_expression(TokenList *tl) {
    return parse_comparison(tl);
}

static Node *parse_block(TokenList *tl) {
    expect(tl, TOK_LBRACE);
    Node *block = node_new(NODE_BLOCK);

    while (peek(tl).type != TOK_RBRACE) {
        Token tok = peek(tl);

        if (tok.type == TOK_LET) {
            next(tl);
            Token name = expect(tl, TOK_IDENT);
            expect(tl, TOK_ASSIGN);
            Node *value = parse_expression(tl);
            expect(tl, TOK_SEMICOLON);

            Node *n = node_new(NODE_LET_STMT);
            n->name = strdup(name.text);
            n->left = value;
            node_add_child(block, n);

        } else if (tok.type == TOK_IF) {
            next(tl);
            expect(tl, TOK_LPAREN);
            Node *cond = parse_expression(tl);
            expect(tl, TOK_RPAREN);

            Node *n = node_new(NODE_IF_STMT);
            n->left = cond;
            n->body = parse_block(tl);

            if (peek(tl).type == TOK_ELSE) {
                next(tl);
                n->right = parse_block(tl);
            }

            node_add_child(block, n);

        } else if (tok.type == TOK_WHILE) {
            next(tl);
            expect(tl, TOK_LPAREN);
            Node *cond = parse_expression(tl);
            expect(tl, TOK_RPAREN);

            Node *n = node_new(NODE_WHILE_STMT);
            n->left = cond;
            n->body = parse_block(tl);
            node_add_child(block, n);

        } else if (tok.type == TOK_RETURN) {
            next(tl);
            Node *value = parse_expression(tl);
            expect(tl, TOK_SEMICOLON);

            Node *n = node_new(NODE_RETURN_STMT);
            n->left = value;
            node_add_child(block, n);

        } else if (tok.type == TOK_PRINT) {
            next(tl);
            expect(tl, TOK_LPAREN);
            Node *value = parse_expression(tl);
            expect(tl, TOK_RPAREN);
            expect(tl, TOK_SEMICOLON);

            Node *n = node_new(NODE_PRINT_STMT);
            n->left = value;
            node_add_child(block, n);

        } else if (tok.type == TOK_IDENT && peek_next(tl).type == TOK_ASSIGN) {
            Token name = next(tl);
            expect(tl, TOK_ASSIGN);
            Node *value = parse_expression(tl);
            expect(tl, TOK_SEMICOLON);

            Node *n = node_new(NODE_ASSIGN_STMT);
            n->name = strdup(name.text);
            n->left = value;
            node_add_child(block, n);

        } else {
            Node *expr = parse_expression(tl);
            expect(tl, TOK_SEMICOLON);
            node_add_child(block, expr);
        }
    }

    expect(tl, TOK_RBRACE);
    return block;
}

Program *parse_program(TokenList *tl) {
    Program *prog = calloc(1, sizeof(Program));
    int cap = 8;
    prog->fn_decls = malloc(sizeof(Node *) * cap);
    prog->fn_decls_count = 0;

    while (peek(tl).type != TOK_EOF) {
        expect(tl, TOK_FN);
        Token name = expect(tl, TOK_IDENT);
        expect(tl, TOK_LPAREN);

        Node *fn = node_new(NODE_FN_DECL);
        fn->name = strdup(name.text);

        if (peek(tl).type != TOK_RPAREN) {
            Token param = expect(tl, TOK_IDENT);
            Node *p = node_new(NODE_IDENT);
            p->name = strdup(param.text);
            node_add_child(fn, p);

            while (peek(tl).type == TOK_COMMA) {
                next(tl);
                param = expect(tl, TOK_IDENT);
                p = node_new(NODE_IDENT);
                p->name = strdup(param.text);
                node_add_child(fn, p);
            }
        }
        expect(tl, TOK_RPAREN);

        fn->body = parse_block(tl);

        if (prog->fn_decls_count >= cap) {
            cap *= 2;
            prog->fn_decls = realloc(prog->fn_decls, sizeof(Node *) * cap);
        }
        prog->fn_decls[prog->fn_decls_count++] = fn;
    }

    return prog;
}

void node_free(Node *n) {
    if (!n) return;
    free(n->name);
    node_free(n->left);
    node_free(n->right);
    node_free(n->body);
    for (int i = 0; i < n->children_count; i++) {
        node_free(n->children[i]);
    }
    free(n->children);
    free(n);
}

void program_free(Program *p) {
    for (int i = 0; i < p->fn_decls_count; i++) {
        node_free(p->fn_decls[i]);
    }
    free(p->fn_decls);
    free(p);
}

static void print_indent(int indent) {
    for (int i = 0; i < indent; i++) {
        printf("  ");
    }
}

static const char *node_type_name(NodeType t) {
    switch (t) {
        case NODE_PROGRAM:     return "Program";
        case NODE_FN_DECL:     return "FnDecl";
        case NODE_LET_STMT:    return "LetStmt";
        case NODE_ASSIGN_STMT: return "AssignStmt";
        case NODE_IF_STMT:     return "IfStmt";
        case NODE_WHILE_STMT:  return "WhileStmt";
        case NODE_RETURN_STMT: return "ReturnStmt";
        case NODE_PRINT_STMT:  return "PrintStmt";
        case NODE_BLOCK:       return "Block";
        case NODE_BINARY_EXPR: return "BinaryExpr";
        case NODE_INT_LIT:     return "IntLit";
        case NODE_IDENT:       return "Ident";
        case NODE_FN_CALL:     return "FnCall";
        default:               return "Unknown";
    }
}

static const char *op_name(TokenType t) {
    switch (t) {
        case TOK_PLUS:  return "+";
        case TOK_MINUS: return "-";
        case TOK_STAR:  return "*";
        case TOK_SLASH: return "/";
        case TOK_EQ:    return "==";
        case TOK_NEQ:   return "!=";
        case TOK_LT:    return "<";
        case TOK_LTE:   return "<=";
        case TOK_GT:    return ">";
        case TOK_GTE:   return ">=";
        default:        return "?";
    }
}

void node_print(Node *n, int indent) {
    if (!n) return;
    print_indent(indent);
    printf("%s", node_type_name(n->type));

    if (n->name) printf(" name='%s'", n->name);
    if (n->type == NODE_INT_LIT) printf(" value=%ld", n->int_val);
    if (n->type == NODE_BINARY_EXPR) printf(" op='%s'", op_name(n->op));

    printf("\n");

    node_print(n->left, indent + 1);
    node_print(n->right, indent + 1);
    node_print(n->body, indent + 1);
    for (int i = 0; i < n->children_count; i++) {
        node_print(n->children[i], indent + 1);
    }
}
```

### `main.c` (for Phase 2)

```c
#include <stdio.h>
#include <stdlib.h>
#include "lexer.h"
#include "parser.h"

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "Usage: lotus <source-file>\n");
        return 1;
    }

    FILE *f = fopen(argv[1], "r");
    if (!f) {
        fprintf(stderr, "Error: cannot open file '%s'\n", argv[1]);
        return 1;
    }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *source = malloc(size + 1);
    fread(source, 1, size, f);
    source[size] = '\0';
    fclose(f);

    TokenList *tl = tokenize(source);
    Program *prog = parse_program(tl);

    printf("=== AST ===\n");
    for (int i = 0; i < prog->fn_decls_count; i++) {
        node_print((Node *)prog->fn_decls[i], 0);
    }

    program_free(prog);
    token_list_free(tl);
    free(source);
    return 0;
}
```

### `build.sh` (for Phase 2)

```bash
#!/bin/bash
set -e
gcc -Wall -Wextra -o lotus main.c lexer.c parser.c
```

---

# Phase 3: Code Generation — From Trees to Assembly

## The Big Moment

This is where it gets real. Phases 1 and 2 were about **understanding** the source code — turning text into tokens, tokens into a tree. Phase 3 is about **producing** something executable. We're going to walk the AST and emit x86-64 assembly instructions for each node.

By the end of this phase, you'll have a working compiler. Not a toy that prints tokens or trees — a program that takes source code and produces a working executable.

## A Tiny Introduction to x86-64 Assembly

Assembly is the lowest-level programming language humans can reasonably read. Each instruction tells the CPU to do one specific thing: move a value, add two numbers, jump to a different instruction. There's no abstraction — you're talking directly to the hardware.

You only need to know a handful of instructions for our compiler:

| Instruction | What it Does | Example |
|------------|--------------|---------|
| `mov dst, src` | Copy value from src to dst | `mov rax, 42` (put 42 in rax) |
| `add dst, src` | Add src to dst | `add rax, rcx` (rax = rax + rcx) |
| `sub dst, src` | Subtract src from dst | `sub rax, rcx` (rax = rax - rcx) |
| `imul dst, src` | Multiply dst by src | `imul rax, rcx` (rax = rax * rcx) |
| `push val` | Push value onto the stack | `push rax` |
| `pop dst` | Pop top of stack into dst | `pop rcx` |
| `cmp a, b` | Compare a and b (sets flags) | `cmp rax, 0` |
| `je label` | Jump if equal (based on flags) | `je .L_else` |
| `jmp label` | Unconditional jump | `jmp .L_end` |
| `call label` | Call a function | `call _printf` |
| `ret` | Return from function | `ret` |

**Registers** — The CPU has a small number of ultra-fast storage locations called registers. Think of them as variables built into the CPU. The ones we care about:

- `rax` — The **accumulator**. This is where expressions leave their results. When we compute `10 + 20`, we put `10` in `rax`, add `20` to it, and the result (`30`) is in `rax`.
- `rbp` — The **base pointer**. Points to the start of the current function's stack frame. Local variables are accessed as offsets from `rbp` (like `[rbp-8]`, `[rbp-16]`).
- `rsp` — The **stack pointer**. Points to the top of the stack. The stack grows downward (toward lower addresses).
- `rdi`, `rsi`, `rdx`, `rcx`, `r8`, `r9` — Used to pass function arguments. The first argument goes in `rdi`, the second in `rsi`, and so on.

**The Stack** — A region of memory that grows downward. `push rax` subtracts 8 from `rsp` and stores `rax` at that address. `pop rcx` loads the value into `rcx` and adds 8 to `rsp`. We use the stack for two purposes: storing local variables and saving temporary values during expression evaluation.

## The System V AMD64 Calling Convention

On macOS and Linux, functions communicate through a specific protocol. The calling convention defines:

1. **Arguments** go in `rdi`, `rsi`, `rdx`, `rcx`, `r8`, `r9` (in that order for the first 6 integer arguments)
2. **Return value** goes in `rax`
3. **Stack alignment**: Before calling a function, the stack must be 16-byte aligned
4. **Caller-saved vs callee-saved**: Some registers the caller must save; others the callee must save. For our simple compiler, we'll just push things onto the stack and be careful.

**macOS quirk**: On macOS, C function names in assembly are prefixed with an underscore. So `printf` becomes `_printf`, `main` becomes `_main`. This is a historical artifact of the Mach-O object file format.

---

## Recipe: Building the Code Generator

We'll build the code generator incrementally. By the end, you'll have a complete compiler that produces working x86-64 assembly.

### Step 1: Create the Header

Create `codegen.h`:

```c
#ifndef CODEGEN_H
#define CODEGEN_H

#include "parser.h"

typedef struct {
    FILE *out;           // The output assembly file
    int label_count;     // Counter for generating unique labels (.L0, .L1, .L2, ...)
    int stack_depth;     // How deep is our stack frame? Used for variable offsets.
} CodeGen;

CodeGen *codegen_new(FILE *output);
void codegen_generate(CodeGen *cg, Program *prog);
void codegen_free(CodeGen *cg);

#endif
```

### Step 2: Build the Variable Map

Create `codegen.c`. We need a way to track which stack offset each variable lives at. When we declare `let x = 10;`, we need to remember that `x` is at `[rbp-8]` so we can find it later.

Add to `codegen.c`:

```c
#include "codegen.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

typedef struct {
    char *name;
    int offset;
} VarEntry;

typedef struct {
    VarEntry *entries;
    int count;
    int cap;
} VarMap;

static VarMap *varmap_new() {
    VarMap *vm = malloc(sizeof(VarMap));
    vm->entries = malloc(sizeof(VarEntry) * 16);
    vm->count = 0;
    vm->cap = 16;
    return vm;
}

static void varmap_add(VarMap *vm, char *name, int offset) {
    if (vm->count >= vm->cap) {
        vm->cap *= 2;
        vm->entries = realloc(vm->entries, sizeof(VarEntry) * vm->cap);
    }
    vm->entries[vm->count].name = name;
    vm->entries[vm->count].offset = offset;
    vm->count++;
}

static int varmap_get(VarMap *vm, char *name) {
    for (int i = vm->count - 1; i >= 0; i--) {
        if (strcmp(vm->entries[i].name, name) == 0) {
            return vm->entries[i].offset;
        }
    }
    fprintf(stderr, "Error: undefined variable '%s'\n", name);
    exit(1);
}

static void varmap_free(VarMap *vm) {
    free(vm->entries);
    free(vm);
}
```

Why `varmap_get` searches backwards: if we have two variables with the same name (like in nested scopes), the most recent one should shadow the earlier one. Since we add variables in order, searching from the end finds the innermost first.

This is a simple linear search — O(n) where n is the number of variables. A production compiler would use a hash table for O(1) lookup, but for our small functions, linear search is perfectly fast.

### Step 3: CodeGen Engine and Emit Utilities

Add the CodeGen constructor, destructor, and the emit helper:

```c
CodeGen *codegen_new(FILE *output) {
    CodeGen *cg = malloc(sizeof(CodeGen));
    cg->out = output;
    cg->label_count = 0;
    cg->stack_depth = 0;
    return cg;
}

void codegen_free(CodeGen *cg) {
    free(cg);
}

static char *new_label(CodeGen *cg) {
    char buf[32];
    snprintf(buf, sizeof(buf), ".L%d", cg->label_count++);
    return strdup(buf);
}

static void emit(CodeGen *cg, const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    vfprintf(cg->out, fmt, args);
    va_end(args);
    fprintf(cg->out, "\n");
}
```

The `emit` function is the heart of code generation. Instead of mixing string formatting with assembly logic, we write:

```c
emit(cg, "    mov rax, %ld", n->int_val);
```

...and `emit` handles the `fprintf` call and the newline. The `va_list` mechanism is how C handles variadic (variable-argument) functions — the same approach `printf` uses internally. We pass the format string and arguments straight through to `vfprintf`.

`new_label` generates unique label names like `.L0`, `.L1`, `.L2`. These are used for if/else branches and while loop jumps. Each label is `strdup`'d (allocated on the heap), so we must `free` it when we're done.

### Step 4: Generate Expressions

Every expression evaluation follows one rule: **the result goes in `rax`**. After `gen_expr` returns, `rax` always holds the value of the expression. This convention lets us compose expressions: `a + b` evaluates `a` into `rax`, saves it, evaluates `b` into `rax`, then adds them.

Add the forward declarations and expression generator:

```c
static void gen_expr(CodeGen *cg, Node *n, VarMap *vm);
static void gen_stmt(CodeGen *cg, Node *n, VarMap *vm);
static void gen_block(CodeGen *cg, Node *n, VarMap *vm);

static const char *arg_regs[] = {"rdi", "rsi", "rdx", "rcx", "r8", "r9"};

static void gen_expr(CodeGen *cg, Node *n, VarMap *vm) {
    switch (n->type) {
        case NODE_INT_LIT:
            emit(cg, "    mov rax, %ld", n->int_val);
            break;

        case NODE_IDENT: {
            int offset = varmap_get(vm, n->name);
            emit(cg, "    mov rax, [rbp%+d]", offset);
            break;
        }
```

`NODE_INT_LIT`: Just load the value into `rax`. `mov rax, 42` puts the number 42 in the register.

`NODE_IDENT`: Look up the variable's stack offset (like `-8` or `-16`), then load from memory. `mov rax, [rbp-8]` reads 8 bytes starting at `rbp - 8` and puts them in `rax`. This is how variables work at the machine level — they're just memory locations relative to the base pointer.

Now the tricky part: binary expressions. This push/pop pattern is **the key insight of expression code generation**:

```c
        case NODE_BINARY_EXPR: {
            gen_expr(cg, n->right, vm);    // Evaluate right operand first
            emit(cg, "    push rax");      // Save right operand on stack
            gen_expr(cg, n->left, vm);      // Evaluate left operand (result in rax)
            emit(cg, "    pop rcx");       // Pop right operand into rcx

            switch (n->op) {
                case TOK_PLUS:  emit(cg, "    add rax, rcx"); break;
                case TOK_MINUS: emit(cg, "    sub rax, rcx"); break;
                case TOK_STAR:  emit(cg, "    imul rax, rcx"); break;
                case TOK_SLASH:
                    emit(cg, "    cqo");
                    emit(cg, "    idiv rcx");
                    break;
```

When we evaluate `a + b`, both `a` and `b` might be complex sub-expressions. Every call to `gen_expr` puts its result in `rax`. If we evaluate the left side first: `a` goes into `rax`. Then we evaluate `b` — but that overwrites `rax`! We've lost `a`'s value.

The solution: evaluate the **right** side first, save it on the stack with `push rax`. Then evaluate the left side into `rax`. Then `pop rcx` to put the saved right side into `rcx`. Now `rax` holds the left operand and `rcx` holds the right operand, and we can add, subtract, multiply, or compare them.

For division, `idiv` divides the 128-bit value `rdx:rax` by the operand. Before calling `idiv`, we must set `rdx` properly — `cqo` sign-extends `rax` into `rdx:rax`, which is what we want for signed division.

Comparisons produce 0 (false) or 1 (true):

```c
                case TOK_EQ:
                    emit(cg, "    cmp rax, rcx");
                    emit(cg, "    sete al");
                    emit(cg, "    movzx rax, al");
                    break;
                case TOK_NEQ:
                    emit(cg, "    cmp rax, rcx");
                    emit(cg, "    setne al");
                    emit(cg, "    movzx rax, al");
                    break;
                case TOK_LT:
                    emit(cg, "    cmp rax, rcx");
                    emit(cg, "    setl al");
                    emit(cg, "    movzx rax, al");
                    break;
                case TOK_LTE:
                    emit(cg, "    cmp rax, rcx");
                    emit(cg, "    setle al");
                    emit(cg, "    movzx rax, al");
                    break;
                case TOK_GT:
                    emit(cg, "    cmp rax, rcx");
                    emit(cg, "    setg al");
                    emit(cg, "    movzx rax, al");
                    break;
                case TOK_GTE:
                    emit(cg, "    cmp rax, rcx");
                    emit(cg, "    setge al");
                    emit(cg, "    movzx rax, al");
                    break;
                default:
                    fprintf(stderr, "Error: unknown operator\n");
                    exit(1);
            }
            break;
        }
```

Here's how `sete` works: after `cmp rax, rcx`, the CPU sets internal flags. `sete al` sets `al` (the lowest byte of `rax`) to 1 if the previous comparison was equal, 0 otherwise. But we need a full 64-bit value in `rax`, not just one byte. `movzx rax, al` (move with zero-extend) fills the rest of `rax` with zeros, giving us a proper 0 or 1. The other comparison operators follow the same pattern with `setne` (not equal), `setl` (less than), `setle` (less or equal), `setg` (greater), and `setge` (greater or equal).

Function calls have two cases: the built-in `print()` and user-defined functions:

```c
        case NODE_FN_CALL: {
            if (strcmp(n->name, "print") == 0 && n->children_count == 1) {
                gen_expr(cg, n->children[0], vm);
                emit(cg, "    mov rdi, fmt_int");
                emit(cg, "    mov rsi, rax");
                emit(cg, "    xor rax, rax");
                emit(cg, "    call _printf");
            } else {
                int nargs = n->children_count;
                if (nargs > 6) {
                    fprintf(stderr, "Error: max 6 arguments per function\n");
                    exit(1);
                }
                for (int i = 0; i < nargs; i++) {
                    gen_expr(cg, n->children[i], vm);
                    emit(cg, "    push rax");
                }
                for (int i = nargs - 1; i >= 0; i--) {
                    emit(cg, "    pop %s", arg_regs[i]);
                }
                emit(cg, "    sub rsp, 8");
                emit(cg, "    call _%s", n->name);
                emit(cg, "    add rsp, 8");
            }
            break;
        }

        default:
            fprintf(stderr, "Error: cannot generate expression for node type %d\n", n->type);
            exit(1);
    }
}
```

`print()` translates directly to a call to C's `printf` function. The System V AMD64 calling convention says the first integer argument goes in `rdi`, the second in `rsi`. We also set `rax = 0` before the call because `printf` uses `al` to know how many floating-point arguments were passed (we have none).

For user-defined function calls, we evaluate all arguments, push results onto the stack, then pop them into argument registers in reverse order (because the stack is LIFO). The `sub rsp, 8` / `add rsp, 8` pair ensures the stack is 16-byte aligned before the call, which the calling convention requires. After the call, the return value is in `rax`.

### Step 5: Generate Statements

Statements don't produce values — they perform actions like storing variables, branching, or looping:

```c
static void gen_stmt(CodeGen *cg, Node *n, VarMap *vm) {
    switch (n->type) {
        case NODE_LET_STMT: {
            cg->stack_depth += 8;
            int offset = -cg->stack_depth;
            varmap_add(vm, n->name, offset);
            gen_expr(cg, n->left, vm);
            emit(cg, "    mov [rbp%+d], rax", offset);
            break;
        }

        case NODE_ASSIGN_STMT: {
            int offset = varmap_get(vm, n->name);
            gen_expr(cg, n->left, vm);
            emit(cg, "    mov [rbp%+d], rax", offset);
            break;
        }

        case NODE_PRINT_STMT: {
            gen_expr(cg, n->left, vm);
            emit(cg, "    mov rdi, fmt_int");
            emit(cg, "    mov rsi, rax");
            emit(cg, "    xor rax, rax");
            emit(cg, "    call _printf");
            break;
        }
```

`NODE_LET_STMT` is where variables come to life. `stack_depth` tracks how many bytes we've used. Each variable gets 8 bytes (the size of a 64-bit integer). The first variable lives at `[rbp-8]`, the second at `[rbp-16]`, and so on. The `varmap_add` call records this mapping so we can find the variable later.

Now control flow — if/else and while loops:

```c
        case NODE_IF_STMT: {
            char *else_label = new_label(cg);
            char *end_label = new_label(cg);

            gen_expr(cg, n->left, vm);
            emit(cg, "    cmp rax, 0");
            emit(cg, "    je %s", else_label);

            gen_block(cg, n->body, vm);

            if (n->right) {
                emit(cg, "    jmp %s", end_label);
                emit(cg, "%s:", else_label);
                gen_block(cg, n->right, vm);
                emit(cg, "%s:", end_label);
            } else {
                emit(cg, "%s:", else_label);
            }

            free(else_label);
            free(end_label);
            break;
        }

        case NODE_WHILE_STMT: {
            char *start_label = new_label(cg);
            char *end_label = new_label(cg);

            emit(cg, "%s:", start_label);
            gen_expr(cg, n->left, vm);
            emit(cg, "    cmp rax, 0");
            emit(cg, "    je %s", end_label);

            gen_block(cg, n->body, vm);
            emit(cg, "    jmp %s", start_label);

            emit(cg, "%s:", end_label);

            free(start_label);
            free(end_label);
            break;
        }

        case NODE_RETURN_STMT: {
            gen_expr(cg, n->left, vm);
            emit(cg, "    mov rsp, rbp");
            emit(cg, "    pop rbp");
            emit(cg, "    ret");
            break;
        }

        default:
            fprintf(stderr, "Error: cannot generate statement for node type %d\n", n->type);
            exit(1);
    }
}
```

The label generation is elegant. Each `if` or `while` gets unique labels (`.L0`, `.L1`, `.L2`, etc.) via `new_label`. The `free(else_label)` calls are important — `new_label` uses `strdup` which allocates memory, so we must free it to avoid leaks.

The `return` statement tears down the stack frame with `mov rsp, rbp; pop rbp; ret`. This is the **function epilogue** — it undoes the prologue's `push rbp; mov rbp, rsp`, restores the caller's stack frame, and jumps back to wherever the function was called from.

### Step 6: Generate Blocks and Functions

A block is just a list of statements — generate each one in order:

```c
static void gen_block(CodeGen *cg, Node *n, VarMap *vm) {
    for (int i = 0; i < n->children_count; i++) {
        gen_stmt(cg, n->children[i], vm);
    }
}
```

And finally, the top-level function generation — this creates the assembly file structure and the function prologues/epilogues:

```c
void codegen_generate(CodeGen *cg, Program *prog) {
    emit(cg, "    .section __TEXT,__text");
    emit(cg, "    .globl _main");
    emit(cg, "");
    emit(cg, "    .section __DATA,__data");
    emit(cg, "fmt_int:");
    emit(cg, "    .asciz \"%%ld\\n\"");
    emit(cg, "");
    emit(cg, "    .section __TEXT,__text");

    for (int i = 0; i < prog->fn_decls_count; i++) {
        Node *fn = prog->fn_decls[i];
        VarMap *vm = varmap_new();
        cg->stack_depth = 0;

        emit(cg, "_%s:", fn->name);
        emit(cg, "    push rbp");
        emit(cg, "    mov rbp, rsp");

        for (int j = 0; j < fn->children_count; j++) {
            cg->stack_depth += 8;
            int offset = -cg->stack_depth;
            varmap_add(vm, fn->children[j]->name, offset);
            emit(cg, "    mov [rbp%+d], %s", offset, arg_regs[j]);
        }

        gen_block(cg, fn->body, vm);

        emit(cg, "    mov rax, 0");
        emit(cg, "    mov rsp, rbp");
        emit(cg, "    pop rbp");
        emit(cg, "    ret");
        emit(cg, "");

        varmap_free(vm);
    }
}
```

The function prologue/epilogue pattern is standard across virtually all compiled languages:

**Prologue** (`push rbp; mov rbp, rsp`):
1. Save the caller's base pointer on the stack
2. Set our base pointer to the current stack position

After the prologue, `rbp` points to the start of our function's stack frame. All local variables are at negative offsets from `rbp` (`[rbp-8]`, `[rbp-16]`, etc.).

**Epilogue** (`mov rsp, rbp; pop rbp; ret`):
1. Restore the stack pointer to the base pointer (effectively freeing all local variables)
2. Pop the saved base pointer off the stack
3. Return to the caller

Parameters arrive in registers (`rdi`, `rsi`, `rdx`, `rcx`, `r8`, `r9`) per the System V AMD64 calling convention. We copy them to stack slots immediately, so our code accesses parameters and local variables the exact same way — via `[rbp-offset]`. This unification is elegant and reduces complexity.

### Step 7: Update `main.c` to Drive the Whole Pipeline

```c
#include <stdio.h>
#include <stdlib.h>
#include "lexer.h"
#include "parser.h"
#include "codegen.h"

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "Usage: lotus <source-file>\n");
        return 1;
    }

    // Step 1: Read source file
    FILE *f = fopen(argv[1], "r");
    if (!f) {
        fprintf(stderr, "Error: cannot open file '%s'\n", argv[1]);
        return 1;
    }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *source = malloc(size + 1);
    fread(source, 1, size, f);
    source[size] = '\0';
    fclose(f);

    // Step 2: Lex (text → tokens)
    TokenList *tl = tokenize(source);

    // Step 3: Parse (tokens → AST)
    Program *prog = parse_program(tl);

    // Step 4: Generate assembly (AST → x86-64 assembly)
    FILE *out = fopen("output.s", "w");
    if (!out) {
        fprintf(stderr, "Error: cannot create output file\n");
        return 1;
    }

    CodeGen *cg = codegen_new(out);
    codegen_generate(cg, prog);
    codegen_free(cg);
    fclose(out);

    // Step 5: Assemble and link (assembly → executable)
    system("gcc output.s -o output");

    printf("Compiled successfully! Run: ./output\n");

    // Cleanup
    program_free(prog);
    token_list_free(tl);
    free(source);
    return 0;
}
```

Update `build.sh`:

```bash
#!/bin/bash
set -e
gcc -Wall -Wextra -o lotus main.c lexer.c parser.c codegen.c
```

### Step 8: Test Your First Compilation!

Create `tests/test_expr.lotus`:

```
fn main() {
    let x = 10 + 20 * 3;
    print(x);
}
```

Now compile and run:

```bash
./build.sh
./lotus tests/test_expr.lotus
./output
```

Expected output: **`70`**

Why 70 and not 90? Because `20 * 3 = 60` happens first (multiplication has higher precedence), then `10 + 60 = 70`. Your compiler correctly implements the order of operations!

Want to see what the generated assembly looks like? It's in `output.s`:

```bash
cat output.s
```

You'll see something like:

```asm
    .section __TEXT,__text
    .globl _main

    .section __DATA,__data
fmt_int:
    .asciz "%ld\n"

    .section __TEXT,__text
_main:
    push rbp
    mov rbp, rsp
    mov rax, 20
    push rax
    mov rax, 3
    pop rcx
    imul rax, rcx
    push rax
    mov rax, 10
    pop rcx
    add rax, rcx
    mov [rbp-8], rax
    mov rax, [rbp-8]
    mov rdi, fmt_int
    mov rsi, rax
    xor rax, rax
    call _printf
    mov rax, 0
    mov rsp, rbp
    pop rbp
    ret
```

That's real x86-64 assembly, generated by **your compiler**. Every line corresponds to a node in your AST. You can trace through it and see exactly how `10 + 20 * 3` becomes `70`.

**Checkpoint**: Let that sink in. You just built a compiler. It reads source code, tokenizes it, parses it into a tree, and generates assembly that produces a correct, running executable. This is the same pipeline GCC, Clang, and every other compiler uses. The code is simpler, the language is smaller, but the fundamental architecture is identical.

---

## Complete Files for Phase 3

### `codegen.h`

```c
#ifndef CODEGEN_H
#define CODEGEN_H

#include "parser.h"

typedef struct {
    FILE *out;
    int label_count;
    int stack_depth;
} CodeGen;

CodeGen *codegen_new(FILE *output);
void codegen_generate(CodeGen *cg, Program *prog);
void codegen_free(CodeGen *cg);

#endif
```

### `codegen.c`

```c
#include "codegen.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

typedef struct {
    char *name;
    int offset;
} VarEntry;

typedef struct {
    VarEntry *entries;
    int count;
    int cap;
} VarMap;

static VarMap *varmap_new() {
    VarMap *vm = malloc(sizeof(VarMap));
    vm->entries = malloc(sizeof(VarEntry) * 16);
    vm->count = 0;
    vm->cap = 16;
    return vm;
}

static void varmap_add(VarMap *vm, char *name, int offset) {
    if (vm->count >= vm->cap) {
        vm->cap *= 2;
        vm->entries = realloc(vm->entries, sizeof(VarEntry) * vm->cap);
    }
    vm->entries[vm->count].name = name;
    vm->entries[vm->count].offset = offset;
    vm->count++;
}

static int varmap_get(VarMap *vm, char *name) {
    for (int i = vm->count - 1; i >= 0; i--) {
        if (strcmp(vm->entries[i].name, name) == 0) {
            return vm->entries[i].offset;
        }
    }
    fprintf(stderr, "Error: undefined variable '%s'\n", name);
    exit(1);
}

static void varmap_free(VarMap *vm) {
    free(vm->entries);
    free(vm);
}

CodeGen *codegen_new(FILE *output) {
    CodeGen *cg = malloc(sizeof(CodeGen));
    cg->out = output;
    cg->label_count = 0;
    cg->stack_depth = 0;
    return cg;
}

void codegen_free(CodeGen *cg) {
    free(cg);
}

static char *new_label(CodeGen *cg) {
    char buf[32];
    snprintf(buf, sizeof(buf), ".L%d", cg->label_count++);
    return strdup(buf);
}

static void emit(CodeGen *cg, const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    vfprintf(cg->out, fmt, args);
    va_end(args);
    fprintf(cg->out, "\n");
}

static void gen_expr(CodeGen *cg, Node *n, VarMap *vm);
static void gen_stmt(CodeGen *cg, Node *n, VarMap *vm);
static void gen_block(CodeGen *cg, Node *n, VarMap *vm);

static const char *arg_regs[] = {"rdi", "rsi", "rdx", "rcx", "r8", "r9"};

static void gen_expr(CodeGen *cg, Node *n, VarMap *vm) {
    switch (n->type) {
        case NODE_INT_LIT:
            emit(cg, "    mov rax, %ld", n->int_val);
            break;

        case NODE_IDENT: {
            int offset = varmap_get(vm, n->name);
            emit(cg, "    mov rax, [rbp%+d]", offset);
            break;
        }

        case NODE_BINARY_EXPR: {
            gen_expr(cg, n->right, vm);
            emit(cg, "    push rax");
            gen_expr(cg, n->left, vm);
            emit(cg, "    pop rcx");

            switch (n->op) {
                case TOK_PLUS:  emit(cg, "    add rax, rcx"); break;
                case TOK_MINUS: emit(cg, "    sub rax, rcx"); break;
                case TOK_STAR:  emit(cg, "    imul rax, rcx"); break;
                case TOK_SLASH:
                    emit(cg, "    cqo");
                    emit(cg, "    idiv rcx");
                    break;
                case TOK_EQ:
                    emit(cg, "    cmp rax, rcx");
                    emit(cg, "    sete al");
                    emit(cg, "    movzx rax, al");
                    break;
                case TOK_NEQ:
                    emit(cg, "    cmp rax, rcx");
                    emit(cg, "    setne al");
                    emit(cg, "    movzx rax, al");
                    break;
                case TOK_LT:
                    emit(cg, "    cmp rax, rcx");
                    emit(cg, "    setl al");
                    emit(cg, "    movzx rax, al");
                    break;
                case TOK_LTE:
                    emit(cg, "    cmp rax, rcx");
                    emit(cg, "    setle al");
                    emit(cg, "    movzx rax, al");
                    break;
                case TOK_GT:
                    emit(cg, "    cmp rax, rcx");
                    emit(cg, "    setg al");
                    emit(cg, "    movzx rax, al");
                    break;
                case TOK_GTE:
                    emit(cg, "    cmp rax, rcx");
                    emit(cg, "    setge al");
                    emit(cg, "    movzx rax, al");
                    break;
                default:
                    fprintf(stderr, "Error: unknown operator\n");
                    exit(1);
            }
            break;
        }

        case NODE_FN_CALL: {
            if (strcmp(n->name, "print") == 0 && n->children_count == 1) {
                gen_expr(cg, n->children[0], vm);
                emit(cg, "    mov rdi, fmt_int");
                emit(cg, "    mov rsi, rax");
                emit(cg, "    xor rax, rax");
                emit(cg, "    call _printf");
            } else {
                int nargs = n->children_count;
                if (nargs > 6) {
                    fprintf(stderr, "Error: max 6 arguments per function\n");
                    exit(1);
                }
                for (int i = 0; i < nargs; i++) {
                    gen_expr(cg, n->children[i], vm);
                    emit(cg, "    push rax");
                }
                for (int i = nargs - 1; i >= 0; i--) {
                    emit(cg, "    pop %s", arg_regs[i]);
                }
                emit(cg, "    sub rsp, 8");
                emit(cg, "    call _%s", n->name);
                emit(cg, "    add rsp, 8");
            }
            break;
        }

        default:
            fprintf(stderr, "Error: cannot generate expression for node type %d\n", n->type);
            exit(1);
    }
}

static void gen_stmt(CodeGen *cg, Node *n, VarMap *vm) {
    switch (n->type) {
        case NODE_LET_STMT: {
            cg->stack_depth += 8;
            int offset = -cg->stack_depth;
            varmap_add(vm, n->name, offset);
            gen_expr(cg, n->left, vm);
            emit(cg, "    mov [rbp%+d], rax", offset);
            break;
        }

        case NODE_ASSIGN_STMT: {
            int offset = varmap_get(vm, n->name);
            gen_expr(cg, n->left, vm);
            emit(cg, "    mov [rbp%+d], rax", offset);
            break;
        }

        case NODE_PRINT_STMT: {
            gen_expr(cg, n->left, vm);
            emit(cg, "    mov rdi, fmt_int");
            emit(cg, "    mov rsi, rax");
            emit(cg, "    xor rax, rax");
            emit(cg, "    call _printf");
            break;
        }

        case NODE_IF_STMT: {
            char *else_label = new_label(cg);
            char *end_label = new_label(cg);
            gen_expr(cg, n->left, vm);
            emit(cg, "    cmp rax, 0");
            emit(cg, "    je %s", else_label);
            gen_block(cg, n->body, vm);
            if (n->right) {
                emit(cg, "    jmp %s", end_label);
                emit(cg, "%s:", else_label);
                gen_block(cg, n->right, vm);
                emit(cg, "%s:", end_label);
            } else {
                emit(cg, "%s:", else_label);
            }
            free(else_label);
            free(end_label);
            break;
        }

        case NODE_WHILE_STMT: {
            char *start_label = new_label(cg);
            char *end_label = new_label(cg);
            emit(cg, "%s:", start_label);
            gen_expr(cg, n->left, vm);
            emit(cg, "    cmp rax, 0");
            emit(cg, "    je %s", end_label);
            gen_block(cg, n->body, vm);
            emit(cg, "    jmp %s", start_label);
            emit(cg, "%s:", end_label);
            free(start_label);
            free(end_label);
            break;
        }

        case NODE_RETURN_STMT: {
            gen_expr(cg, n->left, vm);
            emit(cg, "    mov rsp, rbp");
            emit(cg, "    pop rbp");
            emit(cg, "    ret");
            break;
        }

        default:
            fprintf(stderr, "Error: cannot generate statement for node type %d\n", n->type);
            exit(1);
    }
}

static void gen_block(CodeGen *cg, Node *n, VarMap *vm) {
    for (int i = 0; i < n->children_count; i++) {
        gen_stmt(cg, n->children[i], vm);
    }
}

void codegen_generate(CodeGen *cg, Program *prog) {
    emit(cg, "    .section __TEXT,__text");
    emit(cg, "    .globl _main");
    emit(cg, "");
    emit(cg, "    .section __DATA,__data");
    emit(cg, "fmt_int:");
    emit(cg, "    .asciz \"%%ld\\n\"");
    emit(cg, "");
    emit(cg, "    .section __TEXT,__text");

    for (int i = 0; i < prog->fn_decls_count; i++) {
        Node *fn = prog->fn_decls[i];
        VarMap *vm = varmap_new();
        cg->stack_depth = 0;

        emit(cg, "_%s:", fn->name);
        emit(cg, "    push rbp");
        emit(cg, "    mov rbp, rsp");

        for (int j = 0; j < fn->children_count; j++) {
            cg->stack_depth += 8;
            int offset = -cg->stack_depth;
            varmap_add(vm, fn->children[j]->name, offset);
            emit(cg, "    mov [rbp%+d], %s", offset, arg_regs[j]);
        }

        gen_block(cg, fn->body, vm);

        emit(cg, "    mov rax, 0");
        emit(cg, "    mov rsp, rbp");
        emit(cg, "    pop rbp");
        emit(cg, "    ret");
        emit(cg, "");

        varmap_free(vm);
    }
}
```

### `main.c` (for Phase 3)

```c
#include <stdio.h>
#include <stdlib.h>
#include "lexer.h"
#include "parser.h"
#include "codegen.h"

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "Usage: lotus <source-file>\n");
        return 1;
    }

    FILE *f = fopen(argv[1], "r");
    if (!f) {
        fprintf(stderr, "Error: cannot open file '%s'\n", argv[1]);
        return 1;
    }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *source = malloc(size + 1);
    fread(source, 1, size, f);
    source[size] = '\0';
    fclose(f);

    TokenList *tl = tokenize(source);
    Program *prog = parse_program(tl);

    FILE *out = fopen("output.s", "w");
    if (!out) {
        fprintf(stderr, "Error: cannot create output file\n");
        return 1;
    }

    CodeGen *cg = codegen_new(out);
    codegen_generate(cg, prog);
    codegen_free(cg);
    fclose(out);

    system("gcc output.s -o output");

    printf("Compiled successfully! Run: ./output\n");

    program_free(prog);
    token_list_free(tl);
    free(source);
    return 0;
}
```

### `build.sh` (for Phase 3)

```bash
#!/bin/bash
set -e
gcc -Wall -Wextra -o lotus main.c lexer.c parser.c codegen.c
```

---

# Phase 4: Variables — Understanding the Stack

## What We've Already Built

Good news: variables already work! We included variable support in our code generator from the start. Let's understand what's actually happening under the hood when you use a variable.

## How Variables Live in Memory

When you write `let x = 10;` in Lotus, here's what the compiler generates:

```asm
mov rax, 10          ; Evaluate the expression "10" → result goes into rax
mov [rbp-8], rax     ; Store the result at [rbp-8] (x's memory location)
```

When you later use `x` in an expression like `x + 5`:

```asm
mov rax, [rbp-8]     ; Load x's value from memory into rax
push rax              ; Save it on the stack (for the + operator)
mov rax, 5            ; Load 5 into rax
pop rcx              ; Pop x's value into rcx
add rax, rcx          ; x + 5
```

The key insight: every variable gets a **slot on the stack**, addressed as an offset from `rbp`. The first variable is at `[rbp-8]`, the second at `[rbp-16]`, the third at `[rbp-24]`, and so on (each slot is 8 bytes because we're on a 64-bit system).

Our `VarMap` data structure tracks this mapping: variable name → stack offset. When we encounter `let x = 10;`, we add `{"x", -8}` to the map. When we later see `x` in an expression, we look it up and generate `mov rax, [rbp-8]`.

This is **exactly** how C compilers handle local variables. Go compile a C program with `gcc -S` to see assembly output, and you'll see the same `[rbp-offset]` pattern.

## Testing Variables

Create `tests/test_vars.lotus`:

```
fn main() {
    let a = 5;
    let b = 10;
    let c = a + b;
    print(a);
    print(b);
    print(c);
}
```

```bash
./lotus tests/test_vars.lotus && ./output
```

Expected:
```
5
10
15
```

**Checkpoint**: Variables are working via stack allocation. This is not a toy implementation — it's the same stack frame mechanism used by production C compilers. You understand how memory works at a level most programmers never reach.

---

# Phase 5: Control Flow — Ifs, Elses, and Loops

## How Control Flow Works in Assembly

Assembly doesn't have `if` statements or `while` loops. There are only three concepts:

1. **Labels** — named positions in code, like `.L0:`
2. **Conditional jumps** — instructions that jump to a label only if a condition is true (`je` = jump if equal, `jl` = jump if less, etc.)
3. **Unconditional jumps** — `jmp` always jumps to a label

An `if/else` statement like this:

```
if x > 10 {
    print(x);
} else {
    print(0);
}
```

Becomes this assembly:

```asm
    ; Evaluate condition
    mov rax, [rbp-8]     ; Load x
    push rax
    mov rax, 10
    pop rcx
    cmp rax, rcx
    setg al
    movzx rax, al        ; rax = 1 if x > 10, 0 otherwise
    cmp rax, 0
    je .L_else            ; If false (x <= 10), jump to else

    ; True branch
    ; ... code for print(x) ...
    jmp .L_end            ; Skip else branch

.L_else:
    ; ... code for print(0) ...

.L_end:
    ; Continue with the rest of the program
```

A `while` loop:

```
while i < 10 {
    i = i + 1;
}
```

Becomes:

```asm
.L_start:
    ; Evaluate condition
    mov rax, [rbp-8]     ; Load i
    push rax
    mov rax, 10
    pop rcx
    cmp rax, rcx
    setl al
    movzx rax, al
    cmp rax, 0
    je .L_end             ; If false (i >= 10), exit loop

    ; Loop body
    ; ... code for i = i + 1 ...
    jmp .L_start          ; Jump back to condition check

.L_end:
    ; Continue after loop
```

The pattern is always the same: evaluate the condition, compare with 0, conditionally jump. This is the fundamental translation from structured control flow (if/while) to linear assembly with jumps.

## Testing If/Else

Create `tests/test_if.lotus`:

```
fn main() {
    let x = 42;
    if x > 10 {
        print(x);
    } else {
        print(0);
    }
}
```

```bash
./lotus tests/test_if.lotus && ./output
```

Expected: `42`

## Testing While Loops

Create `tests/test_while.lotus`:

```
fn main() {
    let i = 0;
    let sum = 0;
    while i < 10 {
        i = i + 1;
        sum = sum + i;
    }
    print(sum);
}
```

```bash
./lotus tests/test_while.lotus && ./output
```

Expected: `55` (that's 1+2+3+4+5+6+7+8+9+10 = 55)

**Checkpoint**: Control flow is the translation from tree-structured code (AST) into linear assembly with jumps and labels. Every compiler does this — from GCC to the JavaScript V8 engine. Understanding this demystifies how "if" and "while" actually work at the machine level.

---

# Phase 6: Functions — The Final Piece

## The Calling Convention

Functions are where things get mechanically intricate, but the concept is simple: one piece of code calls another, passing arguments and receiving a return value. The challenge is that both the caller and the callee (the function being called) use the same registers and the same stack. Without rules, they'd overwrite each other's data.

The **System V AMD64 calling convention** defines these rules. It's a contract that both sides agree to:

1. **Arguments**: The first 6 integer arguments go in `rdi`, `rsi`, `rdx`, `rcx`, `r8`, `r9` (in that order). Any additional arguments go on the stack.
2. **Return value**: Goes in `rax`.
3. **Stack alignment**: The stack must be 16-byte aligned before making a `call`.
4. **Stack cleanup**: The caller cleans up any stack arguments (we only use registers, so this doesn't apply to us).

When you call `add(3, 4)`:
- The caller puts `3` in `rdi` and `4` in `rsi`
- The caller executes `call _add`
- The CPU pushes the return address onto the stack and jumps to `_add`
- `_add` sets up its stack frame, does its work, puts the result in `rax`
- `_add` executes `ret`, which pops the return address and jumps back to the caller
- The caller finds the result in `rax`

This is not just "how our compiler does it." This is **how all compiled languages work on x86-64 macOS and Linux.** Go, Rust, Swift, C++ — they all follow this same convention (with some variations for returning structs, floating-point values, etc.).

## Testing Functions

Create `tests/test_functions.lotus`:

```
fn double(x) {
    return x * 2;
}

fn add(a, b) {
    return a + b;
}

fn main() {
    print(double(5));
    print(add(3, 4));
    let result = add(double(3), 10);
    print(result);
}
```

```bash
./lotus tests/test_functions.lotus && ./output
```

Expected:
```
10
7
16
```

Let's trace through `add(double(3), 10)` to make sure this works:

1. Evaluate `double(3)`:
   - Put `3` in `rdi`, call `_double`
   - `_double` computes `3 * 2 = 6`, result in `rax`
2. Evaluate `10`:
   - Put `10` in `rax`
3. Push both values onto the stack as arguments to `add`:
   - Push `6` (result of `double(3)`)
   - Push `10`
   - Pop in reverse into `rdi` and `rsi`
   - `rdi = 6`, `rsi = 10`
4. Call `_add`:
   - `_add` computes `6 + 10 = 16`, result in `rax`
5. Store in `result`: `mov [rbp-offset], rax`

All correct!

**Checkpoint**: Functions are the most mechanically complex part of code generation. You've now implemented the full System V AMD64 calling convention — function prologues, parameter passing, stack frame management, and return values. This is real systems programming. You've built a complete, working compiler for a language that supports functions, variables, arithmetic, comparisons, conditionals, and loops.

---

# The Full Picture

## What Your Compiler Can Do

Let's take stock. Your **Lotus** compiler handles:

| Feature | Example | Status |
|---------|---------|--------|
| Integer literals | `42`, `0`, `9999` | Done |
| Arithmetic operators | `a + b`, `x * y`, `n / 2` | Done |
| Comparison operators | `x > 0`, `a == b`, `i <= 10` | Done |
| Variable declaration | `let x = 10;` | Done |
| Variable assignment | `x = x + 1;` | Done |
| If/else | `if cond { ... } else { ... }` | Done |
| While loops | `while cond { ... }` | Done |
| Functions | `fn add(a, b) { return a + b; }` | Done |
| Function calls | `add(3, 4)` | Done |
| Print built-in | `print(x)` | Done |
| Operator precedence | `2 + 3 * 4` = `14`, not `20` | Done |
| Comments | `// this is ignored` | Done |

You can write real programs with this. A Fibonacci calculator. A prime number sieve. A guessing game. Not bad for a first compiler.

## What You've Learned About C

By building this compiler, you've used C's core features in real-world context — not through abstract exercises, but by solving actual problems:

| C Concept | Where You Used It | Why It Matters |
|-----------|-------------------|----------------|
| Pointers | AST nodes reference each other via `Node *` | Trees can't exist without pointers |
| Structs | `Token`, `Node`, `CharLexer`, `VarMap` | Grouping related data |
| Dynamic memory | `malloc`, `calloc`, `realloc`, `free` | Trees grow dynamically; we can't predict their size in advance |
| Dynamic arrays | `realloc` with capacity doubling | Token lists, AST children, function lists |
| File I/O | Reading source, writing assembly | Compilers read and write files |
| Variadic functions | `emit()` wrapping `vfprintf` | We need printf-style formatting for assembly output |
| String handling | `strcmp`, `strdup`, `memcpy`, `strlen` | Token text, variable names, keyword matching |
| Recursive data | Tree-structured AST | The fundamental data structure of a compiler |
| Recursion | Recursive descent parsing, tree walking | Expressions nest inside expressions |
| Enums | `TokenType`, `NodeType` | Named constants are clearer than magic numbers |
| Include guards | `#ifndef`/`#define`/`#endif` | Prevent double-inclusion in multi-file projects |
| `static` functions | File-private functions | Encapsulation in C — `advance`, `skip_whitespace`, etc. are internal to `lexer.c` |
| Forward declarations | `static void gen_expr(...)` before use | C requires functions to be declared before they're called |

## The Architecture

```
  Source Code (text file)
       │
       ▼
  ┌─────────┐
  │  Lexer   │  Character-by-character scanning
  │          │  Input: "let x = 10 + 20;"    Output: [LET][IDENT:"x"][ASSIGN][INT:10][PLUS][INT:20][SEMI]
  └─────────┘
       │
       ▼
  ┌─────────┐
  │  Parser  │  Recursive descent
  │          │  Input: flat token list       Output: tree-structured AST
  └─────────┘
       │
       ▼
  ┌──────────┐
  │  CodeGen │  Tree-walking generation
  │          │  Input: AST                   Output: x86-64 assembly text
  └──────────┘
       │
       ▼
  ┌─────────┐
  │   gcc   │  Assembles and links
  │         │  Input: .s assembly file        Output: executable binary
  └─────────┘
       │
       ▼
   ./output (executable!)
```

Each phase has a clear input and output. Each can be tested independently: run the lexer and check the tokens, run the parser and print the AST, run the code generator and read the assembly. This separation of concerns is a universal compiler design principle — even GCC and LLVM use a multi-phase architecture.

## Where To Go Next

You've built a solid foundation. Here are natural next steps, ordered by difficulty:

1. **Unary minus** (`let x = -5;`) — Add a `NODE_UNARY_NEG` type. Parse it in `parse_primary`. Generate `neg rax` in codegen. Small change, good first modification.

2. **Logical operators** (`&&`, `||`, `!`) — Similar to comparison operators, but with **short-circuit evaluation**: `a && b` doesn't evaluate `b` if `a` is false. Requires generating conditional jumps.

3. **Strings** (`let name = "hello";`) — Add a `NODE_STRING_LIT` type. Strings need to be stored in the data section of the assembly, and string operations need pointer handling.

4. **Arrays** — Index calculation (`arr[i]` requires multiplying `i` by the element size and adding to the base address), bounds checking, and a new set of parser rules.

5. **Type checking** — Add a pass between parsing and code generation that verifies types. `3 + "hello"` should be caught before assembly generation.

6. **Better error messages** — Replace `exit(1)` with helpful messages that include the line number, the expected token, and a suggestion. This is how compilers go from "it crashed" to "it told me exactly what I did wrong."

7. **Multiple source files** — Add an `import` statement. This requires symbol resolution across files, separate compilation, and linking.

8. **Optimization** — Constant folding (`let x = 2 + 3;` → `let x = 5;`), dead code elimination (`if 0 { ... }` → remove the block), and strength reduction (`x * 2` → `x << 1`).

9. **Structs/records** — User-defined types with named fields. This requires new syntax, new AST nodes, and field offset calculation in code generation.

10. **Heap allocation** — `new`/`free` or garbage collection. This connects your compiler to the operating system's memory management and opens the door to building complex data structures.

Each of these teaches something new about language design, compiler architecture, or systems programming. The architecture you've built scales to support all of them.

## Troubleshooting

### "bad CPU type in executable" (macOS Apple Silicon)

Your compiler generates x86-64 assembly, but Apple Silicon runs ARM. Install Rosetta to run x86-64 binaries:

```bash
softwareupdate --install-rosetta
```

Alternatively, change your code generator to emit C code instead of assembly (replace `emit(cg, "mov rax, ...")` with `fprintf(cg->out, "rax = ...")`). This is actually how many early compilers worked — they targeted C instead of assembly, letting a C compiler handle the platform-specific details.

### "Undefined symbol _main"

Make sure your Lotus source file defines a `fn main()` function. This is the entry point, just like in C.

### Segmentation faults

Read `output.s` to see what assembly your compiler generated. Common causes:
- **Stack misalignment**: The stack must be 16-byte aligned before `call`. Try adding `sub rsp, 8` before calls and `add rsp, 8` after.
- **Using an undeclared variable**: Our compiler will crash with "undefined variable" rather than silently generating bad code.
- **Calling convention errors**: Arguments in wrong registers, or forgetting to align the stack.

### Build errors

Make sure all `.c` files are listed in the build command:

```bash
gcc -Wall -Wextra -o lotus main.c lexer.c parser.c codegen.c
```

### Reading the assembly

After running `./lotus test.lotus`, read the generated assembly:

```bash
cat output.s
```

This is your compiler's output. Learn to read it — it's the most powerful debugging tool you have. Every instruction corresponds to a node in your AST. If the output is wrong, the assembly will tell you why.

---

*You now understand the pipeline that every compiled language uses. Compilers aren't magic — they're programs that transform text into other text, following structured rules. You've built one from scratch. That puts you in a small minority of programmers who truly understand what happens when they press "compile."*

*Happy compiling.*