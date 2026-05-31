#ifndef LEXER_H
#define LEXER_H

typedef enum {
  // keywords
  TOK_FN,
  TOK_LET,
  TOK_IF,
  TOK_ELSE,
  TOK_WHILE,
  TOK_RETURN,
  TOK_PRINT,

  // literals
  TOK_INT,

  // identifier
  TOK_IDENT,

  // operators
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

  // delimeters
  TOK_LPAREN,
  TOK_RPAREN,
  TOK_LBRACE,
  TOK_RBRACE,
  TOK_SEMICOLON,
  TOK_COMMA,

  // special
  TOK_EOF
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

// Parser helpers
Token peek(TokenList *tl);      // Look at current token without consuming it
Token peek_next(TokenList *tl); // Look one token ahead
Token next(TokenList *tl);      // Consume current token and advance
Token expect(TokenList *tl, TokenType type); // Consume token, error if wrong type

#endif
