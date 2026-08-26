#include "lexer.h"
#include <ctype.h>
#include <string.h>
#include <stdlib.h>

void lexer_init(lexer_t *lexer, const char *source, size_t length, hst_table_t *table) {
    if (!lexer) return;
    lexer->source = source ? source : "";
    lexer->length = source ? (length == 0 ? strlen(source) : length) : 0;
    lexer->cursor = 0;
    lexer->line = 1;
    lexer->col = 1;
    lexer->table = table;
}

static char peek_char(const lexer_t *lexer) {
    if (lexer->cursor >= lexer->length) return '\0';
    return lexer->source[lexer->cursor];
}

static char peek_next_char(const lexer_t *lexer) {
    if (lexer->cursor + 1 >= lexer->length) return '\0';
    return lexer->source[lexer->cursor + 1];
}

static char advance_char(lexer_t *lexer) {
    if (lexer->cursor >= lexer->length) return '\0';
    char c = lexer->source[lexer->cursor++];
    if (c == '\n') {
        lexer->line++;
        lexer->col = 1;
    } else {
        lexer->col++;
    }
    return c;
}

static void skip_whitespace_and_comments(lexer_t *lexer) {
    while (lexer->cursor < lexer->length) {
        char c = peek_char(lexer);
        if (isspace((unsigned char)c)) {
            advance_char(lexer);
        } else if (c == '/' && peek_next_char(lexer) == '/') {
            /* Single line comment */
            advance_char(lexer);
            advance_char(lexer);
            while (lexer->cursor < lexer->length && peek_char(lexer) != '\n') {
                advance_char(lexer);
            }
        } else if (c == '/' && peek_next_char(lexer) == '*') {
            /* Multi-line comment */
            advance_char(lexer);
            advance_char(lexer);
            while (lexer->cursor < lexer->length) {
                if (peek_char(lexer) == '*' && peek_next_char(lexer) == '/') {
                    advance_char(lexer);
                    advance_char(lexer);
                    break;
                }
                advance_char(lexer);
            }
        } else {
            break;
        }
    }
}

static token_kind_t check_keyword(const char *str, size_t len) {
    switch (len) {
        case 2:
            if (memcmp(str, "if", 2) == 0) return TOK_IF;
            break;
        case 3:
            if (memcmp(str, "int", 3) == 0) return TOK_INT;
            if (memcmp(str, "for", 3) == 0) return TOK_FOR;
            break;
        case 4:
            if (memcmp(str, "char", 4) == 0) return TOK_CHAR;
            if (memcmp(str, "void", 4) == 0) return TOK_VOID;
            if (memcmp(str, "else", 4) == 0) return TOK_ELSE;
            break;
        case 5:
            if (memcmp(str, "float", 5) == 0) return TOK_FLOAT;
            if (memcmp(str, "while", 5) == 0) return TOK_WHILE;
            break;
        case 6:
            if (memcmp(str, "struct", 6) == 0) return TOK_STRUCT;
            if (memcmp(str, "return", 6) == 0) return TOK_RETURN;
            if (memcmp(str, "static", 6) == 0) return TOK_STATIC;
            if (memcmp(str, "extern", 6) == 0) return TOK_EXTERN;
            break;
        case 7:
            if (memcmp(str, "typedef", 7) == 0) return TOK_TYPEDEF;
            break;
    }
    return TOK_IDENT;
}

token_t lexer_next_token(lexer_t *lexer) {
    skip_whitespace_and_comments(lexer);

    token_t tok;
    memset(&tok, 0, sizeof(tok));
    tok.line = lexer->line;
    tok.col = lexer->col;

    if (lexer->cursor >= lexer->length) {
        tok.kind = TOK_EOF;
        return tok;
    }

    size_t start_pos = lexer->cursor;
    char c = advance_char(lexer);

    /* Identifier or keyword */
    if (isalpha((unsigned char)c) || c == '_') {
        while (isalnum((unsigned char)peek_char(lexer)) || peek_char(lexer) == '_') {
            advance_char(lexer);
        }
        size_t len = lexer->cursor - start_pos;
        const char *lexeme = lexer->source + start_pos;
        tok.lexeme = lexeme;
        tok.length = len;
        tok.kind = check_keyword(lexeme, len);

        if (tok.kind == TOK_IDENT && lexer->table) {
            hst_intern(lexer->table, lexeme, len, &tok.sym_id);
        }
        return tok;
    }

    /* Number literal */
    if (isdigit((unsigned char)c)) {
        bool is_float = false;
        while (isdigit((unsigned char)peek_char(lexer))) {
            advance_char(lexer);
        }
        if (peek_char(lexer) == '.' && isdigit((unsigned char)peek_next_char(lexer))) {
            is_float = true;
            advance_char(lexer);
            while (isdigit((unsigned char)peek_char(lexer))) {
                advance_char(lexer);
            }
        }
        size_t len = lexer->cursor - start_pos;
        const char *lexeme = lexer->source + start_pos;
        tok.lexeme = lexeme;
        tok.length = len;

        if (is_float) {
            tok.kind = TOK_FLOAT_LIT;
            tok.float_val = strtod(lexeme, NULL);
        } else {
            tok.kind = TOK_INT_LIT;
            tok.int_val = strtoll(lexeme, NULL, 10);
        }
        return tok;
    }

    /* String literal */
    if (c == '"') {
        start_pos = lexer->cursor;
        while (lexer->cursor < lexer->length && peek_char(lexer) != '"') {
            if (peek_char(lexer) == '\\' && peek_next_char(lexer) != '\0') {
                advance_char(lexer);
            }
            advance_char(lexer);
        }
        size_t len = lexer->cursor - start_pos;
        const char *lexeme = lexer->source + start_pos;
        if (peek_char(lexer) == '"') {
            advance_char(lexer);
        }
        tok.kind = TOK_STRING_LIT;
        tok.lexeme = lexeme;
        tok.length = len;
        return tok;
    }

    /* Character literal */
    if (c == '\'') {
        char ch = advance_char(lexer);
        if (ch == '\\' && peek_char(lexer) != '\0') {
            char esc = advance_char(lexer);
            if (esc == 'n') ch = '\n';
            else if (esc == 't') ch = '\t';
            else if (esc == '0') ch = '\0';
        }
        if (peek_char(lexer) == '\'') {
            advance_char(lexer);
        }
        tok.kind = TOK_CHAR_LIT;
        tok.int_val = (int64_t)ch;
        return tok;
    }

    /* Operators & Punctuators */
    tok.lexeme = lexer->source + start_pos;
    tok.length = 1;

    switch (c) {
        case '+': tok.kind = TOK_PLUS; return tok;
        case '-':
            if (peek_char(lexer) == '>') {
                advance_char(lexer);
                tok.kind = TOK_ARROW;
                tok.length = 2;
                return tok;
            }
            tok.kind = TOK_MINUS;
            return tok;
        case '*': tok.kind = TOK_STAR; return tok;
        case '/': tok.kind = TOK_SLASH; return tok;
        case '%': tok.kind = TOK_PERCENT; return tok;
        case '=':
            if (peek_char(lexer) == '=') {
                advance_char(lexer);
                tok.kind = TOK_EQ;
                tok.length = 2;
                return tok;
            }
            tok.kind = TOK_ASSIGN;
            return tok;
        case '!':
            if (peek_char(lexer) == '=') {
                advance_char(lexer);
                tok.kind = TOK_NEQ;
                tok.length = 2;
                return tok;
            }
            tok.kind = TOK_BANG;
            return tok;
        case '<':
            if (peek_char(lexer) == '=') {
                advance_char(lexer);
                tok.kind = TOK_LTE;
                tok.length = 2;
                return tok;
            }
            tok.kind = TOK_LT;
            return tok;
        case '>':
            if (peek_char(lexer) == '=') {
                advance_char(lexer);
                tok.kind = TOK_GTE;
                tok.length = 2;
                return tok;
            }
            tok.kind = TOK_GT;
            return tok;
        case '&':
            if (peek_char(lexer) == '&') {
                advance_char(lexer);
                tok.kind = TOK_AND;
                tok.length = 2;
                return tok;
            }
            tok.kind = TOK_AMP;
            return tok;
        case '|':
            if (peek_char(lexer) == '|') {
                advance_char(lexer);
                tok.kind = TOK_OR;
                tok.length = 2;
                return tok;
            }
            tok.kind = TOK_PIPE;
            return tok;
        case '^': tok.kind = TOK_CARET; return tok;
        case '~': tok.kind = TOK_TILDE; return tok;
        case '(': tok.kind = TOK_LPAREN; return tok;
        case ')': tok.kind = TOK_RPAREN; return tok;
        case '{': tok.kind = TOK_LBRACE; return tok;
        case '}': tok.kind = TOK_RBRACE; return tok;
        case '[': tok.kind = TOK_LBRACKET; return tok;
        case ']': tok.kind = TOK_RBRACKET; return tok;
        case ';': tok.kind = TOK_SEMICOLON; return tok;
        case ',': tok.kind = TOK_COMMA; return tok;
        case '.': tok.kind = TOK_DOT; return tok;
        case ':': tok.kind = TOK_COLON; return tok;
        case '?': tok.kind = TOK_QUESTION; return tok;
        default:
            tok.kind = TOK_ERROR;
            return tok;
    }
}

const char *token_kind_to_string(token_kind_t kind) {
    switch (kind) {
        case TOK_EOF: return "EOF";
        case TOK_ERROR: return "ERROR";
        case TOK_INT: return "int";
        case TOK_CHAR: return "char";
        case TOK_FLOAT: return "float";
        case TOK_VOID: return "void";
        case TOK_STRUCT: return "struct";
        case TOK_IF: return "if";
        case TOK_ELSE: return "else";
        case TOK_WHILE: return "while";
        case TOK_FOR: return "for";
        case TOK_RETURN: return "return";
        case TOK_STATIC: return "static";
        case TOK_EXTERN: return "extern";
        case TOK_TYPEDEF: return "typedef";
        case TOK_IDENT: return "IDENT";
        case TOK_INT_LIT: return "INT_LIT";
        case TOK_FLOAT_LIT: return "FLOAT_LIT";
        case TOK_CHAR_LIT: return "CHAR_LIT";
        case TOK_STRING_LIT: return "STRING_LIT";
        case TOK_PLUS: return "+";
        case TOK_MINUS: return "-";
        case TOK_STAR: return "*";
        case TOK_SLASH: return "/";
        case TOK_PERCENT: return "%";
        case TOK_ASSIGN: return "=";
        case TOK_EQ: return "==";
        case TOK_NEQ: return "!=";
        case TOK_LT: return "<";
        case TOK_LTE: return "<=";
        case TOK_GT: return ">";
        case TOK_GTE: return ">=";
        case TOK_AND: return "&&";
        case TOK_OR: return "||";
        case TOK_BANG: return "!";
        case TOK_AMP: return "&";
        case TOK_PIPE: return "|";
        case TOK_CARET: return "^";
        case TOK_TILDE: return "~";
        case TOK_LPAREN: return "(";
        case TOK_RPAREN: return ")";
        case TOK_LBRACE: return "{";
        case TOK_RBRACE: return "}";
        case TOK_LBRACKET: return "[";
        case TOK_RBRACKET: return "]";
        case TOK_SEMICOLON: return ";";
        case TOK_COMMA: return ",";
        case TOK_DOT: return ".";
        case TOK_ARROW: return "->";
        case TOK_COLON: return ":";
        case TOK_QUESTION: return "?";
        default: return "UNKNOWN";
    }
}
