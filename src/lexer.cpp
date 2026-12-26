#include "lexer.hpp"
#include <vector>


/*

set x to value
let x to value

set x = 30
{SET_TOKEN, IDENTIFIER_TOKEN, EQUAL_TOKEN, INT_TOKEN}

x = 30
{IDENTIFIER_TOKEN, EQUAL_TOKEN, INT_TOKEN}

y1 = "abcdef"
{IDENTIFIER_TOKEN, EQUAL_TOKEN, STRING_TOKEN}

se tivermos um identifier token seguido de um equal token trata-se de uma atribuiçao
se houver o identifier no dictVar é uma atribuiçao à variavel
senao criar uma nova 



*/

Token::TokenType isReserved(std::string_view tokenstr) {

    for (size_t idx = 0; idx < sizeof(KEYWORDS) / sizeof(KEYWORD); idx++) {
        if (tokenstr == KEYWORDS[idx].keyword_string) return KEYWORDS[idx].type;
    }
    return Token::TokenType::IDENTIFIER;

}


void Token::tokenize(const std::string& input, std::vector<Token>& tokens) {

    size_t pos = 0;
    char c;

    while (pos < input.size()) {

        c = input[pos];

        if (isSkippable(c)) {
            pos++;
            continue;
        }

        //um char apenas
        switch (c) {
        //IF ONE-CHAR
        case '\n':
            tokens.push_back({"\n",1,Token::TokenType::NEWLINE_or_SEMICOLON});
            pos++;
            continue;
        case ';':
            tokens.push_back({";",1,Token::TokenType::NEWLINE_or_SEMICOLON});
            pos++;
            continue;
        case '#':
            while (pos < input.size() && input[pos] != '\n') pos++;
            continue;
        case '\0': //failsafe
            continue;
        case '(':
            tokens.push_back({"(",1,Token::TokenType::OPENPAR});
            pos++;
            continue;
        case ')':
            tokens.push_back({")",1,Token::TokenType::CLOSEPAR});
            pos++;
            continue;
        case '=':
            {
                if (pos + 1 < input.size() && input[pos + 1] == '=') {
                    tokens.push_back({"==",2,Token::BINARY_OPERATOR});
                    pos += 2;
                } else {
                    tokens.push_back({"=",1,Token::EQUAL});
                    pos++;
                }
                continue;
            }
        case '!':
            {
                if (pos + 1 < input.size() && input[pos + 1] == '=') {
                    tokens.push_back({"!=",2,Token::BINARY_OPERATOR});
                    pos += 2;
                } else {
                    tokens.push_back({"!",1,Token::UNARY_OPERATOR});
                    pos++;
                }
                continue;
            }
        case '<':
            {
                if (pos + 3 < input.size() && input[pos + 1] == '<' &&
                    input[pos + 2] == '=' && input[pos + 3] == '=') {

                    tokens.push_back({"<<==",4,Token::MOVE});
                    pos += 4;
                } else if (pos + 1 < input.size() && input[pos + 1] == '=') {
                    tokens.push_back({"<=",2,Token::BINARY_OPERATOR});
                    pos += 2;
                } else if (pos + 1 < input.size() && input[pos + 1] == '-') {
                    tokens.push_back({"<-",2,Token::MOVE});
                    pos += 2;
                } else {
                    tokens.push_back({"<",1,Token::BINARY_OPERATOR});
                    pos++;
                }
                continue;
            }
        case '>':
            {
                if (pos + 1 < input.size() && input[pos + 1] == '=') {
                    tokens.push_back({">=",2,Token::BINARY_OPERATOR});
                    pos += 2;
                } else {
                    tokens.push_back({">",1,Token::BINARY_OPERATOR});
                    pos++;
                }
                continue;
            }
        //LOGICAL OP
        case '&':
            {
                if (pos + 1 < input.size() && input[pos + 1] == '&') {
                    tokens.push_back({"&&",2,Token::BINARY_OPERATOR});
                    pos += 2;
                    continue;
                }
                pos++;
                continue;
            }
        case '|':
            {
                if (pos + 1 < input.size() && input[pos + 1] == '|') {
                    tokens.push_back({"||",2,Token::BINARY_OPERATOR});
                    pos += 2;
                    continue;
                }
                pos++;
                continue;
            }
        
        //IS BINARY OP
        case '+':
        {
            if (pos + 1 < input.size() && input[pos + 1] == '=') {
                tokens.push_back({"+=",2,Token::TokenType::BINARY_OPERATOR});
                pos += 2;
            } else {
                tokens.push_back({"+",1,Token::TokenType::BINARY_OPERATOR});
                pos++;
            }
            continue;
        }
        case '-':
        {
            if (pos + 1 < input.size() && input[pos + 1] == '=') {
                tokens.push_back({"-=",2,Token::TokenType::BINARY_OPERATOR});
                pos += 2;
            } else {
                tokens.push_back({"-",1,Token::TokenType::BINARY_OPERATOR});
                pos++;
            }
            continue;
        }
        case '*':
        {
            if (pos + 1 < input.size() && input[pos + 1] == '=') {
                tokens.push_back({"*=",2,Token::TokenType::BINARY_OPERATOR});
                pos += 2;
            } else {
                tokens.push_back({"*",1,Token::TokenType::BINARY_OPERATOR});
                pos++;
            }
            continue;
        }
        case '/':
        {
            if (pos + 1 < input.size() && input[pos + 1] == '=') {
                tokens.push_back({"/=",2,Token::TokenType::BINARY_OPERATOR});
                pos += 2;
            } else {
                tokens.push_back({"/",1,Token::TokenType::BINARY_OPERATOR});
                pos++;
            }
            continue;
        }
        case '%':
        {
            if (pos + 1 < input.size() && input[pos + 1] == '=') {
                tokens.push_back({"%=",2,Token::TokenType::BINARY_OPERATOR});
                pos += 2;
            } else {
                tokens.push_back({"%",1,Token::TokenType::BINARY_OPERATOR});
                pos++;
            }
            continue;
        }
        case '^':
        {
            if (pos + 1 < input.size() && input[pos + 1] == '=') {
                tokens.push_back({"^=",2,Token::TokenType::BINARY_OPERATOR});
                pos += 2;
            } else {
                tokens.push_back({"^",1,Token::TokenType::BINARY_OPERATOR});
                pos++;
            }
            continue;
        }
        case ',':
            tokens.push_back({",",1,Token::TokenType::COMMA});
            pos++;
            continue;

        //SCOPING
        case '{':
            tokens.push_back({"{", 1, Token::OPEN_SCOPE});
            pos++;
            continue;
        case '}':
            tokens.push_back({"}", 1, Token::CLOSE_SCOPE});
            pos++;
            continue;

        //IS STRING
        case '"':
            {
                size_t start = ++pos;
                while (pos < input.size() && input[pos] != '"') pos++;
                tokens.push_back({&input[start],pos-start,Token::TokenType::STRING});
                pos++;
                continue;
            }

        //for functions
        case '.':
            {
                tokens.push_back({".", 1, Token::DOT});
                pos++;
                continue;
            }

        case '[':
            {
                tokens.push_back({"[",1, Token::OPEN_BRACKET});
                pos++;
                continue;
            }
        case ']':
            {
                tokens.push_back({"]",1, Token::CLOSE_BRACKET});
                pos++;
                continue;
            }

        case ':':
            tokens.push_back({":", 1, Token::TokenType::COLON});
            pos++;
            continue;

        }

        
        //END OF SWITCH

        //MULTICHAR
        //is number
        if (isdigit(c)) {
            size_t start = pos;
            while (pos < input.size() && isdigit(input[pos])) pos++;

            if (pos < input.size() && input[pos] == '.') { //IS FLOAT
                pos++;
                while (pos < input.size() && isdigit(input[pos])) pos++;
                if (isalpha(input[pos])) tokens.push_back({"",INT64_MAX,Token::TokenType::null});
                tokens.push_back({&input[start], pos-start, Token::TokenType::FLOAT});
            }
            else {
                if (isalpha(input[pos])) tokens.push_back({"",INT64_MAX,Token::TokenType::null});
                tokens.push_back({&input[start],pos-start, Token::TokenType::INT});
            }

            continue;
        }
        //is identifier
        if (isalpha(c) || c == '_') {
            size_t start = pos;

            while (pos < input.size() && (isalnum(input[pos]) || input[pos] == '_')) pos++;

            //if reserved
            std::string_view word(input.data() + start, pos - start);
            Token::TokenType type = isReserved(word);

            //fast patch - ducttape
            if (type == Token::BINARY_OPERATOR) {
                if (word == "and") tokens.push_back({"&&",2,Token::BINARY_OPERATOR});
                else if (word == "or") tokens.push_back({"||",2,Token::BINARY_OPERATOR});
                else tokens.push_back({&input[start], pos-start, Token::INVALID});
            } else {          
                tokens.push_back({&input[start], pos-start, type});
            }

            continue;
        }

        // Byte não reconhecido por nenhum dos casos acima (não é
        // nenhum dos tokens de um só carácter, não é dígito, não é
        // letra ASCII nem '_'). Isto acontece, por exemplo, com
        // letras acentuadas ou outros bytes não-ASCII fora de uma
        // string ou de um comentário '#'. Sem este caso, 'pos'
        // nunca avançava e o ciclo ficava preso para sempre neste
        // mesmo byte. Em vez disso, emite-se um token inválido de
        // um byte e avança-se, para que o parser rejeite a entrada
        // com um erro em vez do interpretador ficar bloqueado.
        tokens.push_back({&input[pos], 1, Token::TokenType::INVALID});
        pos++;
    }

    tokens.push_back({nullptr,0,Token::TokenType::END_OF_FILE});

    return;

}