#include <stdio.h>
#include <ctype.h>
#include <string.h>
#include <stdlib.h>

#define MAX_TOKEN_LEN 100

// Token Types
typedef enum {
    T_UNKNOWN,
    T_HEADER,       // #include <stdio.h>
    T_INT,          // int
    T_DEC,          // dec
    T_ID,           // Variable: _[a-zA-Z]+[0-9][a-zA-Z]
    T_FUNC,         // Function: [a-zA-Z]+Fn
    T_MAIN,         // main
    T_WHILE,        // while
    T_LOOP_LABEL,   // loop_[a-zA-Z]+[0-9][0-9]
    T_NUM,          // Number
    T_STR,          // String literal
    T_PRINTF,       // printf
    T_LPAREN,       // (
    T_RPAREN,       // )
    T_LBRACE,       // {
    T_RBRACE,       // }
    T_LT,           // <
    T_ASSIGN,       // =
    T_TERM,         // ..
    T_COMMA,        // ,
    T_EOF
} TokenType;

typedef struct {
    TokenType type;
    char value[MAX_TOKEN_LEN];
    int line;
} Token;

FILE *fp;
Token currentToken;
int lineNum = 1;
int hasHeader = 0;

// --- Helper Functions ---

int isDigit(char c) { return c >= '0' && c <= '9'; }
int isAlpha(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }

// Variable: start with _, then 1+ alphabets, then 1 digit, then 1 alphabet
// Example: _res4m
int isValidVariable(char *str) {
    int len = strlen(str);
    if (len < 4) return 0; // Min: _ a 1 b
    if (str[0] != '_') return 0;
    
    // Last char must be alphabet
    if (!isAlpha(str[len-1])) return 0;
    
    // Second to last must be a digit
    if (!isDigit(str[len-2])) return 0;
    
    // Between _ and digit must be alphabets (at least one)
    for (int i = 1; i < len - 2; i++) {
        if (!isAlpha(str[i])) return 0;
    }
    return 1;
}

// Function: only alphabets, ends with Fn
// Example: computeFn
int isValidFunction(char *str) {
    int len = strlen(str);
    if (len < 3) return 0; // Min: aFn
    if (str[len-2] != 'F' || str[len-1] != 'n') return 0;
    for (int i = 0; i < len - 2; i++) {
        if (!isAlpha(str[i])) return 0;
    }
    return 1;
}

// Loop Label: loop_ + alphabets + 2 digits
// Example: loop_main01
int isValidLoopLabel(char *str) {
    int len = strlen(str);
    if (len < 8) return 0; // Min: loop_a00
    if (strncmp(str, "loop_", 5) != 0) return 0;
    
    // Last 2 chars digits
    if (!isDigit(str[len-1]) || !isDigit(str[len-2])) return 0;
    
    // Between loop_ and digits: alphabets (at least one)
    for (int i = 5; i < len - 2; i++) {
        if (!isAlpha(str[i])) return 0;
    }
    return 1;
}

// --- LEXER ---

void getNextToken() {
    char c;
    int k = 0;
    char buffer[MAX_TOKEN_LEN];

    while ((c = fgetc(fp)) != EOF) {
        if (c == '\n') {
            lineNum++;
            continue;
        }
        if (isspace(c)) continue;

        // Comments: // ...
        // Allowed from line 2 onwards.
        if (c == '/' && lineNum >= 2) { 
             char next = fgetc(fp);
             if (next == '/') {
                 // Convert comment to ignore
                 while ((c = fgetc(fp)) != '\n' && c != EOF);
                 lineNum++;
                 continue;
             } else {
                 ungetc(next, fp);
             }
        }

        // Header Check (Special Case for Line 1)
        if (c == '#' && lineNum == 1) {
             // Expect include <stdio.h>
             buffer[k++] = c;
             while ((c = fgetc(fp)) != '\n' && c != EOF && k < MAX_TOKEN_LEN-1) {
                 buffer[k++] = c;
             }
             buffer[k] = '\0';
             if (strcmp(buffer, "#include <stdio.h>") == 0) {
                 currentToken.type = T_HEADER;
                 strcpy(currentToken.value, buffer);
                 currentToken.line = lineNum;
                 hasHeader = 1;
                 return;
             } else {
                 // Invalid header
                 currentToken.type = T_UNKNOWN;
                 strcpy(currentToken.value, buffer);
                 return;
             }
        }

        // Identifiers / Keywords
        if (isAlpha(c) || c == '_' || c == 'l') { // 'l' for loop_ starts with alpha anyway
            k = 0;
            buffer[k++] = c;
            // Read until whitespace or special char
            while (1) {
                c = fgetc(fp);
                if (isalnum(c) || c == '_' || c == ':') { // Allow : for loop label end check (or handle separate)
                     if (c == ':' && strncmp(buffer, "loop_", 5) == 0) {
                         // End of loop label
                         break; // Don't include : in token yet? Or handle as part of logic.
                         // Let's stop at :
                     }
                     if (k < MAX_TOKEN_LEN - 1) buffer[k++] = c;
                } else {
                    ungetc(c, fp);
                    break;
                }
            }
            buffer[k] = '\0';

            // Classify
            if (strcmp(buffer, "int") == 0) currentToken.type = T_INT;
            else if (strcmp(buffer, "dec") == 0) currentToken.type = T_DEC;
            else if (strcmp(buffer, "return") == 0) currentToken.type = T_UNKNOWN; // Handled with .. logic? No, return is keyword
            else if (strcmp(buffer, "printf") == 0) currentToken.type = T_PRINTF;
            else if (strcmp(buffer, "while") == 0) currentToken.type = T_WHILE;
            else if (isValidVariable(buffer)) currentToken.type = T_ID;
            else if (isValidFunction(buffer)) currentToken.type = T_FUNC;
            else if (isValidLoopLabel(buffer)) currentToken.type = T_LOOP_LABEL;
            else if (strcmp(buffer, "main") == 0) currentToken.type = T_MAIN;
            else if (strncmp(buffer, "return", 6)==0) { // Simple return check
                 currentToken.type = T_UNKNOWN; // Will parse as ID if not strict, let's say "return" needs handling.
                 // Wait, user didn't specify return keyword rule, but implies it for functions.
                 // Let's assume standard "return"
                 if(strcmp(buffer, "return") == 0) {
                      // We need a specific type for Return? Or just Identifier?
                      // Let's call it unknown for now and fix if rule demands
                      // Re-reading: "Variable and function return type can be int/dec. Variables or numbers can be returned."
                      // So 'return' statement exists.
                      currentToken.type = T_ID; // Or create T_RETURN
                 }
                 // Actually let's add T_RETURN
                 currentToken.type = (strcmp(buffer, "return")==0) ? T_ID : (isValidVariable(buffer)?T_ID:T_UNKNOWN);
                 // Hack: Treating return as identifier for now to fit "Variables... returned".
                 // Actually better to have T_RETURN.
                 if(strcmp(buffer, "return")==0) {
                     // Add T_RETURN to enum or just handle. 
                     // Let's map it to T_UNKNOWN for now to see failure or add it.
                     // Adding T_RETURN to enum 
                 }
            }
            else currentToken.type = T_UNKNOWN; 
            
            // Fix: explicit return support
             if (strcmp(buffer, "return") == 0) {
                 // Just return token 
                 // T_RETURN missing in enum, let's treat as special identifier or add enum
             }

            strcpy(currentToken.value, buffer);
            currentToken.line = lineNum;
            
            // Special check: if it was a loop label, we might have peeked a ':'
             c = fgetc(fp);
             if (c == ':') {
                 // It's a loop label!
                 if (isValidLoopLabel(buffer)) {
                     currentToken.type = T_LOOP_LABEL;
                 }
             } else {
                 ungetc(c, fp);
             }
            
            return;
        }

        // Numbers
        if (isDigit(c)) {
            k = 0;
            buffer[k++] = c;
            while (isdigit(c = fgetc(fp)) && k < MAX_TOKEN_LEN-1) {
                buffer[k++] = c;
            }
            buffer[k] = '\0';
            ungetc(c, fp);
            currentToken.type = T_NUM;
            strcpy(currentToken.value, buffer);
            currentToken.line = lineNum;
            return;
        }

        // String Literals
        if (c == '"') {
             k = 0;
             buffer[k++] = '"';
             while ((c = fgetc(fp)) != '"' && c != EOF && k < MAX_TOKEN_LEN-1) {
                 buffer[k++] = c;
             }
             buffer[k++] = '"';
             buffer[k] = '\0';
             currentToken.type = T_STR;
             strcpy(currentToken.value, buffer);
             return;
        }

        // Symbols
        if (c == '.') {
            char next = fgetc(fp);
            if (next == '.') {
                currentToken.type = T_TERM;
                strcpy(currentToken.value, "..");
                return;
            } else {
                ungetc(next, fp);
            }
        }
        
        if (c == '(') { currentToken.type = T_LPAREN; strcpy(currentToken.value, "("); return; }
        if (c == ')') { currentToken.type = T_RPAREN; strcpy(currentToken.value, ")"); return; }
        if (c == '{') { currentToken.type = T_LBRACE; strcpy(currentToken.value, "{"); return; }
        if (c == '}') { currentToken.type = T_RBRACE; strcpy(currentToken.value, "}"); return; }
        if (c == ',') { currentToken.type = T_COMMA; strcpy(currentToken.value, ","); return; }
        if (c == '=') { currentToken.type = T_ASSIGN; strcpy(currentToken.value, "="); return; }
        if (c == '<') { currentToken.type = T_LT; strcpy(currentToken.value, "<"); return; }

        // Unknown
        currentToken.type = T_UNKNOWN;
        buffer[0] = c; buffer[1] = '\0';
        strcpy(currentToken.value, buffer);
        return;
    }

    currentToken.type = T_EOF;
    strcpy(currentToken.value, "EOF");
}

// --- PARSER ---

void error(char *msg) {
    printf("Parsing Error at line %d: %s (Got: %s)\n", currentToken.line, msg, currentToken.value);
    printf("verdict: Rejected\n");
    exit(0);
}

void match(TokenType t) {
    if (currentToken.type == t) {
        // printf("Matched: %s\n", currentToken.value); // Debug
        getNextToken();
    } else {
        char err[100];
        sprintf(err, "Expected token type %d", t);
        error(err);
    }
}

// Prototypes
void parseBlock();
void parseStatement();

void parseType() {
    if (currentToken.type == T_INT || currentToken.type == T_DEC) {
        getNextToken();
    } else {
        error("Expected Type (int/dec)");
    }
}

// while loop: loop_...: while Type Var < Num ..
void parseWhileLoop() {
    match(T_LOOP_LABEL);
    match(T_WHILE);
    parseType();
    match(T_ID);
    match(T_LT);
    match(T_NUM);
    match(T_TERM);
}

// printf(_result4m) -> printf( ID ) ..  Wait, rule says "printf(_result4m) where part before , is fixed"
// "structure like printf(_result4m) where the part before , is fixed but the part after it may contain any variable"
// This implies printf("msg", var) or similar? 
// Or maybe specific string? "part before , is fixed"
// Let's assume usage: printf("Result: ", _var) ..
void parsePrintf() {
    match(T_PRINTF);
    match(T_LPAREN);
    // "Part before , is fixed" - implies a comma exists.
    // Assuming a String then Comma then Var
    match(T_STR); 
    match(T_COMMA);
    match(T_ID);
    match(T_RPAREN);
    match(T_TERM);
}

void parseStatement() {
    if (currentToken.type == T_LOOP_LABEL) {
        parseWhileLoop();
    } 
    else if (currentToken.type == T_PRINTF) {
        parsePrintf();
    }
    // Return statement: return val ..
    else if (strcmp(currentToken.value, "return") == 0) {
        getNextToken();
        if (currentToken.type == T_ID || currentToken.type == T_NUM) {
            getNextToken();
        } else {
            error("Invalid return value");
        }
        match(T_TERM);
    }
    // Assignment: Var = Val ..  (Or definition: Type Var = Val .. ?)
    // Rule doesn't explicitly specify assignment syntax separately, assuming standard C-like or just "Type Var" decls?
    // "Custom functions... accept one variable type followed by variable name"
    // Let's support simple assignment: _var = 10 ..
    else if (currentToken.type == T_ID) {
        match(T_ID);
        match(T_ASSIGN);
        if (currentToken.type == T_NUM || currentToken.type == T_ID) {
            getNextToken();
        } else {
            error("Expected value in assignment");
        }
        match(T_TERM);
    }
    // Variable Declaration: int _var ..
    else if (currentToken.type == T_INT || currentToken.type == T_DEC) {
         parseType();
         match(T_ID);
         // Optional assignment
         if (currentToken.type == T_ASSIGN) {
             getNextToken();
             if (currentToken.type == T_NUM || currentToken.type == T_ID) getNextToken();
         }
         match(T_TERM);
    }
    else {
        error("Unknown Statement");
    }
}

void parseBlock() {
    // List of statements until }
    while (currentToken.type != T_RBRACE && currentToken.type != T_EOF) {
        parseStatement();
    }
}

// function: Type Name(Type Var) { ... }
void parseFunction() {
    parseType(); // Return Type
    
    if (currentToken.type == T_FUNC) {
        // Custom Function
        match(T_FUNC);
        match(T_LPAREN);
        parseType();
        match(T_ID);
        match(T_RPAREN);
        match(T_LBRACE);
        parseBlock();
        match(T_RBRACE);
    } else if (currentToken.type == T_MAIN) {
        // Main Function
        match(T_MAIN);
        match(T_LPAREN);
        match(T_RPAREN);
        match(T_LBRACE);
        parseBlock();
        match(T_RBRACE);
    } else {
        error("Expected Function Name");
    }
}

void parseProgram() {
    getNextToken(); // Start

    // 1. Header
    // Note: getNextToken checks header at line 1 specifically
    if (currentToken.type != T_HEADER) {
        error("Missing #include <stdio.h> at line 1");
    }
    match(T_HEADER);

    // 2. Custom Functions (Optional)
    // They must come after header and before main.
    // While current is Type and next is T_FUNC...
    // We need to peek. But LL(1). 
    // State: We expect Functions. Main is also a function.
    // Loop until EOF
    while (currentToken.type != T_EOF) {
        parseFunction();
    }
}

// --- DRIVER ---

const char* getTokenName(TokenType t) {
    switch(t) {
        case T_HEADER: return "HEADER";
        case T_INT: return "KEYWORD (int)";
        case T_DEC: return "KEYWORD (dec)";
        case T_ID: return "IDENTIFIER";
        case T_FUNC: return "FUNCTION";
        case T_MAIN: return "MAIN";
        case T_WHILE: return "KEYWORD (while)";
        case T_LOOP_LABEL: return "LOOP_LABEL";
        case T_NUM: return "NUMBER";
        case T_STR: return "STRING";
        case T_PRINTF: return "PRINTF";
        case T_ASSIGN: return "OPERATOR (=)";
        case T_LT: return "OPERATOR (<)";
        case T_TERM: return "TERMINATOR (..)";
        case T_LPAREN: return "LPAREN";
        case T_RPAREN: return "RPAREN";
        case T_LBRACE: return "LBRACE";
        case T_RBRACE: return "RBRACE";
        case T_COMMA: return "COMMA";
        default: return "UNKNOWN";
    }
}

int main() {
    fp = fopen("input.txt", "r");
    if (!fp) {
        printf("Error: Cannot open input.txt\n");
        return 1;
    }

    // Pass 1: Lexical Analysis Output
    printf("LEXICAL ANALYSIS:\n");
    printf("-----------------\n");
    while (1) {
        getNextToken();
        if (currentToken.type == T_EOF) break;
        printf("Token: %-20s \tType: %s\n", currentToken.value, getTokenName(currentToken.type));
    }
    printf("\n");

    // Rewind for Parser
    rewind(fp);
    lineNum = 1;

    // Pass 2: Parsing
    printf("PARSING:\n");
    printf("--------\n");
    parseProgram();
    
    printf("\nverdict: Accepted\n");

    fclose(fp);
    return 0;
}
