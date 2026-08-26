#ifndef COMPILER_LEXER_H
#define COMPILER_LEXER_H

#include "../include/hst.h"
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    TOK_EOF = 0,
    TOK_ERROR,

    /* Keywords */
    TOK_INT,
    TOK_CHAR,
    TOK_FLOAT,
    TOK_VOID,
    TOK_STRUCT,
    TOK_IF,
    TOK_ELSE,
    TOK_WHILE,
    TOK_FOR,
    TOK_RETURN,
    TOK_STATIC,
    TOK_EXTERN,
    TOK_TYPEDEF,

    /* Identifiers & Literals */
    TOK_IDENT,
    TOK_INT_LIT,
    TOK_FLOAT_LIT,
    TOK_CHAR_LIT,
    TOK_STRING_LIT,

    /* Operators & Punctuators */
    TOK_PLUS,         /* + */
    TOK_MINUS,        /* - */
    TOK_STAR,         /* * */
    TOK_SLASH,        /* / */
    TOK_PERCENT,      /* % */
    TOK_ASSIGN,       /* = */
    TOK_EQ,           /* == */
    TOK_NEQ,          /* != */
    TOK_LT,           /* < */
    TOK_LTE,          /* <= */
    TOK_GT,           /* > */
    TOK_GTE,          /* >= */
    TOK_AND,          /* && */
    TOK_OR,           /* || */
    TOK_BANG,         /* ! */
    TOK_AMP,          /* & */
    TOK_PIPE,         /* | */
    TOK_CARET,        /* ^ */
    TOK_TILDE,        /* ~ */
    TOK_LPAREN,       /* ( */
    TOK_RPAREN,       /* ) */
    TOK_LBRACE,       /* { */
    TOK_RBRACE,       /* } */
    TOK_LBRACKET,     /* [ */
    TOK_RBRACKET,     /* ] */
    TOK_SEMICOLON,    /* ; */
    TOK_COMMA,        /* , */
    TOK_DOT,          /* . */
    TOK_ARROW,        /* -> */
    TOK_COLON,        /* : */
    TOK_QUESTION      /* ? */
} token_kind_t;

typedef struct {
    token_kind_t kind;
    hst_symid_t sym_id;       /* Interned identifier SymID */
    int64_t int_val;
    double float_val;
    const char *lexeme;
    size_t length;
    uint32_t line;
    uint32_t col;
} token_t;

typedef struct {
    const char *source;
    size_t length;
    size_t cursor;
    uint32_t line;
    uint32_t col;
    hst_table_t *table;      /* Interner source */
} lexer_t;

void lexer_init(lexer_t *lexer, const char *source, size_t length, hst_table_t *table);
token_t lexer_next_token(lexer_t *lexer);
const char *token_kind_to_string(token_kind_t kind);

#ifdef __cplusplus
}
#endif

#endif /* COMPILER_LEXER_H */
