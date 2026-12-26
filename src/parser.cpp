#include "parser.hpp"
#include "ast.hpp"
#include "lexer.hpp"
#include <memory>
#include <charconv>
#include <string_view>
#include <stdexcept>

#define current tokens[idx_currentToken]

namespace
{
    // Nó que representa a chamada ao init da classe base.
    // Tem a mesma estrutura de um FUNCTION_CALL: o primeiro filho
    // é o nome e os restantes filhos são os argumentos.
    std::unique_ptr<ASTNode> makeBaseInitNode()
    {
        auto call = ASTNode::ast_newFunctionCall(
            ASTNode::ast_newVar("default")
        );

        call->type = ASTNode::TypeNode::CLASS_BASE_INIT;

        return call;
    }

    // A assinatura de um membro é formada pelos tipos dos parâmetros,
    // por ordem. Nomes e modos (mut, const, normal) não fazem parte dela.
    bool sameParameterTypes(
        const std::vector<FunctionParameter>& left,
        const std::vector<FunctionParameter>& right
    )
    {
        if (left.size() != right.size())
            return false;

        for (size_t i = 0; i < left.size(); ++i)
        {
            if (left[i].getType() != right[i].getType())
                return false;

            // Para parâmetros de tipo de classe, o nome da classe
            // também faz parte da assinatura: 'Animal' e 'Dog' são
            // tipos diferentes, mesmo sendo ambos CLASSTYPE. Nesta
            // fase do parsing os nomes ainda não foram resolvidos,
            // por isso a comparação é pelo texto tal como escrito.
            if (
                left[i].getType() ==
                    ASTNode::TypeNode::CLASSTYPE &&
                left[i].getClassTypeName() !=
                    right[i].getClassTypeName()
            )
            {
                return false;
            }
        }

        return true;
    }
}

std::unique_ptr<ASTNode> Parser::parse() {
    auto program = ASTNode::ast_newProgram();

    while (current.getType() != Token::END_OF_FILE)
    {
        // Ignorar linhas vazias
        while (current.getType() == Token::NEWLINE_or_SEMICOLON) idx_currentToken++;

        if (current.getType() == Token::END_OF_FILE) break;

        auto stmt = parseStatement();

        if (stmt == nullptr) return nullptr;

        program->children.push_back(std::move(stmt));

        // Consumir o separador de instruções
        if (current.getType() == Token::NEWLINE_or_SEMICOLON) idx_currentToken++;
    }

    return program;
}

std::unique_ptr<ASTNode> Parser::parseFuncDecl(bool allowBaseInit)
{
    // Consumir "function".
    idx_currentToken++;

    // Nome da função.
    if (current.getType() != Token::IDENTIFIER)
        return nullptr;

    auto name = ASTNode::ast_newVar(
        current.getString()
    );

    idx_currentToken++;

    if (current.getType() != Token::OPENPAR)
        return nullptr;

    idx_currentToken++;

    std::vector<FunctionParameter> parameters;

    // Função sem argumentos.
    if (current.getType() == Token::CLOSEPAR)
    {
        idx_currentToken++;
    }
    else
    {
        while (true)
        {
            FunctionParameterMode parameterMode =
                FunctionParameterMode::NORMAL;

            ASTNode::TypeNode parameterType =
                ASTNode::TypeNode::ANYVALUE;

            std::string parameterName;

            // Só tem valor quando parameterType é CLASSTYPE: o
            // nome da classe Noki declarada como tipo do parâmetro
            // (por exemplo, 'Animal' em 'func f(Animal : a)'),
            // resolvida mais tarde, no momento em que a classe ou
            // função que declara este parâmetro é processada.
            std::string parameterClassTypeName;

            /*
             * Qualificadores:
             *
             * mut
             * const
             */
            if (current.getType() == Token::MUTABLE)
            {
                parameterMode =
                    FunctionParameterMode::MUT;

                idx_currentToken++;
            }
            else if (current.getType() == Token::CONST)
            {
                parameterMode =
                    FunctionParameterMode::CONST;

                idx_currentToken++;
            }

            /*
             * const: a
             * mut: a
             */
            if (current.getType() == Token::COLON)
            {
                idx_currentToken++;

                if (current.getType() != Token::IDENTIFIER)
                    return nullptr;

                parameterName =
                    std::string(current.getString());

                idx_currentToken++;
            }
            else
            {
                /*
                 * a
                 * int: a
                 * func: callback
                 * mut int: a
                 * const int: a
                 */
                if (current.getType() == Token::FUNCTION)
                {
                    parameterType = ASTNode::TypeNode::FUNCTION_TYPE;
                    idx_currentToken++;

                    if (current.getType() != Token::COLON)
                        return nullptr;

                    idx_currentToken++;

                    if (current.getType() != Token::IDENTIFIER)
                        return nullptr;

                    parameterName = std::string(current.getString());
                    idx_currentToken++;
                }
                else
                {
                if (current.getType() != Token::IDENTIFIER)
                    return nullptr;

                std::string_view first =
                    current.getString();

                idx_currentToken++;

                // Tipo explicitamente declarado.
                if (current.getType() == Token::COLON)
                {
                    if (first == "int")
                        parameterType =
                            ASTNode::TypeNode::INT;
                    else if (first == "float")
                        parameterType =
                            ASTNode::TypeNode::FLOAT;
                    else if (first == "string")
                        parameterType =
                            ASTNode::TypeNode::STRING;
                    else if (first == "bool")
                        parameterType =
                            ASTNode::TypeNode::BOOL;
                    else if (first == "vector")
                        parameterType =
                            ASTNode::TypeNode::VECTOR;
                    else if (first == "any")
                        parameterType =
                            ASTNode::TypeNode::ANYVALUE;
                    else
                    {
                        parameterType =
                            ASTNode::TypeNode::CLASSTYPE;

                        parameterClassTypeName =
                            std::string(first);
                    }

                    idx_currentToken++;

                    if (current.getType() != Token::IDENTIFIER)
                        return nullptr;

                    parameterName =
                        std::string(current.getString());

                    idx_currentToken++;
                }
                else
                {
                    /*
                     * Quando não existe tipo explícito,
                     * o parâmetro é ANYVALUE.
                     */
                    if (
                        parameterMode !=
                        FunctionParameterMode::NORMAL
                    )
                    {
                        return nullptr;
                    }

                    parameterName =
                        std::string(first);
                }
                }
            }

            parameters.emplace_back(
                std::move(parameterName),
                parameterType,
                parameterMode,
                std::move(parameterClassTypeName)
            );

            if (current.getType() == Token::COMMA)
            {
                idx_currentToken++;
                continue;
            }

            if (current.getType() == Token::CLOSEPAR)
            {
                idx_currentToken++;
                break;
            }

            return nullptr;
        }
    }

    // Cláusula opcional do construtor: ': default(argumentos)'.
    std::unique_ptr<ASTNode> baseInit;

    if (current.getType() == Token::COLON)
    {
        if (!allowBaseInit)
        {
            throw std::runtime_error(
                "SYNTAX ERROR: The 'default' initializer is only "
                "allowed in 'init' of a class."
            );
        }

        idx_currentToken++;

        if (
            current.getType() != Token::IDENTIFIER ||
            current.getString() != "default"
        )
        {
            throw std::runtime_error(
                "SYNTAX ERROR: Expected 'default(...)' "
                "after ':' in init declaration."
            );
        }

        idx_currentToken++;

        if (current.getType() != Token::OPENPAR)
        {
            throw std::runtime_error(
                "SYNTAX ERROR: Expected '(' after 'default'."
            );
        }

        idx_currentToken++;

        baseInit = makeBaseInitNode();

        if (current.getType() == Token::CLOSEPAR)
        {
            idx_currentToken++;
        }
        else
        {
            while (true)
            {
                auto argument = parseAssignment();

                if (argument == nullptr)
                    return nullptr;

                baseInit->children.push_back(
                    std::move(argument)
                );

                if (current.getType() == Token::COMMA)
                {
                    idx_currentToken++;
                    continue;
                }

                if (current.getType() == Token::CLOSEPAR)
                {
                    idx_currentToken++;
                    break;
                }

                return nullptr;
            }
        }
    }

    // Permitir a chaveta de abertura na linha seguinte.
    while (current.getType() == Token::NEWLINE_or_SEMICOLON)
    {
        idx_currentToken++;
    }

    // Corpo.
    auto body = parseBlock();

    if (body == nullptr)
        return nullptr;

    // A chamada à base é sempre a primeira instrução do init.
    if (baseInit != nullptr)
    {
        body->children.insert(
            body->children.begin(),
            std::move(baseInit)
        );
    }

    return ASTNode::ast_newFunctionDeclaration(
        std::move(name),
        std::move(parameters),
        std::move(body)
    );
}

std::unique_ptr<ASTNode> Parser::parseClassDecl()
{
    // Consumir "class".
    idx_currentToken++;

    // Nome da classe.
    if (current.getType() != Token::IDENTIFIER)
        return nullptr;

    const std::string className(
        current.getString()
    );

    auto name =
        ASTNode::ast_newVar(current.getString());

    idx_currentToken++;

    // Classe base opcional: class Derivada : Base
    std::string_view baseName;

    if (current.getType() == Token::COLON)
    {
        idx_currentToken++;

        if (current.getType() != Token::IDENTIFIER)
        {
            throw std::runtime_error(
                "SYNTAX ERROR (CLASS DECLARATION): "
                "Expected a base class name after ':'."
            );
        }

        baseName = current.getString();

        if (baseName == className)
        {
            throw std::runtime_error(
                "SYNTAX ERROR (CLASS DECLARATION): "
                "A class cannot inherit from itself."
            );
        }

        idx_currentToken++;

        if (current.getType() == Token::DOT)
        {
            throw std::runtime_error(
                "SYNTAX ERROR (CLASS DECLARATION): "
                "Qualified base class names are not supported."
            );
        }
    }

    const bool hasBase = !baseName.empty();

    // Permitir a chaveta de abertura na linha seguinte.
    while (current.getType() == Token::NEWLINE_or_SEMICOLON)
    {
        idx_currentToken++;
    }

    // Abertura do corpo.
    if (current.getType() != Token::OPEN_SCOPE)
        return nullptr;

    idx_currentToken++;

    auto declaration =
        ASTNode::ast_newClassDeclaration(
            std::move(name)
        );

    // A classe base é guardada em as. Sem base, as continua nulo.
    if (hasBase)
    {
        declaration->as = baseName;
    }

    // Indica se a classe já declarou algum init.
    bool hasInit = false;

    // Por omissão, os membros são públicos.
    ASTNode::AccessModifier currentAccess =
        ASTNode::AccessModifier::PUBLIC;

    auto memberNameExists =
        [&declaration](std::string_view name) -> bool
    {
        for (const auto& child : declaration->children)
        {
            if (
                child == nullptr ||
                child->children.empty() ||
                child->children[0] == nullptr
            )
            {
                continue;
            }

            if (
                child->type !=
                    ASTNode::TypeNode::CLASS_FIELD_DECLARATION &&
                child->type !=
                    ASTNode::TypeNode::FUNCTION_DECLARATION &&
                child->type !=
                    ASTNode::TypeNode::CLASS_DECLARATION
            )
            {
                continue;
            }

            if (
                child->children[0]->getType() !=
                ASTNode::TypeNode::VARIABLE
            )
            {
                continue;
            }

            if (child->children[0]->getString() == name)
                return true;
        }

        return false;
    };

    while (true)
    {
        // Ignorar linhas vazias e separadores.
        while (
            current.getType() ==
            Token::NEWLINE_or_SEMICOLON
        )
        {
            idx_currentToken++;
        }

        // Fim da declaração da classe.
        if (current.getType() == Token::CLOSE_SCOPE)
        {
            idx_currentToken++;

            // Uma classe derivada sem init recebe um init sem
            // parâmetros que apenas inicializa a classe base.
            if (hasBase && !hasInit)
            {
                auto implicitBody = ASTNode::ast_newBlock();

                implicitBody->children.push_back(
                    makeBaseInitNode()
                );

                auto implicitInit =
                    ASTNode::ast_newFunctionDeclaration(
                        ASTNode::ast_newVar("init"),
                        std::vector<FunctionParameter>(),
                        std::move(implicitBody)
                    );

                implicitInit->accessModifier =
                    ASTNode::AccessModifier::PUBLIC;

                declaration->children.push_back(
                    std::move(implicitInit)
                );
            }

            return declaration;
        }

        if (current.getType() == Token::END_OF_FILE)
            return nullptr;

        // Modificadores de acesso.
        if (
            current.getType() == Token::PUBLIC ||
            current.getType() == Token::PRIVATE ||
            current.getType() == Token::PROTECTED
        )
        {
            auto accessToken = current.getType();

            idx_currentToken++;

            if (current.getType() != Token::COLON)
                return nullptr;

            idx_currentToken++;

            switch (accessToken)
            {
            case Token::PUBLIC:
                currentAccess =
                    ASTNode::AccessModifier::PUBLIC;
                break;

            case Token::PRIVATE:
                currentAccess =
                    ASTNode::AccessModifier::PRIVATE;
                break;

            case Token::PROTECTED:
                currentAccess =
                    ASTNode::AccessModifier::PROTECTED;
                break;

            default:
                throw std::runtime_error(
                    "SYNTAX ERROR (CLASS DECLARATION): "
                    "Invalid specifier inside class declaration."
                );
            }

            continue;
        }

        // Declaração de uma classe aninhada.
        if (current.getType() == Token::CLASS)
        {
            auto nestedClass = parseClassDecl();

            if (
                nestedClass == nullptr ||
                nestedClass->children.empty() ||
                nestedClass->children[0] == nullptr ||
                nestedClass->children[0]->getType() !=
                    ASTNode::TypeNode::VARIABLE
            )
            {
                return nullptr;
            }

            const std::string_view nestedName =
                nestedClass->children[0]->getString();

            if (memberNameExists(nestedName))
            {
                throw std::runtime_error(
                    "SYNTAX ERROR (CLASS DECLARATION): "
                    "Duplicated member names at class declaration."
                );
            }

            nestedClass->accessModifier = currentAccess;

            declaration->children.push_back(
                std::move(nestedClass)
            );

            continue;
        }

        // Declaração de método da classe. Quando 'func' é seguido
        // diretamente por ':', trata-se de um campo do tipo função.
        const bool functionField =
            current.getType() == Token::FUNCTION &&
            idx_currentToken + 1 < tokens.size() &&
            tokens[idx_currentToken + 1].getType() == Token::COLON;

        if (
            current.getType() == Token::FUNCTION &&
            !functionField
        )
        {
            auto method = parseFuncDecl(true);

            if (method == nullptr)
                return nullptr;

            if (
                method->children.empty() ||
                method->children[0] == nullptr ||
                method->children[0]->getType() !=
                    ASTNode::TypeNode::VARIABLE
            )
            {
                return nullptr;
            }

            const std::string methodName(
                method->children[0]->getString()
            );

            // A única declaração válida de construtor é init.
            if (methodName == className)
            {
                throw std::runtime_error(
                    "SYNTAX ERROR (CLASS DECLARATION): "
                    "Constructors must be declared as 'func init(...)'."
                );
            }

            // A cláusula ': default(...)' é guardada como a primeira
            // instrução do corpo (ver parseFuncDecl).
            const bool hasBaseInitClause =
                method->children.size() == 2 &&
                method->children[1] != nullptr &&
                !method->children[1]->children.empty() &&
                method->children[1]->children[0] != nullptr &&
                method->children[1]->children[0]->getType() ==
                    ASTNode::TypeNode::CLASS_BASE_INIT;

            if (hasBaseInitClause && methodName != "init")
            {
                throw std::runtime_error(
                    "SYNTAX ERROR (CLASS DECLARATION): "
                    "The 'default' initializer is only "
                    "allowed in 'init'."
                );
            }

            if (methodName == "init")
            {
                if (hasBaseInitClause && !hasBase)
                {
                    throw std::runtime_error(
                        "SYNTAX ERROR (CLASS DECLARATION): "
                        "The 'default' initializer requires "
                        "a base class."
                    );
                }

                // Numa classe derivada, todo o init começa por
                // uma chamada ao init da base, explícita ou implícita.
                if (hasBase && !hasBaseInitClause)
                {
                    method->children[1]->children.insert(
                        method->children[1]->children.begin(),
                        makeBaseInitNode()
                    );
                }

                hasInit = true;

                const auto* newParameterStorage =
                    std::get_if<
                        std::unique_ptr<
                            std::vector<FunctionParameter>
                        >
                    >(&method->as);

                if (
                    newParameterStorage == nullptr ||
                    !*newParameterStorage
                )
                {
                    throw std::runtime_error(
                        "SYNTAX ERROR: Invalid init parameter declaration."
                    );
                }

                const auto& newParameters =
                    **newParameterStorage;

                // Todos os parâmetros de init são passados por valor.
                // MUT não é permitido.
                for (const FunctionParameter& parameter : newParameters)
                {
                    if (
                        parameter.getMode() ==
                        FunctionParameterMode::MUT
                    )
                    {
                        throw std::runtime_error(
                            "SYNTAX ERROR: "
                            "Noki init parameters cannot use mut."
                        );
                    }
                }

                // Verificar sobrecargas init anteriores.
                for (const auto& existing : declaration->children)
                {
                    if (
                        existing == nullptr ||
                        existing->children.empty() ||
                        existing->children[0] == nullptr ||
                        existing->children[0]->getType() !=
                            ASTNode::TypeNode::VARIABLE ||
                        existing->children[0]->getString() != "init"
                    )
                    {
                        continue;
                    }

                    // Não permitir colisões com campos ou classes.
                    if (
                        existing->getType() !=
                        ASTNode::TypeNode::FUNCTION_DECLARATION
                    )
                    {
                        throw std::runtime_error(
                            "SYNTAX ERROR (CLASS DECLARATION): "
                            "Duplicated member names at class declaration."
                        );
                    }

                    const auto* existingParameterStorage =
                        std::get_if<
                            std::unique_ptr<
                                std::vector<FunctionParameter>
                            >
                        >(&existing->as);

                    if (
                        existingParameterStorage == nullptr ||
                        !*existingParameterStorage
                    )
                    {
                        throw std::runtime_error(
                            "SYNTAX ERROR: Invalid existing init declaration."
                        );
                    }

                    const auto& existingParameters =
                        **existingParameterStorage;

                    // Diferentes quantidades de parâmetros:
                    // sobrecargas permitidas.
                    if (
                        existingParameters.size() !=
                        newParameters.size()
                    )
                    {
                        continue;
                    }

                    bool sameSignature = true;

                    for (
                        size_t i = 0;
                        i < newParameters.size();
                        ++i
                    )
                    {
                        // Os nomes e qualificadores não fazem
                        // parte da assinatura do init.
                        if (
                            existingParameters[i].getType() !=
                            newParameters[i].getType()
                        )
                        {
                            sameSignature = false;
                            break;
                        }
                    }

                    if (sameSignature)
                    {
                        throw std::runtime_error(
                            "SYNTAX ERROR (CLASS DECLARATION): "
                            "Duplicate init signature."
                        );
                    }
                }
            }
            else
            {
                // Métodos normais podem ser sobrecarregados por tipos
                // de parâmetros. Campos e classes com o mesmo nome
                // continuam proibidos, e uma assinatura repetida é erro.
                const auto* methodParameterStorage =
                    std::get_if<
                        std::unique_ptr<
                            std::vector<FunctionParameter>
                        >
                    >(&method->as);

                if (
                    methodParameterStorage == nullptr ||
                    !*methodParameterStorage
                )
                {
                    throw std::runtime_error(
                        "SYNTAX ERROR: Invalid method parameter declaration."
                    );
                }

                const auto& methodParameters =
                    **methodParameterStorage;

                for (const auto& existing : declaration->children)
                {
                    if (
                        existing == nullptr ||
                        existing->children.empty() ||
                        existing->children[0] == nullptr ||
                        existing->children[0]->getType() !=
                            ASTNode::TypeNode::VARIABLE ||
                        existing->children[0]->getString() != methodName
                    )
                    {
                        continue;
                    }

                    if (
                        existing->getType() !=
                        ASTNode::TypeNode::FUNCTION_DECLARATION
                    )
                    {
                        throw std::runtime_error(
                            "SYNTAX ERROR (CLASS DECLARATION): "
                            "Duplicated member names at class declaration."
                        );
                    }

                    const auto* existingParameterStorage =
                        std::get_if<
                            std::unique_ptr<
                                std::vector<FunctionParameter>
                            >
                        >(&existing->as);

                    if (
                        existingParameterStorage == nullptr ||
                        !*existingParameterStorage
                    )
                    {
                        throw std::runtime_error(
                            "SYNTAX ERROR: Invalid existing method declaration."
                        );
                    }

                    if (
                        sameParameterTypes(
                            **existingParameterStorage,
                            methodParameters
                        )
                    )
                    {
                        throw std::runtime_error(
                            "SYNTAX ERROR (CLASS DECLARATION): "
                            "Duplicate method signature."
                        );
                    }
                }
            }

            method->accessModifier = currentAccess;

            declaration->children.push_back(
                std::move(method)
            );

            continue;
        }

        // Tipo do campo. 'func' é uma keyword, enquanto os restantes
        // tipos declarados usam identificadores.
        ASTNode::TypeNode fieldType = ASTNode::TypeNode::INVALID;
        std::string_view typeName;

        if (current.getType() == Token::FUNCTION)
        {
            fieldType = ASTNode::TypeNode::FUNCTION_TYPE;
            idx_currentToken++;
        }
        else
        {
            if (current.getType() != Token::IDENTIFIER)
                return nullptr;

            typeName = current.getString();
            idx_currentToken++;
        }

        if (current.getType() != Token::COLON)
            return nullptr;

        idx_currentToken++;

        // Nome do campo.
        if (current.getType() != Token::IDENTIFIER)
            return nullptr;

        std::string_view fieldName =
            current.getString();

        auto fieldNameNode =
            ASTNode::ast_newVar(fieldName);

        idx_currentToken++;

        // Resolver o tipo declarado quando não é 'func'.
        // Só tem valor quando fieldType é CLASSTYPE: o tipo não é
        // nenhum dos primitivos reconhecidos, por isso é o nome de
        // uma classe Noki (por exemplo, 'Animal' em 'Animal : pet'),
        // resolvida mais tarde, quando a classe é declarada.
        std::string_view classTypeName;

        if (fieldType != ASTNode::TypeNode::FUNCTION_TYPE)
        {
            if (typeName == "int")
                fieldType = ASTNode::TypeNode::INT;
            else if (typeName == "float")
                fieldType = ASTNode::TypeNode::FLOAT;
            else if (typeName == "bool")
                fieldType = ASTNode::TypeNode::BOOL;
            else if (typeName == "string")
                fieldType = ASTNode::TypeNode::STRING;
            else if (typeName == "vector")
                fieldType = ASTNode::TypeNode::VECTOR;
            else if (typeName == "any")
                fieldType = ASTNode::TypeNode::ANYVALUE;
            else
            {
                fieldType = ASTNode::TypeNode::CLASSTYPE;
                classTypeName = typeName;
            }
        }

        // Rejeitar nomes duplicados entre campos, métodos
        // e classes aninhadas.
        if (memberNameExists(fieldName))
        {
            throw std::runtime_error(
                "SYNTAX ERROR (CLASS DECLARATION): "
                "Duplicated member names at class declaration."
            );
        }

        // Valor inicial explícito ou predefinido.
        std::unique_ptr<ASTNode> defaultValue;

        if (current.getType() == Token::TokenType::EQUAL)
        {
            idx_currentToken++;

            defaultValue = parseAssignment();

            if (defaultValue == nullptr)
                return nullptr;
        }
        else
        {
            switch (fieldType)
            {
            case ASTNode::TypeNode::INT:
            case ASTNode::TypeNode::ANYVALUE:
                defaultValue =
                    ASTNode::ast_newInt(0);
                break;

            case ASTNode::TypeNode::FLOAT:
                defaultValue =
                    ASTNode::ast_newFloat(0.0);
                break;

            case ASTNode::TypeNode::BOOL:
                defaultValue =
                    ASTNode::ast_newBool(false);
                break;

            case ASTNode::TypeNode::STRING:
                defaultValue =
                    ASTNode::ast_newString("");
                break;

            case ASTNode::TypeNode::VECTOR:
                defaultValue =
                    ASTNode::ast_newVector();
                break;

            case ASTNode::TypeNode::CLASSTYPE:
            case ASTNode::TypeNode::FUNCTION_TYPE:
                // Referências a objetos e funções começam a null.
                defaultValue =
                    ASTNode::ast_newNULL();
                break;

            default:
                return nullptr;
            }
        }

        // Criar o campo com o modificador de acesso atual.
        auto field =
            ASTNode::ast_newClassFieldDeclaration(
                fieldType,
                std::move(fieldNameNode),
                std::move(defaultValue),
                currentAccess,
                classTypeName
            );

        declaration->children.push_back(
            std::move(field)
        );
    }
}

std::unique_ptr<ASTNode> Parser::parseStatement() {

    if (current.getType() == (Token::TokenType::null)) return ASTNode::ast_newNULL();
    if (current.getType() == Token::OPEN_SCOPE) return parseBlock();
    if (current.getType() == Token::IF) return parseIf();
    if (current.getType() == Token::WHILE) return parseWhile();
    if (current.getType() == Token::FOR) return parseFor();
    if (current.getType() == Token::IMPORT) return parseImport();
    if (current.getType() == Token::FUNCTION) return parseFuncDecl();
    if (current.getType() == Token::CLASS) return parseClassDecl();

    if (current.getType() == Token::BREAK) {
        idx_currentToken++;
        auto node = std::make_unique<ASTNode>();
        node->type = ASTNode::TypeNode::BREAK;
        return node;
    }

    if (current.getType() == Token::CONTINUE) {
        idx_currentToken++;
        auto node = std::make_unique<ASTNode>();
        node->type = ASTNode::TypeNode::CONTINUE;
        return node;
    }

    if (current.getType() == Token::RETURN)
    {
        idx_currentToken++;

        auto node = std::make_unique<ASTNode>();
        node->type = ASTNode::TypeNode::RETURN;

        // return sem expressão
        if (current.getType() == Token::NEWLINE_or_SEMICOLON ||
            current.getType() == Token::CLOSE_SCOPE ||
            current.getType() == Token::END_OF_FILE)
        {
            return node;
        }

        // return com expressão
        auto expression = parseAssignment();

        if (expression == nullptr)
            return nullptr;

        node->children.push_back(
            std::move(expression)
        );

        return node;
    }

    if (current.getType() == Token::EXIT) {
        idx_currentToken++;

        auto node = std::make_unique<ASTNode>();
        node->type = ASTNode::TypeNode::EXIT;

        return node;
    }

    return parseAssignment();

}

std::unique_ptr<ASTNode> Parser::parseMemberAccess()
{
    std::unique_ptr<ASTNode> left = parsePrimary();

    if (left == nullptr) return nullptr;

    while (true)
    {
        // Member access: object.member
        if (current.getType() == Token::DOT)
        {
            idx_currentToken++;

            if (current.getType() != Token::IDENTIFIER)
                return nullptr;

            auto member = ASTNode::ast_newVar(current.getString());

            idx_currentToken++;

            left = ASTNode::ast_newMemberAccess(
                std::move(left),
                std::move(member)
            );

            continue;
        }

        // Function call: expression(...)
        if (current.getType() == Token::OPENPAR)
        {
            idx_currentToken++;

            auto call = ASTNode::ast_newFunctionCall(
                std::move(left)
            );

            if (current.getType() == Token::CLOSEPAR)
            {
                idx_currentToken++;
                left = std::move(call);
                continue;
            }

            while (true)
            {
                auto arg = parseAssignment();

                if (arg == nullptr)
                    return nullptr;

                call->children.push_back(std::move(arg));

                if (current.getType() == Token::COMMA)
                {
                    idx_currentToken++;
                    continue;
                }

                if (current.getType() == Token::CLOSEPAR)
                {
                    idx_currentToken++;
                    left = std::move(call);
                    break;
                }

                return nullptr;
            }

            continue;
        }

        // Index: expression[index]
        if (current.getType() == Token::OPEN_BRACKET)
        {
            idx_currentToken++;

            auto index = parseAssignment();

            if (index == nullptr)
                return nullptr;

            if (current.getType() != Token::CLOSE_BRACKET)
                return nullptr;

            idx_currentToken++;

            left = ASTNode::ast_newIndex(
                std::move(left),
                std::move(index)
            );

            continue;
        }

        break;
    }

    return left;
}

std::unique_ptr<ASTNode> Parser::parseIf()
{
    // consumir "if" / "elif"
    idx_currentToken++;

    auto condition = parseAssignment();
    if (condition == nullptr) return nullptr;

    auto trueBlock = parseBlock();
    if (trueBlock == nullptr) return nullptr;

    while (current.getType() == Token::NEWLINE_or_SEMICOLON)
        idx_currentToken++;

    //existe elif?
    if (current.getType() == Token::ELIF)
    {
        auto falseBlock = parseIf();
        if (falseBlock == nullptr) return nullptr;

        return ASTNode::ast_newIf(
            std::move(condition),
            std::move(trueBlock),
            std::move(falseBlock)
        );
    }

    // existe else?
    if (current.getType() == Token::ELSE)
    {
        idx_currentToken++; // consumir else

        auto falseBlock = parseBlock();
        if (falseBlock == nullptr) return nullptr;

        return ASTNode::ast_newIf(
            std::move(condition),
            std::move(trueBlock),
            std::move(falseBlock));
    }

    // if sem else
    return ASTNode::ast_newIf(
        std::move(condition),
        std::move(trueBlock),
        nullptr);
}

std::unique_ptr<ASTNode> Parser::parseWhile()
{
    // consumir while
    idx_currentToken++;

    auto condition = parseAssignment();

    if (condition == nullptr) return nullptr;

    auto block = parseBlock();

    if (block == nullptr) return nullptr;

    return ASTNode::ast_newWhile(
        std::move(condition),
        std::move(block));
}

std::unique_ptr<ASTNode> Parser::parseFor()
{
    // for variable in iterable { ... }
    idx_currentToken++; // consumir for

    if (current.getType() != Token::IDENTIFIER)
        return nullptr;

    auto variable = ASTNode::ast_newVar(current.getString());
    idx_currentToken++;

    if (current.getType() != Token::IN)
        return nullptr;

    idx_currentToken++; // consumir in

    auto iterable = parseAssignment();

    if (iterable == nullptr)
        return nullptr;

    // Permitir a chaveta de abertura na linha seguinte.
    while (current.getType() == Token::NEWLINE_or_SEMICOLON)
        idx_currentToken++;

    auto block = parseBlock();

    if (block == nullptr)
        return nullptr;

    return ASTNode::ast_newFor(
        std::move(variable),
        std::move(iterable),
        std::move(block)
    );
}

std::unique_ptr<ASTNode> Parser::parseBlock()
{
    if (current.getType() != Token::OPEN_SCOPE) return nullptr;

    idx_currentToken++; // consumir {

    auto block = ASTNode::ast_newBlock();

    while (true)
    {
        // Ignorar linhas vazias/separadores
        while (current.getType() == Token::NEWLINE_or_SEMICOLON)
            idx_currentToken++;

        if (current.getType() == Token::CLOSE_SCOPE)
            break;

        if (current.getType() == Token::END_OF_FILE)
            return nullptr;

        auto statement = parseStatement();

        if (statement == nullptr)
            return nullptr;

        block->children.push_back(std::move(statement));
    }

    idx_currentToken++; // consumir }

    return block;
}

std::unique_ptr<ASTNode> Parser::parseAssignment()
{
    std::unique_ptr<ASTNode> left = parseComp();

    if (left == nullptr)
        return nullptr;

    // atribuição normal
    if (current.getType() == Token::TokenType::EQUAL)
    {
        idx_currentToken++;

        std::unique_ptr<ASTNode> value = parseAssignment();

        if (value == nullptr)
            return nullptr;

        return ASTNode::ast_newAssignment(
            std::move(left),
            std::move(value)
        );
    }

    if (current.getType() == Token::TokenType::MOVE)
    {
        idx_currentToken++;

        std::unique_ptr<ASTNode> value = parseAssignment();

        if (value == nullptr) return nullptr;

        return ASTNode::ast_newMove(
            std::move(left),
            std::move(value)
        );
    }

    //patch de fita adesiva
    // atribuição composta
    if (current.getType() == Token::TokenType::BINARY_OPERATOR)
    {
        std::string_view op = current.getString();

        ASTNode::TypeOp binaryOp = ASTNode::TypeOp::NONE;

        if (op == "+=")
            binaryOp = ASTNode::TypeOp::ADD;
        else if (op == "-=")
            binaryOp = ASTNode::TypeOp::SUB;
        else if (op == "*=")
            binaryOp = ASTNode::TypeOp::MUL;
        else if (op == "/=")
            binaryOp = ASTNode::TypeOp::DIV;
        else if (op == "%=")
            binaryOp = ASTNode::TypeOp::MOD;
        else if (op == "^=")
            binaryOp = ASTNode::TypeOp::POW;

        if (binaryOp != ASTNode::TypeOp::NONE)
        {
            auto leftCopy = ASTNode::ast_clone(*left);

            idx_currentToken++;

            std::unique_ptr<ASTNode> value =
                parseAssignment();

            if (value == nullptr)
                return nullptr;

            auto expression =
                ASTNode::ast_newBinary(
                    binaryOp,
                    std::move(leftCopy),
                    std::move(value)
                );

            return ASTNode::ast_newAssignment(
                std::move(left),
                std::move(expression)
            );
        }
    }

    return left;
}

std::unique_ptr<ASTNode> Parser::parseComp()
{
    std::vector<std::unique_ptr<ASTNode>> operands;
    std::vector<ASTNode::TypeOp> operators;

    auto first = parseTerm();

    if (first == nullptr)
        return nullptr;

    operands.push_back(std::move(first));

    while (true)
    {
        ASTNode::TypeOp op = getASTop(current);

        if (op != ASTNode::EQUAL &&
            op != ASTNode::NOT_EQUAL &&
            op != ASTNode::LESS &&
            op != ASTNode::LESS_EQUAL &&
            op != ASTNode::GREATER &&
            op != ASTNode::GREATER_EQUAL &&
            op != ASTNode::IN &&
            op != ASTNode::AND &&
            op != ASTNode::OR)
        {
            break;
        }

        idx_currentToken++;

        auto right = parseTerm();

        if (right == nullptr)
            return nullptr;

        operators.push_back(op);
        operands.push_back(std::move(right));
    }

    /*
     * Comparações e pertença:
     * == != < <= > >= in
     */
    for (size_t i = 0; i < operators.size();)
    {
        ASTNode::TypeOp op = operators[i];

        if (op == ASTNode::EQUAL ||
            op == ASTNode::NOT_EQUAL ||
            op == ASTNode::LESS ||
            op == ASTNode::LESS_EQUAL ||
            op == ASTNode::GREATER ||
            op == ASTNode::GREATER_EQUAL ||
            op == ASTNode::IN)
        {
            operands[i] =
                ASTNode::ast_newBinary(
                    op,
                    std::move(operands[i]),
                    std::move(operands[i + 1])
                );

            operands.erase(
                operands.begin() + i + 1
            );

            operators.erase(
                operators.begin() + i
            );

            continue;
        }

        ++i;
    }

    /*
     * AND:
     * && tem precedência superior a ||
     */
    for (size_t i = 0; i < operators.size();)
    {
        if (operators[i] == ASTNode::AND)
        {
            operands[i] =
                ASTNode::ast_newBinary(
                    ASTNode::AND,
                    std::move(operands[i]),
                    std::move(operands[i + 1])
                );

            operands.erase(
                operands.begin() + i + 1
            );

            operators.erase(
                operators.begin() + i
            );

            continue;
        }

        ++i;
    }

    /*
     * OR:
     * ||
     */
    for (size_t i = 0; i < operators.size();)
    {
        if (operators[i] == ASTNode::OR)
        {
            operands[i] =
                ASTNode::ast_newBinary(
                    ASTNode::OR,
                    std::move(operands[i]),
                    std::move(operands[i + 1])
                );

            operands.erase(
                operands.begin() + i + 1
            );

            operators.erase(
                operators.begin() + i
            );

            continue;
        }

        ++i;
    }

    return std::move(operands[0]);
}



std::unique_ptr<ASTNode> Parser::parseTerm()
{
    std::unique_ptr<ASTNode> left = parseFactor();
    if (left == nullptr) return nullptr;

    //temos um binary
    while (getASTop(current) == ASTNode::ADD || getASTop(current) == ASTNode::SUB) {

        ASTNode::TypeOp op = getASTop(current);
        idx_currentToken++;
        std::unique_ptr<ASTNode> right = parseFactor();
        if (right == nullptr) return nullptr;

        left = ASTNode::ast_newBinary(op,std::move(left),std::move(right));
    }

    return left;
}

std::unique_ptr<ASTNode> Parser::parseFactor()
{
    std::unique_ptr<ASTNode> left = parsePower();
    if (left == nullptr) return nullptr;

    //temos um binary
    while (getASTop(current) == ASTNode::MUL || getASTop(current) == ASTNode::DIV || 
           getASTop(current) == ASTNode::MOD) {

        ASTNode::TypeOp op = getASTop(current);
        idx_currentToken++;
        std::unique_ptr<ASTNode> right = parsePower();
        if (right == nullptr) return nullptr;

        left = ASTNode::ast_newBinary(op,std::move(left),std::move(right));
    }

    return left;
}

std::unique_ptr<ASTNode> Parser::parsePower()
{
    std::unique_ptr<ASTNode> left = parseUnary();
    if (left == nullptr) return nullptr;

    //temos um binary
    while (getASTop(current) == ASTNode::POW) {

        //ASTNode::TypeOp op = getASTop(current);
        idx_currentToken++;
        std::unique_ptr<ASTNode> right = parseUnary();

        left = ASTNode::ast_newBinary(ASTNode::POW,std::move(left),std::move(right));
    }

    return left;
}

std::unique_ptr<ASTNode> Parser::parseUnary()
{
    if (current.getType() == Token::BINARY_OPERATOR ||
        current.getType() == Token::UNARY_OPERATOR)
    {
        std::string_view str = current.getString();

        if (str == "+" || str == "-")
        {
            ASTNode::TypeOp op =
                (str == "+")
                ? ASTNode::POSITIVE
                : ASTNode::NEGATIVE;

            idx_currentToken++;

            auto operand = parseUnary();

            if (operand == nullptr) return nullptr;

            return ASTNode::ast_newUnary(
                op,
                std::move(operand)
            );
        }

        if (str == "!")
        {
            idx_currentToken++;

            auto operand = parseUnary();

            if (operand == nullptr) return nullptr;

            return ASTNode::ast_newUnary(
                ASTNode::NEGATIVE,
                std::move(operand)
            );
        }
    }

    return parseMemberAccess();
}

std::unique_ptr<ASTNode> Parser::parseImport()
{
    idx_currentToken++;

    if (current.getType() != Token::IDENTIFIER)
        return nullptr;

    std::string_view name = current.getString();

    idx_currentToken++;

    return ASTNode::ast_newImport(name);
}

std::unique_ptr<ASTNode> Parser::parsePrimary()
{
    std::string_view str = current.getString();

    switch (current.getType())
    {
    case Token::INT:
    {
        idx_currentToken++;

        int64_t num;

        auto result = std::from_chars(
            str.data(),
            str.data() + str.size(),
            num,
            10
        );

        if (result.ec == std::errc())
            return ASTNode::ast_newInt(num);

        return nullptr;
    }

    case Token::FLOAT:
    {
        idx_currentToken++;

        double num;

        auto result = std::from_chars(
            str.data(),
            str.data() + str.size(),
            num
        );

        if (result.ec == std::errc())
            return ASTNode::ast_newFloat(num);

        return nullptr;
    }

    case Token::BOOL:
        idx_currentToken++;

        if (str == "true")
            return ASTNode::ast_newBool(true);

        return ASTNode::ast_newBool(false);

    case Token::STRING:
        idx_currentToken++;
        return ASTNode::ast_newString(str);

    default:
        break;
    }

    if (current.getType() == Token::null)
    {
        idx_currentToken++;
        return ASTNode::ast_newNULL();
    }

    if (current.getType() == Token::THIS)
    {
        idx_currentToken++;
        return ASTNode::ast_newThis();
    }

    if (current.getType() == Token::OPENPAR)
    {
        idx_currentToken++;

        std::unique_ptr<ASTNode> node =
            parseAssignment();

        if (current.getType() == Token::CLOSEPAR)
        {
            idx_currentToken++;
            return node;
        }

        return nullptr;
    }

    if (current.getType() == Token::IDENTIFIER)
    {
        idx_currentToken++;
        return ASTNode::ast_newVar(str);
    }

    if (current.getType() == Token::OPEN_BRACKET)
    {
        idx_currentToken++;
        return parseVector();
    }

    return nullptr;
}

std::unique_ptr<ASTNode> Parser::parseVector()
{
    auto vector = ASTNode::ast_newVector();

    if (current.getType() == Token::CLOSE_BRACKET)
    {
        idx_currentToken++; // ]
        return vector;
    }

    while (true)
    {
        auto element = parseAssignment();

        if (element == nullptr) return nullptr;

        vector->children.push_back(std::move(element));

        if (current.getType() == Token::COMMA)
        {
            idx_currentToken++;
            continue;
        }

        if (current.getType() == Token::CLOSE_BRACKET)
        {
            idx_currentToken++; // ]
            return vector;
        }

        return nullptr;
    }
}

ASTNode::TypeOp Parser::getASTop(Token& token) {

    if (token.getType() == Token::TokenType::IN)
        return ASTNode::TypeOp::IN;

    if (token.getType() == Token::TokenType::BINARY_OPERATOR) {

        std::string_view strcut = token.getString();
        if (strcut == "+") {
            return ASTNode::TypeOp::ADD;
        }
        if (strcut == "-") {
            return ASTNode::TypeOp::SUB;
        }
        if (strcut == "*") {
            return ASTNode::TypeOp::MUL;
        }
        if (strcut == "/") {
            return ASTNode::TypeOp::DIV;
        }
        if (strcut == "%") {
            return ASTNode::TypeOp::MOD;
        }
        if (strcut == "^") {
            return ASTNode::TypeOp::POW;
        }
        if (strcut == "!")
            return ASTNode::TypeOp::NEGATIVE;
        if (strcut == "==")
            return ASTNode::TypeOp::EQUAL;
        if (strcut == "!=")
            return ASTNode::TypeOp::NOT_EQUAL;
        if (strcut == "<")
            return ASTNode::TypeOp::LESS;
        if (strcut == "<=")
            return ASTNode::TypeOp::LESS_EQUAL;
        if (strcut == ">")
            return ASTNode::TypeOp::GREATER;
        if (strcut == ">=")
            return ASTNode::TypeOp::GREATER_EQUAL;
        if (strcut == "&&")
            return ASTNode::TypeOp::AND;
        if (strcut == "||")
            return ASTNode::TypeOp::OR;
        return ASTNode::TypeOp::NONE;
        //TODO: IMPLEMENTAR +COMPS AQUI

    } else if (token.getType() == Token::TokenType::UNARY_OPERATOR) {
        std::string_view strcut = token.getString();
        if (strcut == "+") {
            return ASTNode::TypeOp::POSITIVE;
        }
        if (strcut == "-") {
            return ASTNode::TypeOp::NEGATIVE;
        }
        if (strcut == "!") {
            return ASTNode::TypeOp::NEGATIVE;
        }
        std::cout << "ERROR: Invalid unary operator.\n";

        return ASTNode::TypeOp::NONE;
    }
    return ASTNode::TypeOp::NONE;

}
