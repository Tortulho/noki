#ifndef ASTTYPES
#define ASTTYPES

enum TypeNode {
    PROGRAM,

    BLOCK,

    // Literais
    INT,
    FLOAT,
    STRING,
    BOOL,
    null,

    // Identificadores
    VARIABLE,
    THIS,

    // Expressões
    UNARY_EXPR,
    BINARY_EXPR,

    // FUNC
    FUNCTION_CALL,
    FUNCTION_DECLARATION,
    FUNCTION_TYPE,
    FUNCTION_PARAMETERS,
    FUNCTION_PARAMETER,

    // Instruções
    ASSIGNMENT,
    RETURN,
    IF,
    WHILE,
    FOR,
    CONTINUE,
    BREAK,
    MOVE,

    IMPORT,
    MEMBER_ACCESS,

    OPENPAR,
    CLOSEPAR,

    // vetores
    VECTOR,
    INDEX,

    //MOSTLY FOR CLASSES
    ANYVALUE,
    //CLASSES
    CLASS_DECLARATION,
    CLASS_FIELD_DECLARATION,
    CLASS_BASE_INIT,

    // Tipo declarado de um campo ou parâmetro que é o nome de uma
    // classe Noki (por exemplo, 'Animal : pet'), em vez de um dos
    // tipos primitivos (INT, FLOAT, ...). O nome da classe fica no
    // 3.º filho da declaração do campo (ou em FunctionParameter,
    // para parâmetros), não neste próprio valor.
    CLASSTYPE,

    EXIT,

    INVALID,
};

#endif