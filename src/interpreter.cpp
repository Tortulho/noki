#include "runtimeval.hpp"
#include "runtime.hpp"
#include "ast.hpp"
#include "asttypes.hpp"
#include "interpreter.hpp"
#include "builtin.hpp"
#include "builtinEntry.hpp"   
#include "runtimevalVector.hpp"
#include "runtimevalRange.hpp"
#include "runtimeiterator.hpp"
#include "runtimeobjectReference.hpp"
#include <math.h>

#include "nokiClass.hpp"
#include "nokiClassInstance.hpp"
#include "nokiModule.hpp"
#include "runtimevalVector.hpp"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

using TypeNode = ::TypeNode;

// Declarações antecipadas das funções auxiliares das classes Noki.

static bool canAccessNokiMember(
    const ASTNode& memberDeclaration,
    const NokiClass& declaringClass
);

static bool canAccessNestedNokiClass(
    const NokiClass& parentClass,
    const NokiClass& nestedClass
);

// Classe cuja declaração contém o código em execução.
// Devolve nullptr fora de métodos e inicializadores de classes.
static const NokiClass* findExecutingNokiClass();

// Disponibiliza como referências os campos visíveis à classe em
// execução: os campos que ela declara e os campos não privados
// declarados pelos seus ancestrais.
static void exposeNokiFields(
    NokiClassInstance& instance,
    const NokiClass& executingClass
);

static const NokiClass& getCanonicalNokiClass(
    const NokiClassInstance& instance
);

// Candidato a uma sobrecarga de método (ou de init) de uma classe
// Noki. owner é a classe que declara esta sobrecarga em concreto,
// podendo ser a própria classe de partida ou um dos seus ancestrais.
struct MethodCandidate
{
    const ASTNode* declaration;

    const std::vector<FunctionParameter>* parameters;

    const NokiClass* owner;
};

// Igualdade utilizada pelo operador de pertença 'in'. Inclui valores
// primitivos e comparação recursiva de vectors, sem alterar a semântica
// global de RuntimeValue::comp() usada pelo restante interpretador.
static bool valuesEqualForMembership(
    const RuntimeValue& left,
    const RuntimeValue& right
)
{
    if (left.is<void*>() && right.is<void*>())
        return left.get<void*>() == right.get<void*>();

    if (left.isVector() && right.isVector())
    {
        const RuntimeValue_Vector* leftVector = left.getVector();
        const RuntimeValue_Vector* rightVector = right.getVector();

        if (leftVector == nullptr || rightVector == nullptr)
            return leftVector == rightVector;

        if (leftVector->size() != rightVector->size())
            return false;

        for (size_t i = 0; i < leftVector->size(); ++i)
        {
            if (!valuesEqualForMembership(
                    leftVector->at(static_cast<int64_t>(i)),
                    rightVector->at(static_cast<int64_t>(i))))
            {
                return false;
            }
        }

        return true;
    }

    return RuntimeValue::comp(
        left,
        right,
        ASTNode::EQUAL
    );
}

// Recolhe, a partir de startClass, todas as sobrecargas de
// methodName visíveis por resolução dinâmica: para init, só as
// declaradas na própria startClass; para os restantes métodos,
// subindo por toda a cadeia de herança, com as sobrescritas
// (mesma assinatura numa classe mais derivada) a ocultar a
// declaração do ancestral. Se methodName não existir, devolve um
// vetor vazio (sem exceção), para que o chamador o use também como
// verificação de existência antes de decidir despachar a chamada.
static std::vector<MethodCandidate> collectNokiMethodCandidates(
    const NokiClass& startClass,
    const std::string& methodName,
    bool isInit
);


static const ASTNode* findNokiFieldDeclaration(
    const ASTNode& declaration,
    const std::string& fieldName
);

// Procura o campo na classe indicada e nos seus ancestrais.
// Em declaringClass fica a classe que declara o campo encontrado.
static const ASTNode* findNokiFieldDeclaration(
    const NokiClass& startClass,
    const std::string& fieldName,
    const NokiClass*& declaringClass
);

static const ASTNode* findNokiFieldDeclaration(
    const NokiClassInstance& instance,
    const std::string& fieldName,
    const NokiClass*& declaringClass
);

// classTypeName só é lido quando fieldType é CLASSTYPE: o nome da
// classe Noki declarada como tipo (ver ast_newClassFieldDeclaration
// e FunctionParameter::getClassTypeName). declaringClass é a classe
// que declarou esse campo ou parâmetro — o nome é sempre resolvido
// no módulo onde foi escrito, nunca no do chamador.
static bool nokiFieldTypeMatches(
    TypeNode fieldType,
    const std::string& classTypeName,
    const NokiClass& declaringClass,
    const RuntimeValue& value
);

// Resolve o nome de um tipo de classe (campo ou parâmetro
// declarado como 'Animal : x') no ambiente do módulo de
// declaringClass — o mesmo ambiente onde essa classe foi
// declarada, para que o nome seja sempre lido à luz de onde o
// campo ou parâmetro foi escrito, nunca à luz de onde é usado.
// Lança exceção se o nome não existir ou não for uma classe Noki.
static const NokiClass& resolveNokiClassType(
    const std::string& className,
    const NokiClass& declaringClass
);

static bool canAccessNestedNokiClass(
    const NokiClass& parentClass,
    const NokiClass& nestedClass
)
{
    const ASTNode& declaration =
        nestedClass.getDeclaration();

    switch (declaration.accessModifier)
    {
    case ASTNode::AccessModifier::PUBLIC:
        return true;

    case ASTNode::AccessModifier::PRIVATE:
    case ASTNode::AccessModifier::PROTECTED:
        break;

    default:
        return false;
    }

    if (runtime.current == nullptr)
        return false;

    const NokiClass* executingClass =
        findExecutingNokiClass();

    if (executingClass == nullptr)
        return false;

    // private: apenas a própria classe exterior.
    if (
        declaration.accessModifier ==
        ASTNode::AccessModifier::PRIVATE
    )
    {
        return
            executingClass->getCanonicalDefinitionID() ==
            parentClass.getCanonicalDefinitionID();
    }

    // protected: a classe exterior e as suas derivadas.
    return executingClass->isSameOrDerivedFrom(parentClass);
}

#define LEFTPARTOFTREE children[0]
#define RIGHTPARTOFTREE children[1]

RuntimeValue* Interpreter::resolveLValue(const ASTNode& node, FlowControl& control)
{
    if (node.getType() == TypeNode::VARIABLE)
    {
        return runtime.current->findVar(
            std::string(node.getString())
        );
    }

    if (node.getType() == TypeNode::INDEX)
    {
        if (node.children.size() != 2) return nullptr;

        RuntimeValue* object = resolveLValue(*node.children[0], control);

        if (object == nullptr || control == FlowControl::EXIT) return nullptr;

        EvalResult indexResult = eval(*node.children[1]);

        if (indexResult.control == FlowControl::EXIT)
        {
            control = FlowControl::EXIT;
            return nullptr;
        }

        if (indexResult.control != FlowControl::NONE)
        {
            throw std::runtime_error(
                "Invalid control flow inside index expression."
            );
        }

        RuntimeValue index = std::move(indexResult.value);

        if (!index.is<int64_t>()) return nullptr;
        if (!object->isVector()) return nullptr;

        auto* vector = object->getVector();

        if (vector == nullptr) return nullptr;

        int64_t indexValue = index.get<int64_t>();

        if (indexValue < 0) return nullptr;

        if (static_cast<size_t>(indexValue) >= vector->size()) return nullptr;

        return &vector->at(
            static_cast<size_t>(indexValue)
        );
    }

    if (node.getType() == TypeNode::MEMBER_ACCESS)
    {
        if (
            node.children.size() != 2 ||
            node.children[0] == nullptr ||
            node.children[1] == nullptr ||
            node.children[1]->getType() != TypeNode::VARIABLE
        )
        {
            return nullptr;
        }

        NokiClassInstance* instance = nullptr;
        const NokiClass* declaringClass = nullptr;
        const ASTNode* fieldDeclaration = nullptr;

        if (
            !resolveNokiFieldAccess(
                node,
                control,
                instance,
                fieldDeclaration,
                declaringClass
            )
        )
        {
            return nullptr;
        }

        if (control == FlowControl::EXIT)
            return nullptr;

        const std::string fieldName(
            node.children[1]->getString()
        );

        if (fieldDeclaration == nullptr || declaringClass == nullptr)
        {
            throw std::runtime_error(
                "Field '" + fieldName +
                "' not found in Noki class."
            );
        }

        if (!canAccessNokiMember(*fieldDeclaration, *declaringClass))
        {
            throw std::runtime_error(
                "Access denied to field '" + fieldName + "'."
            );
        }

        RuntimeValue* field =
            instance->findField(fieldName);

        if (field == nullptr)
        {
            throw std::runtime_error(
                "Noki class field storage is inconsistent."
            );
        }

        return field;
    }

    return nullptr;
}

bool Interpreter::resolveNokiFieldAccess(
    const ASTNode& node,
    FlowControl& control,
    NokiClassInstance*& outInstance,
    const ASTNode*& outFieldDeclaration,
    const NokiClass*& outDeclaringClass
)
{
    outInstance = nullptr;
    outFieldDeclaration = nullptr;
    outDeclaringClass = nullptr;

    const std::string fieldName(
        node.children[1]->getString()
    );

    if (
        node.children[0]->getType() == TypeNode::VARIABLE &&
        node.children[0]->getString() == "super"
    )
    {
        /*
         * 'super.campo' lê (ou escreve, via o mesmo ponteiro) o
         * campo tal como é visto a partir da classe base da classe
         * que declara o método em execução, e não a partir da
         * classe real da instância. O armazenamento é o mesmo de
         * sempre: cada campo existe uma única vez na instância,
         * mesmo quando herdado, por isso isto não dá acesso a
         * nenhum valor que 'campo' não desse — só exige que o campo
         * seja herdado de um ancestral, e resolve o acesso
         * (private/protected) a partir desse ancestral, não da
         * classe que está a executar.
         */
        if (runtime.current == nullptr)
        {
            throw std::runtime_error(
                "'super' used outside a Noki method."
            );
        }

        outInstance =
            dynamic_cast<NokiClassInstance*>(
                runtime.current->getExecutionReceiver()
            );

        const NokiClass* executingClass =
            findExecutingNokiClass();

        if (outInstance == nullptr || executingClass == nullptr)
        {
            throw std::runtime_error(
                "'super' used outside a Noki method."
            );
        }

        const NokiClass* baseClass =
            executingClass->getBaseDefinition();

        if (baseClass == nullptr)
        {
            throw std::runtime_error(
                "Noki class '" +
                executingClass->getClassName() +
                "' has no base class."
            );
        }

        outFieldDeclaration =
            findNokiFieldDeclaration(
                *baseClass,
                fieldName,
                outDeclaringClass
            );

        return true;
    }

    RuntimeValue evaluatedReceiver;
    RuntimeValue* receiver = nullptr;

    if (node.children[0]->getType() == TypeNode::THIS)
    {
        EvalResult receiverResult = eval(*node.children[0]);

        if (receiverResult.control == FlowControl::EXIT)
        {
            control = FlowControl::EXIT;
            return false;
        }

        if (receiverResult.control != FlowControl::NONE)
        {
            throw std::runtime_error(
                "Invalid control flow while resolving 'this'."
            );
        }

        evaluatedReceiver = std::move(receiverResult.value);
        receiver = &evaluatedReceiver;
    }
    else
    {
        receiver = resolveLValue(*node.children[0], control);
    }

    if (control == FlowControl::EXIT)
        return false;

    if (
        receiver == nullptr ||
        !receiver->isObject()
    )
    {
        return false;
    }

    RuntimeObject* receiverObject =
        resolveRuntimeObjectReference(receiver->getObject());

    outInstance =
        dynamic_cast<NokiClassInstance*>(receiverObject);

    if (outInstance == nullptr)
        return false;

    outFieldDeclaration =
        findNokiFieldDeclaration(
            *outInstance,
            fieldName,
            outDeclaringClass
        );

    return true;
}

EvalResult Interpreter::eval(const ASTNode& node)
{
    if (&node == nullptr) return {RuntimeValue(nullptr),FlowControl::INVALID}; //FAILSAFE
    switch(node.getType())
    {
        case TypeNode::INT:
            return {RuntimeValue(node.getInt()),FlowControl::NONE};

        case TypeNode::FLOAT:
            return {RuntimeValue(node.getFloat()),FlowControl::NONE};

        case TypeNode::STRING:
        {
            //simple string formating escape chars
            std::string value;
            std::string_view str = node.getString();

            for (size_t i = 0; i < str.size(); ++i) {
                if (str[i] != '\\') {
                    value += str[i];
                    continue;
                }
                ++i;
                if (i >= str.size()) break;

                switch (str[i])
                {
                    case 'n':
                        value += '\n';
                        break;
                    case 't':
                        value += '\t';
                        break;
                    case 'b':
                        if (!value.empty()) value.pop_back();
                        break;
                    case 'r':
                        value += '\r';
                        break;
                    case '\\':
                        value += '\\';
                        break;
                    case '"':
                        value += '"';
                        break;

                    default:
                        value += str[i];
                        break;
                }
            }
            return {RuntimeValue(std::move(value)),FlowControl::NONE};
        }

        case TypeNode::BOOL:
            return {RuntimeValue(node.getBool()),FlowControl::NONE};
        case TypeNode::null:
            return {RuntimeValue(nullptr),FlowControl::NONE};
        case TypeNode::BINARY_EXPR:
            return evalBinary(node);
        case TypeNode::VARIABLE:
            return evalVar(node);

        case TypeNode::THIS:
        {
            if (runtime.current == nullptr)
            {
                throw std::runtime_error(
                    "'this' used outside a Noki class method or initializer."
                );
            }

            RuntimeObject* receiver =
                runtime.current->getExecutionReceiver();

            auto* instance =
                dynamic_cast<NokiClassInstance*>(receiver);

            if (instance == nullptr)
            {
                throw std::runtime_error(
                    "'this' used outside a Noki class instance context."
                );
            }

            auto reference =
                runtime.objects.createObject<RuntimeObjectReference>(
                    runtime.getObjectReferenceTypeID(),
                    instance->getInstanceID()
                );

            return {
                RuntimeValue::fromObject(std::move(reference)),
                FlowControl::NONE
            };
        }
        case TypeNode::ASSIGNMENT:
            return evalAssign(node);
        case TypeNode::UNARY_EXPR:
            return evalUni(node);
        case TypeNode::FUNCTION_CALL:
            return evalFuncCall(node);

        case TypeNode::PROGRAM:
        {
            EvalResult result{
                RuntimeValue(nullptr),
                FlowControl::NONE
            };
            for (const auto& stmt : node.children) {
                result = eval(*stmt);
                if (result.control != FlowControl::NONE)
                    return result;
            }
            return result;
        }

        case TypeNode::BLOCK:
            return evalBlock(node);
        case TypeNode::IF:
            return evalIf(node);
        case TypeNode::WHILE:
            return evalWhile(node);
        case TypeNode::FOR:
            return evalFor(node);
        case TypeNode::MEMBER_ACCESS:
            return evalMemberAccess(node);
        case TypeNode::IMPORT:
            return evalImport(node);
        case TypeNode::VECTOR:
            return evalVector(node);
        case TypeNode::INDEX:
            return evalIndex(node);
        case TypeNode::FUNCTION_DECLARATION:
            return evalFuncDecl(node);
        case TypeNode::MOVE:
            return evalMove(node);

        case TypeNode::BREAK:
            return {
                RuntimeValue(nullptr),
                FlowControl::BREAK
            };

        case TypeNode::CONTINUE:
            return {
                RuntimeValue(nullptr),
                FlowControl::CONTINUE
            };

        case TypeNode::RETURN:
        {
            if (node.children.empty()) {
                return {
                    RuntimeValue(nullptr),
                    FlowControl::RETURN
                };
            }

            EvalResult result = eval(*node.children[0]);

            if (result.control != FlowControl::NONE)
                return result;

            return {
                std::move(result.value),
                FlowControl::RETURN
            };
        }

        case TypeNode::CLASS_DECLARATION:
            return evalClassDeclaration(node);

        case TypeNode::CLASS_BASE_INIT:
            return evalClassBaseInit(node);

        case TypeNode::EXIT:
            return {
                RuntimeValue(nullptr),
                FlowControl::EXIT
            };

        default:
            return {RuntimeValue(nullptr),FlowControl::NONE};
    }
}

EvalResult Interpreter::evalBinary(const ASTNode& node) {
    auto leftresult = eval(*node.LEFTPARTOFTREE);
    auto rightresult = eval(*node.RIGHTPARTOFTREE);

    if (leftresult.control != FlowControl::NONE)
    throw std::runtime_error(
        "Invalid control flow inside binary expression."
    );
    if (rightresult.control != FlowControl::NONE)
    throw std::runtime_error(
        "Invalid control flow inside binary expression."
    );

    RuntimeValue left = std::move(leftresult.value);
    RuntimeValue right = std::move(rightresult.value);

    switch (node.getOp()) {
    case ASTNode::ADD:
        {if(left.is<int64_t>() && right.is<int64_t>())
        {
            return {RuntimeValue(left.get<int64_t>() + right.get<int64_t>()),FlowControl::NONE};
        }
        if(left.is<double>() && right.is<double>())
        {
            return {RuntimeValue(left.get<double>() + right.get<double>()),FlowControl::NONE};
        }
        if(left.is<int64_t>() && right.is<double>())
        {
            return {RuntimeValue(left.get<int64_t>() + right.get<double>()),FlowControl::NONE};
        }
        if(left.is<double>() && right.is<int64_t>())
        {
            return {RuntimeValue(left.get<double>() + right.get<int64_t>()),FlowControl::NONE};
        }
        if (left.is<std::string>() && right.is<std::string>())
        {
            return {RuntimeValue(left.get<std::string>() + right.get<std::string>()),FlowControl::NONE};
        }
        if (left.is<std::string>() && right.is<std::int64_t>())
        {
            return {RuntimeValue(left.get<std::string>() + (std::to_string(right.get<std::int64_t>()))),FlowControl::NONE};
        }
        if (left.is<std::string>() && right.is<double>())
        {
            return {RuntimeValue(left.get<std::string>() + (std::to_string(right.get<double>()))),FlowControl::NONE};
        }
        if (left.is<std::string>() && right.is<bool>())
        {
            if (right.get<bool>() == true) {
                return {RuntimeValue(left.get<std::string>() + "true"),FlowControl::NONE};
            }
            return {RuntimeValue(left.get<std::string>() + "false"),FlowControl::NONE};
        }

        if (right.is<std::string>() && left.is<std::int64_t>())
        {
            return {RuntimeValue((std::to_string(left.get<std::int64_t>())) + right.get<std::string>()),FlowControl::NONE};
        }
        if (right.is<std::string>() && left.is<double>())
        {
            return {RuntimeValue((std::to_string(left.get<double>()))+ right.get<std::string>()),FlowControl::NONE};
        }
        if (right.is<std::string>() && left.is<bool>())
        {
            if (left.get<bool>() == true) {
                return {RuntimeValue("true" + right.get<std::string>()),FlowControl::NONE};
            }
            return {RuntimeValue("false" + right.get<std::string>()),FlowControl::NONE};
        }
        return {RuntimeValue(nullptr),FlowControl::NONE};}
    case ASTNode::SUB:
        {if(left.is<int64_t>() && right.is<int64_t>())
        {
            return {RuntimeValue(left.get<int64_t>() - right.get<int64_t>()),FlowControl::NONE};
        }
        if(left.is<double>() && right.is<double>())
        {
            return {RuntimeValue(left.get<double>() - right.get<double>()),FlowControl::NONE};
        }
        if(left.is<int64_t>() && right.is<double>())
        {
            return {RuntimeValue(left.get<int64_t>() - right.get<double>()),FlowControl::NONE};
        }
        if(left.is<double>() && right.is<int64_t>())
        {
            return {RuntimeValue(left.get<double>() - right.get<int64_t>()),FlowControl::NONE};
        }
        return {RuntimeValue(nullptr),FlowControl::NONE};}
    case ASTNode::MUL:
        {if(left.is<int64_t>() && right.is<int64_t>())
        {
            return {RuntimeValue(left.get<int64_t>() * right.get<int64_t>()),FlowControl::NONE};
        }
        if(left.is<double>() && right.is<double>())
        {
            return {RuntimeValue(left.get<double>() * right.get<double>()),FlowControl::NONE};
        }
        if(left.is<int64_t>() && right.is<double>())
        {
            return {RuntimeValue(left.get<int64_t>() * right.get<double>()),FlowControl::NONE};
        }
        if(left.is<double>() && right.is<int64_t>())
        {
            return {RuntimeValue(left.get<double>() * right.get<int64_t>()),FlowControl::NONE};
        }
        return {RuntimeValue(nullptr),FlowControl::NONE};}
    case ASTNode::DIV:
        {if(left.is<int64_t>() && right.is<int64_t>())
        {
            return {RuntimeValue(left.get<int64_t>() / right.get<int64_t>()),FlowControl::NONE};
        }
        if(left.is<double>() && right.is<double>())
        {
            return {RuntimeValue(left.get<double>() / right.get<double>()),FlowControl::NONE};
        }
        if(left.is<int64_t>() && right.is<double>())
        {
            return {RuntimeValue(left.get<int64_t>() / right.get<double>()),FlowControl::NONE};
        }
        if(left.is<double>() && right.is<int64_t>())
        {
            return {RuntimeValue(left.get<double>() / right.get<int64_t>()),FlowControl::NONE};
        }
        return {RuntimeValue(nullptr),FlowControl::NONE};
    case ASTNode::MOD:
        if(left.is<int64_t>() && right.is<int64_t>())
        {
            return {RuntimeValue(left.get<int64_t>() % right.get<int64_t>()),FlowControl::NONE};
        }
        return {RuntimeValue(nullptr),FlowControl::NONE};}
    case ASTNode::POW:
        {double templeft, tempright;
        if (left.is<int64_t>()) {
            templeft = (double)left.get<int64_t>();
        } else if (left.is<double>()) {
            templeft = (double)left.get<double>();
        } else {
            return {RuntimeValue(nullptr),FlowControl::NONE};
        }
        if (right.is<int64_t>()) {
            tempright = (double)right.get<int64_t>();
        } else if (right.is<double>()) {
            tempright = (double)right.get<double>();
        } else {
            return {RuntimeValue(nullptr),FlowControl::NONE};
        }
        return {RuntimeValue(pow(templeft,tempright)),FlowControl::NONE};}
    case ASTNode::AND:
        {bool templeft, tempright;    
        if (left.is<bool>()) {
            templeft = left.get<bool>();
        } else if (left.is<int64_t>()) {
            templeft = (bool)left.get<int64_t>();
        } else if (left.is<double>()) {
            templeft = (bool)left.get<double>();
        } else return {RuntimeValue(nullptr),FlowControl::NONE};
        if (right.is<bool>()) {
            tempright = right.get<bool>();
        } else if (right.is<int64_t>()) {
            tempright = (bool)right.get<int64_t>();
        } else if (right.is<double>()) {
            tempright = (bool)right.get<double>();
        } else return {RuntimeValue(nullptr),FlowControl::NONE};
        return {RuntimeValue((bool)(templeft && tempright)),FlowControl::NONE};}
    case ASTNode::OR:
        {bool templeft, tempright;    
        if (left.is<bool>()) {
            templeft = left.get<bool>();
        } else if (left.is<int64_t>()) {
            templeft = (bool)left.get<int64_t>();
        } else if (left.is<double>()) {
            templeft = (bool)left.get<double>();
        } else return {RuntimeValue(nullptr),FlowControl::NONE};
        if (right.is<bool>()) {
            tempright = right.get<bool>();
        } else if (right.is<int64_t>()) {
            tempright = (bool)right.get<int64_t>();
        } else if (right.is<double>()) {
            tempright = (bool)right.get<double>();
        } else return {RuntimeValue(nullptr),FlowControl::NONE};
        return {RuntimeValue((bool)(templeft || tempright)),FlowControl::NONE};}
    
    //COMPARISONS
    case ASTNode::EQUAL:
    case ASTNode::NOT_EQUAL:
    case ASTNode::LESS:
    case ASTNode::LESS_EQUAL:
    case ASTNode::GREATER:
    case ASTNode::GREATER_EQUAL:
        return {RuntimeValue(bool(RuntimeValue::comp(left,right,node.getOp()))),FlowControl::NONE};

    case ASTNode::IN:
    {
        if (right.isObject())
        {
            const auto* range =
                dynamic_cast<const RuntimeRange*>(right.getObject());

            if (range != nullptr)
            {
                if (!left.is<int64_t>())
                    return {RuntimeValue(false), FlowControl::NONE};

                return {
                    RuntimeValue(range->contains(left.get<int64_t>())),
                    FlowControl::NONE
                };
            }
        }

        if (!right.isVector())
        {
            throw std::runtime_error(
                "The right operand of 'in' must be a vector or Range."
            );
        }

        const RuntimeValue_Vector* values = right.getVector();

        if (values == nullptr)
            return {RuntimeValue(false), FlowControl::NONE};

        for (size_t i = 0; i < values->size(); ++i)
        {
            if (valuesEqualForMembership(
                    left,
                    values->at(static_cast<int64_t>(i))))
            {
                return {RuntimeValue(true), FlowControl::NONE};
            }
        }

        return {RuntimeValue(false), FlowControl::NONE};
    }

    default:
        return {RuntimeValue(nullptr),FlowControl::NONE};
    }

    //failsafe
    return {RuntimeValue(nullptr),FlowControl::NONE};
}

EvalResult Interpreter::evalAssign(const ASTNode& node)
{
    auto resultvalue = eval(*node.RIGHTPARTOFTREE);

    if (resultvalue.control == FlowControl::EXIT)
        return resultvalue;

    if (resultvalue.control != FlowControl::NONE)
        throw std::runtime_error(
            "Invalid control flow inside assignment expression."
        );

    RuntimeValue value = std::move(resultvalue.value);

    const ASTNode& target = *node.LEFTPARTOFTREE;

    if (target.getType() == TypeNode::VARIABLE)
    {
        if (!runtime.current->assignVar(
            std::string(target.getString()),
            value))
        {
            runtime.current->createVar(
                std::string(target.getString()),
                value
            );
        }

        return {value, FlowControl::NONE};
    }

    if (target.getType() == TypeNode::INDEX)
    {
        FlowControl control = FlowControl::NONE;

        RuntimeValue* targetValue =
            resolveLValue(target, control);

        if (control == FlowControl::EXIT)
        {
            return {
                RuntimeValue(nullptr),
                FlowControl::EXIT
            };
        }

        if (targetValue == nullptr)
            return {RuntimeValue(nullptr), FlowControl::NONE};

        *targetValue = std::move(value);

        return {*targetValue, FlowControl::NONE};
    }

    if (target.getType() == TypeNode::MEMBER_ACCESS)
    {
        if (
            target.children.size() != 2 ||
            target.children[0] == nullptr ||
            target.children[1] == nullptr ||
            target.children[1]->getType() != TypeNode::VARIABLE
        )
        {
            throw std::runtime_error(
                "Invalid Noki class field assignment."
            );
        }

        FlowControl control = FlowControl::NONE;

        NokiClassInstance* instance = nullptr;
        const NokiClass* declaringClass = nullptr;
        const ASTNode* fieldDeclaration = nullptr;

        if (
            !resolveNokiFieldAccess(
                target,
                control,
                instance,
                fieldDeclaration,
                declaringClass
            )
        )
        {
            throw std::runtime_error(
                "Invalid Noki class field assignment."
            );
        }

        if (control == FlowControl::EXIT)
        {
            return {
                RuntimeValue(nullptr),
                FlowControl::EXIT
            };
        }

        const std::string fieldName(
            target.children[1]->getString()
        );

        if (fieldDeclaration == nullptr || declaringClass == nullptr)
        {
            throw std::runtime_error(
                "Field '" + fieldName +
                "' not found in Noki class."
            );
        }

        if (!canAccessNokiMember(*fieldDeclaration, *declaringClass))
        {
            throw std::runtime_error(
                "Access denied to field '" + fieldName + "'."
            );
        }

        const TypeNode fieldType =
            fieldDeclaration->getTypeNode();

        const std::string fieldClassTypeName =
            (
                fieldType == TypeNode::CLASSTYPE &&
                fieldDeclaration->children.size() == 3 &&
                fieldDeclaration->children[2] != nullptr
            )
                ? std::string(
                    fieldDeclaration->children[2]->getString()
                  )
                : std::string();

        if (
            !nokiFieldTypeMatches(
                fieldType,
                fieldClassTypeName,
                *declaringClass,
                value
            )
        )
        {
            throw std::runtime_error(
                "Assignment type mismatch for Noki field '" +
                fieldName + "'."
            );
        }

        RuntimeValue* targetValue =
            instance->findField(fieldName);

        if (targetValue == nullptr)
        {
            throw std::runtime_error(
                "Noki class field storage is inconsistent."
            );
        }

        *targetValue = std::move(value);

        return {
            *targetValue,
            FlowControl::NONE
        };
    }

    return {RuntimeValue(nullptr), FlowControl::NONE};
}

//dps ao implementar arrays tem que ser diferente
EvalResult Interpreter::evalVar(const ASTNode& node)
{
    std::string name(node.getString());

    RuntimeValue* value = runtime.current->findVar(name);

    if (value == nullptr) {
        //// TODO: gerar erro de variável inexistente
        throw std::runtime_error(
            "Invalid or inexistent variable: '" + name + "'"
        );
    }

    return {*value,FlowControl::NONE};
}

EvalResult Interpreter::createFunctionReference(const ASTNode& node)
{
    if (node.children.size() != 2 || node.children[1] == nullptr)
    {
        throw std::runtime_error(
            "ref() expects exactly one function call expression."
        );
    }

    const ASTNode& capturedCall = *node.children[1];
    if (capturedCall.getType() != TypeNode::FUNCTION_CALL ||
        capturedCall.children.empty() ||
        capturedCall.children[0] == nullptr)
    {
        throw std::runtime_error(
            "ref() expects a call such as ref(function(arguments))."
        );
    }

    const ASTNode& functionTarget = *capturedCall.children[0];
    FunctionRefKind kind = FunctionRefKind::NOKI;
    NokiFunctionID functionID = FunctionRegistry::INVALID_ID;
    std::string builtinName;
    NokiFunction* nokiFunction = nullptr;
    FunctionRef* existingReference = nullptr;

    // A partial reference can be extended from a variable, field or
    // vector element that already contains a FunctionRef.
    RuntimeValue* existingValue = nullptr;
    FlowControl targetControl = FlowControl::NONE;

    if (functionTarget.getType() == TypeNode::VARIABLE)
    {
        existingValue = runtime.current->findVar(
            std::string(functionTarget.getString())
        );
    }
    else if (functionTarget.getType() == TypeNode::INDEX)
    {
        existingValue = resolveLValue(functionTarget, targetControl);
    }
    else if (functionTarget.getType() == TypeNode::MEMBER_ACCESS)
    {
        NokiClassInstance* receiver = nullptr;
        const ASTNode* fieldDeclaration = nullptr;
        const NokiClass* declaringClass = nullptr;

        if (resolveNokiFieldAccess(
                functionTarget,
                targetControl,
                receiver,
                fieldDeclaration,
                declaringClass
            ) && fieldDeclaration != nullptr)
        {
            existingValue = resolveLValue(functionTarget, targetControl);
        }
    }

    if (targetControl == FlowControl::EXIT)
        return {RuntimeValue(nullptr), FlowControl::EXIT};

    if (existingValue != nullptr && existingValue->isObject())
    {
        RuntimeObject* resolved = resolveRuntimeObjectReference(
            existingValue->getObject()
        );
        existingReference = dynamic_cast<FunctionRef*>(resolved);
    }

    if (existingReference != nullptr)
    {
        kind = existingReference->getKind();
        functionID = existingReference->getFunctionID();
        builtinName = existingReference->getBuiltinName();
    }
    else if (functionTarget.getType() == TypeNode::VARIABLE)
    {
        const std::string targetName(functionTarget.getString());
        const BuiltinEntry* builtinEntry = builtin::findFunction(targetName);

        if (builtinEntry != nullptr)
        {
            if (!std::holds_alternative<BuiltinFunc>(builtinEntry->function))
            {
                throw std::runtime_error(
                    "ref() does not support mutable builtin functions."
                );
            }

            kind = FunctionRefKind::NATIVE;
            builtinName = targetName;
        }
        else
        {
            nokiFunction = runtime.current->findNokiFunction(targetName);
            if (nokiFunction == nullptr)
            {
                throw std::runtime_error(
                    "ref(): function '" + targetName + "' was not found."
                );
            }

            functionID = runtime.current->findNokiFunctionID(targetName);
            if (functionID == FunctionRegistry::INVALID_ID)
            {
                throw std::runtime_error(
                    "ref(): function '" + targetName +
                    "' is not registered for safe referencing."
                );
            }
        }
    }
    else if (functionTarget.getType() == TypeNode::MEMBER_ACCESS &&
             functionTarget.children.size() == 2 &&
             functionTarget.children[0] != nullptr &&
             functionTarget.children[1] != nullptr &&
             functionTarget.children[0]->getType() == TypeNode::VARIABLE &&
             functionTarget.children[1]->getType() == TypeNode::VARIABLE)
    {
        // Module-qualified Noki functions: ref(module.function(args)).
        const std::string moduleName(
            functionTarget.children[0]->getString()
        );
        const std::string functionName(
            functionTarget.children[1]->getString()
        );
        Library* library = runtime.libraries.findLibrary(moduleName);
        if (library == nullptr || !runtime.libraries.isImported(moduleName))
        {
            throw std::runtime_error(
                "ref(): module '" + moduleName + "' is not imported."
            );
        }

        auto moduleIt = library->nokiModules.find(moduleName);
        if (moduleIt == library->nokiModules.end() ||
            moduleIt->second == nullptr ||
            moduleIt->second->getEnvironment() == nullptr)
        {
            throw std::runtime_error(
                "ref(): module '" + moduleName + "' has no Noki environment."
            );
        }

        Environment* moduleEnvironment =
            moduleIt->second->getEnvironment();
        nokiFunction = moduleEnvironment->findNokiFunction(functionName);
        functionID = moduleEnvironment->findNokiFunctionID(functionName);

        if (nokiFunction == nullptr ||
            functionID == FunctionRegistry::INVALID_ID)
        {
            throw std::runtime_error(
                "ref(): function '" + moduleName + "." + functionName +
                "' was not found."
            );
        }
    }
    else
    {
        throw std::runtime_error(
            "ref() currently requires a named Noki function, builtin, "
            "or an existing function reference."
        );
    }

    std::vector<RuntimeValue> boundArguments;
    size_t existingBoundCount = 0;

    // Copy the existing captured values before evaluating new arguments:
    // those evaluations may mutate the variable/field holding the wrapper.
    if (existingReference != nullptr)
    {
        const auto& prior = existingReference->getBoundArguments();
        boundArguments = prior;
        existingBoundCount = prior.size();
    }

    const size_t newBoundCount = capturedCall.children.size() - 1;
    boundArguments.reserve(existingBoundCount + newBoundCount);

    if (kind == FunctionRefKind::NOKI)
    {
        const RegisteredNokiFunction* registered =
            runtime.functions.find(functionID);
        if (registered == nullptr || registered->function == nullptr)
        {
            throw std::runtime_error(
                "ref(): the target Noki function is no longer alive."
            );
        }

        const auto& parameters = registered->function->getParameters();
        if (existingBoundCount + newBoundCount > parameters.size())
        {
            throw std::runtime_error(
                "ref(): too many arguments were bound to function '" +
                registered->function->getName() + "'."
            );
        }

        for (size_t i = existingBoundCount;
             i < existingBoundCount + newBoundCount;
             ++i)
        {
            if (parameters[i].getMode() == FunctionParameterMode::MUT)
            {
                throw std::runtime_error(
                    "ref(): arguments bound to 'mut' parameters are not supported."
                );
            }
        }
    }

    for (size_t i = 1; i < capturedCall.children.size(); ++i)
    {
        if (capturedCall.children[i] == nullptr)
            throw std::runtime_error("ref(): invalid captured argument.");

        EvalResult argument = eval(*capturedCall.children[i]);
        if (argument.control == FlowControl::EXIT)
            return argument;
        if (argument.control != FlowControl::NONE)
        {
            throw std::runtime_error(
                "Invalid control flow in ref() captured argument."
            );
        }

        boundArguments.push_back(std::move(argument.value));
    }

    auto reference = runtime.objects.createObject<FunctionRef>(
        runtime.getFunctionReferenceTypeID(),
        kind,
        functionID,
        std::move(builtinName),
        std::move(boundArguments)
    );

    return {
        RuntimeValue::fromObject(std::move(reference)),
        FlowControl::NONE
    };
}

EvalResult Interpreter::invokeNokiFunction(
    NokiFunction& function,
    std::vector<RuntimeValue> arguments,
    std::vector<RuntimeValue*> argumentReferences
)
{
    const auto& parameters = function.getParameters();
    const size_t parameterCount = parameters.size();

    if (arguments.size() != parameterCount ||
        argumentReferences.size() != parameterCount)
    {
        throw std::runtime_error(
            "Noki function '" + function.getName() +
            "' received an invalid internal argument list."
        );
    }

    // All call paths (direct, module-qualified and FunctionRef) use
    // the same type validation and parameter binding rules.
    for (size_t i = 0; i < parameterCount; ++i)
    {
        const FunctionParameter& parameter = parameters[i];
        RuntimeValue* value = parameter.getMode() == FunctionParameterMode::MUT
            ? argumentReferences[i]
            : &arguments[i];

        if (value == nullptr)
        {
            throw std::runtime_error(
                "Noki function '" + function.getName() +
                "' parameter '" + parameter.getName() +
                "' requires a mutable lvalue."
            );
        }

        bool valid = false;
        switch (parameter.getType())
        {
            case TypeNode::ANYVALUE:
                valid = true;
                break;

            case TypeNode::INT:
                valid = value->is<int64_t>();
                break;

            case TypeNode::FLOAT:
                valid = value->is<double>();
                break;

            case TypeNode::BOOL:
                valid = value->is<bool>();
                break;

            case TypeNode::STRING:
                valid = value->is<std::string>();
                break;

            case TypeNode::VECTOR:
                valid = value->isVector();
                break;

            case TypeNode::FUNCTION_TYPE:
                if (value->isObject())
                {
                    const RuntimeObject* object =
                        resolveRuntimeObjectReference(value->getObject());
                    valid = dynamic_cast<const FunctionRef*>(object) != nullptr;
                }
                break;

            case TypeNode::CLASSTYPE:
            {
                // null is accepted by class-typed parameters, matching
                // the existing Noki function-call semantics.
                if (value->is<void*>())
                {
                    valid = true;
                    break;
                }

                const RuntimeObject* object = value->isObject()
                    ? resolveRuntimeObjectReference(value->getObject())
                    : nullptr;
                const auto* instance =
                    dynamic_cast<const NokiClassInstance*>(object);

                if (instance == nullptr)
                    break;

                RuntimeValue* classValue = runtime.current->findVar(
                    parameter.getClassTypeName()
                );
                const RuntimeObject* classObject =
                    classValue != nullptr && classValue->isObject()
                        ? resolveRuntimeObjectReference(classValue->getObject())
                        : nullptr;
                const auto* expectedClass =
                    dynamic_cast<const NokiClass*>(classObject);

                if (expectedClass == nullptr)
                {
                    throw std::runtime_error(
                        "Class type '" + parameter.getClassTypeName() +
                        "' is not defined."
                    );
                }

                valid = getCanonicalNokiClass(*instance)
                    .isSameOrDerivedFrom(*expectedClass);
                break;
            }

            default:
                valid = false;
                break;
        }

        if (!valid)
        {
            std::string expectedTypeName;
            switch (parameter.getType())
            {
                case TypeNode::ANYVALUE: expectedTypeName = "any"; break;
                case TypeNode::INT: expectedTypeName = "int"; break;
                case TypeNode::FLOAT: expectedTypeName = "float"; break;
                case TypeNode::BOOL: expectedTypeName = "bool"; break;
                case TypeNode::STRING: expectedTypeName = "string"; break;
                case TypeNode::VECTOR: expectedTypeName = "vector"; break;
                case TypeNode::FUNCTION_TYPE: expectedTypeName = "func"; break;
                case TypeNode::CLASSTYPE:
                    expectedTypeName = parameter.getClassTypeName();
                    break;
                default: expectedTypeName = "unknown"; break;
            }

            throw std::runtime_error(
                "Noki function '" + function.getName() +
                "' parameter '" + parameter.getName() +
                "' expected type " + expectedTypeName + "."
            );
        }
    }

    Environment* baseEnvironment = runtime.current;
    if (baseEnvironment == nullptr)
        throw std::runtime_error("Noki function has no execution environment.");

    runtime.pushEnvironment();

    struct FunctionEnvironmentGuard
    {
        Runtime& runtime;
        Environment* base;

        ~FunctionEnvironmentGuard()
        {
            while (runtime.current != nullptr &&
                   runtime.current != base &&
                   runtime.current != &runtime.global)
            {
                runtime.popEnvironment();
            }

            runtime.current = base;
        }
    } environmentGuard{runtime, baseEnvironment};

    runtime.current->setExecutionReceiver(nullptr);

    for (size_t i = 0; i < parameterCount; ++i)
    {
        const FunctionParameter& parameter = parameters[i];
        if (parameter.getMode() == FunctionParameterMode::MUT)
        {
            runtime.current->createReference(
                parameter.getName(), argumentReferences[i]
            );
        }
        else if (parameter.getMode() == FunctionParameterMode::CONST)
        {
            runtime.current->createConst(
                parameter.getName(), std::move(arguments[i])
            );
        }
        else
        {
            runtime.current->createVar(
                parameter.getName(), std::move(arguments[i])
            );
        }
    }

    EvalResult result = eval(function.getBody());

    if (result.control == FlowControl::EXIT)
        return result;

    if (result.control == FlowControl::RETURN)
        return {std::move(result.value), FlowControl::NONE};

    if (result.control == FlowControl::BREAK ||
        result.control == FlowControl::CONTINUE)
    {
        throw std::runtime_error(
            "Invalid break or continue outside of a while loop."
        );
    }

    return {RuntimeValue(nullptr), FlowControl::NONE};
}

EvalResult Interpreter::callFunctionReference(
    const ASTNode& callNode,
    FunctionRef& functionReference
)
{
    // Snapshot the wrapper before evaluating call-site arguments. An argument
    // expression may reassign the variable/field/vector slot that contained
    // this FunctionRef, destroying the wrapper while this call is in progress.
    const FunctionRefKind referenceKind = functionReference.getKind();
    const NokiFunctionID functionID = functionReference.getFunctionID();
    const std::string builtinName = functionReference.getBuiltinName();
    const std::vector<RuntimeValue> boundArguments =
        functionReference.getBoundArguments();
    const size_t suppliedCount = callNode.children.size() - 1;

    if (referenceKind == FunctionRefKind::NATIVE)
    {
        std::vector<RuntimeValue> arguments;
        arguments.reserve(boundArguments.size() + suppliedCount);
        arguments.insert(
            arguments.end(), boundArguments.begin(), boundArguments.end()
        );

        for (size_t i = 1; i < callNode.children.size(); ++i)
        {
            if (callNode.children[i] == nullptr)
                throw std::runtime_error("Invalid function reference argument.");

            EvalResult argument = eval(*callNode.children[i]);
            if (argument.control == FlowControl::EXIT)
                return argument;
            if (argument.control != FlowControl::NONE)
            {
                throw std::runtime_error(
                    "Invalid control flow in function reference argument."
                );
            }

            arguments.push_back(std::move(argument.value));
        }

        const BuiltinEntry* entry = builtin::findFunction(builtinName);
        if (entry == nullptr)
        {
            throw std::runtime_error(
                "Function reference target builtin '" +
                builtinName + "' is unavailable."
            );
        }

        if (!std::holds_alternative<BuiltinFunc>(entry->function))
        {
            throw std::runtime_error(
                "Function references to mutable builtins are not supported."
            );
        }

        return {
            std::get<BuiltinFunc>(entry->function)(arguments),
            FlowControl::NONE
        };
    }

    // Copy signature metadata before evaluating arguments. The argument
    // expressions can execute arbitrary Noki code and may invalidate or
    // rehash the non-owning registry, so do not retain its element pointer.
    const RegisteredNokiFunction* registered =
        runtime.functions.find(functionID);
    if (registered == nullptr || registered->function == nullptr)
    {
        throw std::runtime_error(
            "Function reference target is no longer alive."
        );
    }

    NokiFunction* functionPointer = registered->function;
    std::string functionName = functionPointer->getName();
    const std::vector<FunctionParameter> parameters =
        functionPointer->getParameters();
    const size_t parameterCount = parameters.size();
    const size_t boundCount = boundArguments.size();

    if (boundCount > parameterCount ||
        suppliedCount != parameterCount - boundCount)
    {
        throw std::runtime_error(
            "Function reference to '" + functionName +
            "' expects " + std::to_string(parameterCount - boundCount) +
            " remaining arguments, got " + std::to_string(suppliedCount) + "."
        );
    }

    std::vector<RuntimeValue> arguments(parameterCount);
    std::vector<RuntimeValue*> argumentReferences(parameterCount, nullptr);

    for (size_t i = 0; i < boundCount; ++i)
    {
        if (parameters[i].getMode() == FunctionParameterMode::MUT)
        {
            throw std::runtime_error(
                "FunctionRef cannot capture an argument for a 'mut' parameter."
            );
        }
        arguments[i] = boundArguments[i];
    }

    // Evaluate the call-site arguments in the caller's environment.
    // Module functions switch to their owning module only for execution.
    for (size_t argumentIndex = 0;
         argumentIndex < suppliedCount;
         ++argumentIndex)
    {
        const size_t parameterIndex = boundCount + argumentIndex;
        const FunctionParameter& parameter = parameters[parameterIndex];
        const ASTNode& argumentNode = *callNode.children[argumentIndex + 1];

        if (parameter.getMode() == FunctionParameterMode::MUT)
        {
            FlowControl control = FlowControl::NONE;
            RuntimeValue* reference = resolveLValue(argumentNode, control);

            if (control == FlowControl::EXIT)
                return {RuntimeValue(nullptr), FlowControl::EXIT};

            if (reference == nullptr)
            {
                throw std::runtime_error(
                    "Function reference to '" + functionName +
                    "' requires a mutable lvalue for parameter '" +
                    parameter.getName() + "'."
                );
            }

            argumentReferences[parameterIndex] = reference;
        }
        else
        {
            EvalResult argument = eval(argumentNode);
            if (argument.control == FlowControl::EXIT)
                return argument;
            if (argument.control != FlowControl::NONE)
            {
                throw std::runtime_error(
                    "Invalid control flow in function reference argument."
                );
            }
            arguments[parameterIndex] = std::move(argument.value);
        }
    }

    // Re-resolve the handle after evaluating arguments. The owner could have
    // ended while an argument was being evaluated; the registry is the
    // authority on whether the definition is still alive.
    registered = runtime.functions.find(functionID);
    if (registered == nullptr ||
        registered->function == nullptr ||
        registered->function != functionPointer)
    {
        throw std::runtime_error(
            "Function reference target is no longer alive."
        );
    }

    Environment* callerEnvironment = runtime.current;
    Environment* executionEnvironment =
        registered->owner != nullptr &&
        registered->owner->isModuleEnvironmentRoot()
            ? registered->owner
            : callerEnvironment;

    if (executionEnvironment == nullptr)
        throw std::runtime_error("Function reference has no execution environment.");

    struct EnvironmentSwitchGuard
    {
        Runtime& runtime;
        Environment* previous;

        EnvironmentSwitchGuard(Runtime& runtime, Environment* environment)
            : runtime(runtime), previous(runtime.current)
        {
            runtime.current = environment;
        }

        ~EnvironmentSwitchGuard()
        {
            runtime.current = previous;
        }
    } environmentGuard{runtime, executionEnvironment};

    return invokeNokiFunction(
        *functionPointer,
        std::move(arguments),
        std::move(argumentReferences)
    );
}

EvalResult Interpreter::evalFuncCall(const ASTNode& node)
{
    if (node.children.empty())
    {
        return {
            RuntimeValue(nullptr),
            FlowControl::NONE
        };
    }

    const ASTNode& target = *node.children[0];

    // ref(call) is a special form: inspect the original call AST and
    // capture its arguments without executing the target function.
    if (target.getType() == TypeNode::VARIABLE &&
        target.getString() == "ref")
    {
        return createFunctionReference(node);
    }

    // FunctionRef values are callable from variables, class fields,
    // vector elements and immediate ref(call) expressions. Prefer an
    // lvalue where available so the existing RuntimeValue deep-copy
    // policy does not create an unnecessary wrapper clone.
    RuntimeValue* callableValue = nullptr;
    FlowControl callableControl = FlowControl::NONE;

    if (target.getType() == TypeNode::VARIABLE ||
        target.getType() == TypeNode::INDEX)
    {
        callableValue = resolveLValue(target, callableControl);
    }
    else if (target.getType() == TypeNode::MEMBER_ACCESS)
    {
        // Do not treat every member access as a field: it may be a
        // normal method call. Check that a Noki field actually exists
        // before asking resolveLValue() for its storage.
        NokiClassInstance* receiver = nullptr;
        const ASTNode* fieldDeclaration = nullptr;
        const NokiClass* declaringClass = nullptr;

        if (resolveNokiFieldAccess(
                target,
                callableControl,
                receiver,
                fieldDeclaration,
                declaringClass
            ) && fieldDeclaration != nullptr)
        {
            callableValue = resolveLValue(target, callableControl);
        }
    }

    if (callableControl == FlowControl::EXIT)
        return {RuntimeValue(nullptr), FlowControl::EXIT};

    if (callableValue != nullptr && callableValue->isObject())
    {
        RuntimeObject* callableObject =
            resolveRuntimeObjectReference(callableValue->getObject());
        if (auto* functionReference =
                dynamic_cast<FunctionRef*>(callableObject))
        {
            return callFunctionReference(node, *functionReference);
        }
    }

    if (target.getType() == TypeNode::FUNCTION_CALL)
    {
        // Allows an immediately-created reference to be called, e.g.
        // ref(add(10))(20), without introducing lambda expressions.
        EvalResult callableResult = eval(target);
        if (callableResult.control == FlowControl::EXIT)
            return callableResult;

        if (callableResult.value.isObject())
        {
            RuntimeObject* callableObject = resolveRuntimeObjectReference(
                callableResult.value.getObject()
            );
            if (auto* functionReference =
                    dynamic_cast<FunctionRef*>(callableObject))
            {
                return callFunctionReference(node, *functionReference);
            }
        }
    }

    // iter() and next() are language intrinsics because custom Noki
    // iterators must invoke Noki methods through the normal dispatcher.
    if (target.getType() == TypeNode::VARIABLE)
    {
        const std::string intrinsicName(target.getString());

        if (intrinsicName == "iter" || intrinsicName == "next")
        {
            if (node.children.size() != 2 || node.children[1] == nullptr)
            {
                throw std::runtime_error(
                    intrinsicName + "() expects exactly one argument."
                );
            }

            const ASTNode& argumentNode = *node.children[1];

            // Iterator objects are stateful. Looking up an iterator variable
            // through eval() would deep-clone its RuntimeObject and advance
            // only the clone. Preserve the identity of an existing iterator
            // when iter() or next() receives an lvalue.
            RuntimeValue* argumentLValue = nullptr;
            FlowControl lvalueControl = FlowControl::NONE;

            if (argumentNode.getType() == TypeNode::VARIABLE ||
                argumentNode.getType() == TypeNode::MEMBER_ACCESS ||
                argumentNode.getType() == TypeNode::INDEX)
            {
                argumentLValue = resolveLValue(
                    argumentNode,
                    lvalueControl
                );
            }

            if (lvalueControl == FlowControl::EXIT)
            {
                return {
                    RuntimeValue(nullptr),
                    FlowControl::EXIT
                };
            }

            if (intrinsicName == "next" && argumentLValue != nullptr)
            {
                return advanceIterator(*argumentLValue);
            }

            if (intrinsicName == "iter" &&
                argumentLValue != nullptr &&
                argumentLValue->isObject() &&
                argumentLValue->getObject() != nullptr)
            {
                RuntimeObject* targetObject =
                    resolveRuntimeObjectReference(
                        argumentLValue->getObject()
                    );

                if (
                    dynamic_cast<RuntimeIterator*>(targetObject) != nullptr ||
                    dynamic_cast<RuntimeNokiIterator*>(targetObject) != nullptr
                )
                {
                    // iter(iterator) returns the same iterator state. The
                    // reference wrapper avoids cloning the iterator object.
                    if (dynamic_cast<RuntimeObjectReference*>(
                            argumentLValue->getObject()) != nullptr)
                    {
                        return {
                            *argumentLValue,
                            FlowControl::NONE
                        };
                    }

                    auto reference =
                        runtime.objects.createObject<RuntimeObjectReference>(
                            runtime.getObjectReferenceTypeID(),
                            targetObject->getInstanceID()
                        );

                    return {
                        RuntimeValue::fromObject(std::move(reference)),
                        FlowControl::NONE
                    };
                }

                // Iterating an existing Noki instance must invoke __iter__
                // on that instance, not on the deep copy produced by eval().
                // The normal RuntimeValue copy policy remains unchanged.
                if (dynamic_cast<NokiClassInstance*>(targetObject) != nullptr)
                {
                    if (dynamic_cast<RuntimeObjectReference*>(
                            argumentLValue->getObject()) != nullptr)
                    {
                        return createIterator(*argumentLValue);
                    }

                    auto reference =
                        runtime.objects.createObject<RuntimeObjectReference>(
                            runtime.getObjectReferenceTypeID(),
                            targetObject->getInstanceID()
                        );

                    return createIterator(
                        RuntimeValue::fromObject(std::move(reference))
                    );
                }
            }

            EvalResult argument = eval(argumentNode);

            if (argument.control == FlowControl::EXIT)
                return argument;

            if (argument.control != FlowControl::NONE)
            {
                throw std::runtime_error(
                    "Invalid control flow in " + intrinsicName + "() argument."
                );
            }

            if (intrinsicName == "iter")
                return createIterator(std::move(argument.value));

            return advanceIterator(argument.value);
        }
    }

    /*
     * Função normal/mutável do Noki
     */
    if (target.getType() == TypeNode::VARIABLE)
    {
        std::string name(target.getString());
        // Antes de procurar funções, verificar se o nome identifica
        // uma definição de classe guardada como RuntimeValue.
        RuntimeValue* namedValue =
            runtime.current->findVar(name);

        if (
            namedValue != nullptr &&
            namedValue->isObject()
        )
        {
            auto* classDefinition =
                dynamic_cast<NokiClass*>(
                    namedValue->getObject()
                );

            if (classDefinition != nullptr)
            {
                return instantiateNokiClass(
                    node,
                    *classDefinition
                );
            }
        }

        /*
         * Primeiro tentamos a resolução C++ existente.
         */
        const BuiltinEntry* entry = builtin::findFunction(name);

        if (entry != nullptr)
{
    FlowControl callControl = FlowControl::NONE;

    RuntimeValue result =
        std::visit(
            [&](const auto& func) -> RuntimeValue
            {
                using T =
                    std::decay_t<decltype(func)>;

                if constexpr (
                    std::is_same_v<T, BuiltinFunc>
                )
                {
                    std::vector<RuntimeValue> args;

                    args.reserve(
                        node.children.size() - 1
                    );

                    for (size_t i = 1;
                         i < node.children.size();
                         ++i)
                    {
                        EvalResult argument =
                            eval(*node.children[i]);

                        if (
                            argument.control ==
                            FlowControl::EXIT
                        )
                        {
                            callControl =
                                FlowControl::EXIT;

                            return RuntimeValue(nullptr);
                        }

                        if (
                            argument.control !=
                            FlowControl::NONE
                        )
                        {
                            throw std::runtime_error(
                                "Invalid control flow in "
                                "function argument."
                            );
                        }

                        args.push_back(
                            std::move(argument.value)
                        );
                    }

                    return func(args);
                }
                else if constexpr (
                    std::is_same_v<T, BuiltinMutFunc>
                )
                {
                    std::vector<RuntimeValue> temporaries;
                    std::vector<RuntimeValue*> args;

                    temporaries.reserve(
                        node.children.size() - 1
                    );

                    args.reserve(
                        node.children.size() - 1
                    );

                    for (size_t i = 1;
                         i < node.children.size();
                         ++i)
                    {
                        FlowControl lvalueControl =
                            FlowControl::NONE;

                        RuntimeValue* reference =
                            resolveLValue(
                                *node.children[i],
                                lvalueControl
                            );

                        if (
                            lvalueControl ==
                            FlowControl::EXIT
                        )
                        {
                            callControl =
                                FlowControl::EXIT;

                            return RuntimeValue(nullptr);
                        }

                        if (reference != nullptr)
                        {
                            args.push_back(reference);
                        }
                        else
                        {
                            EvalResult argument =
                                eval(*node.children[i]);

                            if (
                                argument.control ==
                                FlowControl::EXIT
                            )
                            {
                                callControl =
                                    FlowControl::EXIT;

                                return RuntimeValue(nullptr);
                            }

                            if (
                                argument.control !=
                                FlowControl::NONE
                            )
                            {
                                throw std::runtime_error(
                                    "Invalid control flow in "
                                    "function argument."
                                );
                            }

                            temporaries.push_back(
                                std::move(argument.value)
                            );

                            args.push_back(
                                &temporaries.back()
                            );
                        }
                    }

                    return func(args);
                }
            },
            entry->function
        );

    if (callControl == FlowControl::EXIT)
    {
        return {
            RuntimeValue(nullptr),
            FlowControl::EXIT
        };
    }

    return {
        std::move(result),
        FlowControl::NONE
    };
}
        /*
         * Depois tentamos uma função Noki local.
         */

         // Procurar primeiro um método da instância atual.
        if (
            auto* activeInstance =
                dynamic_cast<NokiClassInstance*>(
                    runtime.current->getExecutionReceiver()
                )
        )
        {
            const NokiClass& classDefinition =
                getCanonicalNokiClass(*activeInstance);

            // init utiliza a resolução de sobrecargas e é resolvido
            // na classe em execução (um construtor não é virtual).
            if (name == "init")
            {
                const NokiClass* executingClass =
                    findExecutingNokiClass();

                return evalNokiMethodCall(
                    node,
                    executingClass != nullptr
                        ? *executingClass
                        : classDefinition,
                    "init",
                    *activeInstance,
                    false
                );
            }

            // Os métodos são procurados a partir da classe real da
            // instância, com todas as sobrecargas da cadeia.
            // A recolha de candidatos é feita uma única vez: serve
            // de verificação de existência e de entrada da resolução.
            auto nokiMethodCandidates =
                collectNokiMethodCandidates(
                    classDefinition,
                    name,
                    false
                );

            if (!nokiMethodCandidates.empty())
            {
                return resolveAndCallNokiMethod(
                    std::move(nokiMethodCandidates),
                    node,
                    name,
                    classDefinition,
                    *activeInstance,
                    false,
                    false
                );
            }
        }
        NokiFunction* nokiFunction = runtime.current->findNokiFunction(name);

        if (nokiFunction != nullptr)
        {
            const auto& parameters =
                nokiFunction->getParameters();

            const size_t argumentCount =
                node.children.size() - 1;

            if (argumentCount != parameters.size())
            {
                throw std::runtime_error(
                    "Noki function '" +
                    name +
                    "' expected " +
                    std::to_string(parameters.size()) +
                    " arguments, got " +
                    std::to_string(argumentCount) +
                    "."
                );
            }

            /*
            * Avaliar e/ou resolver os argumentos antes de
            * criar o environment da função.
            */
            std::vector<RuntimeValue> argumentValues;

            argumentValues.resize(argumentCount);

            std::vector<RuntimeValue*> argumentReferences;

            argumentReferences.resize(
                argumentCount,
                nullptr
            );

            for (size_t i = 0;
                i < parameters.size();
                ++i)
            {
                const FunctionParameter& parameter =
                    parameters[i];

                const ASTNode& argumentNode =
                    *node.children[i + 1];

                if (
                    parameter.getMode() ==
                    FunctionParameterMode::MUT
                )
                {
                    FlowControl control = FlowControl::NONE;

                    RuntimeValue* reference =
                        resolveLValue(argumentNode, control);

                    if (control == FlowControl::EXIT)
                    {
                        return {
                            RuntimeValue(nullptr),
                            FlowControl::EXIT
                        };
                    }

                    if (reference == nullptr)
                    {
                        throw std::runtime_error(
                            "Noki function '" +
                            name +
                            "' parameter '" +
                            parameter.getName() +
                            "' requires a mutable lvalue."
                        );
                    }

                    argumentReferences[i] =
                        reference;
                }
                else
                {
                    EvalResult argument =
                        eval(argumentNode);

                    if (argument.control == FlowControl::EXIT)
                    {
                        return argument;
                    }

                    if (
                        argument.control !=
                        FlowControl::NONE
                    )
                    {
                        throw std::runtime_error(
                            "Invalid control flow in "
                            "function argument."
                        );
                    }

                    argumentValues[i] =
                        std::move(argument.value);
                }
            }

            return invokeNokiFunction(
                *nokiFunction,
                std::move(argumentValues),
                std::move(argumentReferences)
            );
        }
    }

    /*
     * Função pertencente a uma biblioteca,
     * método de RuntimeObject ou método de RuntimeValue.
     */
    if (target.getType() == TypeNode::MEMBER_ACCESS)
    {
        if (target.children.size() != 2)
        {
            return {
                RuntimeValue(nullptr),
                FlowControl::NONE
            };
        }

        const ASTNode& objectNode =
            *target.children[0];

        const ASTNode& memberNode =
            *target.children[1];

        if (memberNode.getType() != TypeNode::VARIABLE)
        {
            return {
                RuntimeValue(nullptr),
                FlowControl::NONE
            };
        }

        const std::string functionName(
            memberNode.getString()
        );

        /*
        * 'super.metodo(...)' invoca a implementação de um método
        * normal (nunca init) na classe base da classe que declara
        * o método em execução. Não participa na resolução virtual:
        * o ponto de partida é sempre a base da classe declarante,
        * nunca a classe real da instância, para evitar recursão
        * numa cadeia de herança com três ou mais níveis.
        */
        if (
            objectNode.getType() == TypeNode::VARIABLE &&
            objectNode.getString() == "super"
        )
        {
            if (functionName == "init")
            {
                throw std::runtime_error(
                    "'super.init(...)' is not allowed; use "
                    "': default(...)' in the init header instead."
                );
            }

            if (runtime.current == nullptr)
            {
                throw std::runtime_error(
                    "'super' used outside a Noki method."
                );
            }

            auto* superInstance =
                dynamic_cast<NokiClassInstance*>(
                    runtime.current->getExecutionReceiver()
                );

            const NokiClass* executingClass =
                findExecutingNokiClass();

            if (superInstance == nullptr || executingClass == nullptr)
            {
                throw std::runtime_error(
                    "'super' used outside a Noki method."
                );
            }

            const NokiClass* baseClass =
                executingClass->getBaseDefinition();

            if (baseClass == nullptr)
            {
                throw std::runtime_error(
                    "Noki class '" +
                    executingClass->getClassName() +
                    "' has no base class."
                );
            }

            return evalNokiMethodCall(
                node,
                *baseClass,
                functionName,
                *superInstance,
                false
            );
        }

        /*
        * Primeiro verificamos se o receiver é uma Library Noki.
        */
        if (objectNode.getType() == TypeNode::VARIABLE)
        {
            const std::string libraryName(
                objectNode.getString()
            );

            Library* library =
                runtime.libraries.findLibrary(
                    libraryName
                );

            if (library != nullptr)
            {
                auto moduleIt =
                    library->nokiModules.find(
                        libraryName
                    );

                if (moduleIt != library->nokiModules.end())
                {
                    NokiModule* module =
                        moduleIt->second.get();

                    if (module == nullptr)
                    {
                        return {
                            RuntimeValue(nullptr),
                            FlowControl::NONE
                        };
                    }

                    Environment* moduleEnvironment =
                        module->getEnvironment();

                    if (moduleEnvironment == nullptr)
                    {
                        throw std::runtime_error(
                            "Noki library '" +
                            libraryName +
                            "' has no environment."
                        );
                    }

                    if (runtime.libraries.isImported(libraryName))
                    {
                        RuntimeValue* moduleMember =
                            moduleEnvironment->findLocalVar(functionName);

                        if (
                            moduleMember != nullptr &&
                            moduleMember->isObject()
                        )
                        {
                            auto* classDefinition =
                                dynamic_cast<NokiClass*>(
                                    moduleMember->getObject()
                                );

                            if (classDefinition != nullptr)
                            {
                                return instantiateNokiClass(
                                    node,
                                    *classDefinition
                                );
                            }
                        }
                    }

                    NokiFunction* nokiFunction =
                        moduleEnvironment->findNokiFunction(
                            functionName
                        );

                    if (nokiFunction != nullptr)
                    {
                        const auto& parameters =
                            nokiFunction->getParameters();

                        const size_t argumentCount =
                            node.children.size() - 1;

                        if (
                            argumentCount !=
                            parameters.size()
                        )
                        {
                            throw std::runtime_error(
                                "Noki function '" +
                                functionName +
                                "' expected " +
                                std::to_string(
                                    parameters.size()
                                ) +
                                " arguments, got " +
                                std::to_string(
                                    argumentCount
                                ) +
                                "."
                            );
                        }

                        /*
                        * Os argumentos pertencem ao ambiente do caller.
                        */
                        std::vector<RuntimeValue> argumentValues;

                        argumentValues.resize(
                            argumentCount
                        );

                        std::vector<RuntimeValue*>
                            argumentReferences;

                        argumentReferences.resize(
                            argumentCount,
                            nullptr
                        );

                        for (size_t i = 0;
                            i < parameters.size();
                            ++i)
                        {
                            const FunctionParameter& parameter =
                                parameters[i];

                            const ASTNode& argumentNode =
                                *node.children[i + 1];

                            if (
                                parameter.getMode() ==
                                FunctionParameterMode::MUT
                            )
                            {
                                FlowControl control =
                                    FlowControl::NONE;

                                RuntimeValue* reference =
                                    resolveLValue(
                                        argumentNode,
                                        control
                                    );

                                if (control == FlowControl::EXIT)
                                {
                                    return {
                                        RuntimeValue(nullptr),
                                        FlowControl::EXIT
                                    };
                                }

                                if (reference == nullptr)
                                {
                                    throw std::runtime_error(
                                        "Noki function '" +
                                        functionName +
                                        "' parameter '" +
                                        parameter.getName() +
                                        "' requires a mutable lvalue."
                                    );
                                }

                                argumentReferences[i] =
                                    reference;
                            }
                            else
                            {
                                EvalResult argument =
                                    eval(argumentNode);

                                if (
                                    argument.control ==
                                    FlowControl::EXIT
                                )
                                {
                                    return argument;
                                }

                                if (
                                    argument.control !=
                                    FlowControl::NONE
                                )
                                {
                                    throw std::runtime_error(
                                        "Invalid control flow in "
                                        "function argument."
                                    );
                                }

                                argumentValues[i] =
                                    std::move(
                                        argument.value
                                    );
                            }
                        }

                        struct ModuleEnvironmentSwitchGuard
                        {
                            Runtime& runtime;
                            Environment* previous;

                            ModuleEnvironmentSwitchGuard(
                                Runtime& runtime,
                                Environment* environment
                            )
                                : runtime(runtime), previous(runtime.current)
                            {
                                runtime.current = environment;
                            }

                            ~ModuleEnvironmentSwitchGuard()
                            {
                                runtime.current = previous;
                            }
                        } moduleEnvironmentGuard(runtime, moduleEnvironment);

                        return invokeNokiFunction(
                            *nokiFunction,
                            std::move(argumentValues),
                            std::move(argumentReferences)
                        );
                    }
                }
            }
        }

        /*
        * Resolver o receiver.
        */
        FlowControl receiverControl =
            FlowControl::NONE;

        RuntimeValue* receiver =
            resolveLValue(
                objectNode,
                receiverControl
            );

        if (receiverControl == FlowControl::EXIT)
        {
            return {
                RuntimeValue(nullptr),
                FlowControl::EXIT
            };
        }

        /*
        * Uma cadeia como Outer.Inner pode produzir um RuntimeValue
        * temporário que representa uma definição de classe.
        *
        * Mantemos o temporário vivo até terminar o despacho.
        */
        RuntimeValue evaluatedReceiver;

        if (
            receiver == nullptr &&
            (
                objectNode.getType() == TypeNode::MEMBER_ACCESS ||
                objectNode.getType() == TypeNode::FUNCTION_CALL ||
                objectNode.getType() == TypeNode::INDEX ||
                objectNode.getType() == TypeNode::THIS
            )
        )
        {
            EvalResult receiverResult = eval(objectNode);

            if (receiverResult.control == FlowControl::EXIT)
                return receiverResult;

            if (receiverResult.control != FlowControl::NONE)
            {
                throw std::runtime_error(
                    "Invalid control flow while resolving "
                    "a nested Noki class receiver."
                );
            }

            evaluatedReceiver = std::move(receiverResult.value);

            if (evaluatedReceiver.isObject())
            {
                receiver = &evaluatedReceiver;
            }
        }

        if (receiver != nullptr)
        {
            /*
            * RuntimeObject:
            * usar exclusivamente o sistema de objetos existente.
            */
            if (receiver->isObject())
            {
                RuntimeObject* object =
                    receiver->getObject();

                if (object != nullptr)
                    object = resolveRuntimeObjectReference(object);

                if (object == nullptr)
                {
                    return {
                        RuntimeValue(nullptr),
                        FlowControl::NONE
                    };
                }

                // Despacho de métodos de classes Noki.
                // Despacho de definições de classes aninhadas.
                if (auto* parentClass = dynamic_cast<NokiClass*>(object))
                {
                    RuntimeValue* nestedValue =
                        parentClass->findNestedClass(functionName);

                    if (nestedValue == nullptr)
                    {
                        throw std::runtime_error(
                            "Nested class '" + functionName +
                            "' not found in class '" +
                            parentClass->getClassName() + "'."
                        );
                    }

                    auto* nestedClass =
                        dynamic_cast<NokiClass*>(
                            nestedValue->getObject()
                        );

                    if (
                        nestedClass == nullptr ||
                        !nestedClass->isCanonical()
                    )
                    {
                        throw std::runtime_error(
                            "Invalid nested Noki class definition."
                        );
                    }

                    if (
                        !canAccessNestedNokiClass(
                            *parentClass,
                            *nestedClass
                        )
                    )
                    {
                        throw std::runtime_error(
                            "ACCESS DENIED: cannot instantiate nested class '" +
                            functionName + "'."
                        );
                    }

                    return instantiateNokiClass(
                        node,
                        *nestedClass
                    );
                }

                // Despacho de métodos de instâncias Noki.
                if (auto* instance = dynamic_cast<NokiClassInstance*>(object))
                {
                    const NokiClass& classDefinition =
                        getCanonicalNokiClass(*instance);

                    // Chamada direta de init numa instância existente.
                    if (functionName == "init")
                    {
                        return evalNokiMethodCall(
                            node,
                            classDefinition,
                            "init",
                            *instance,
                            false
                        );
                    }

                    // Os métodos são procurados a partir da classe real
                    // da instância, com todas as sobrecargas da cadeia.
                    // A recolha de candidatos é feita uma única vez:
                    // serve de verificação de existência e de entrada
                    // da resolução.
                    auto nokiMethodCandidates =
                        collectNokiMethodCandidates(
                            classDefinition,
                            functionName,
                            false
                        );

                    if (nokiMethodCandidates.empty())
                    {
                        throw std::runtime_error(
                            "Method '" + functionName +
                            "' not found in Noki class '" +
                            classDefinition.getClassName() + "'."
                        );
                    }

                    return resolveAndCallNokiMethod(
                        std::move(nokiMethodCandidates),
                        node,
                        functionName,
                        classDefinition,
                        *instance,
                        false,
                        false
                    );
                }

                RuntimeObjectType* type =
                    runtime.objects.findType(
                        object->getTypeID()
                    );

                if (type == nullptr)
                {
                    return {
                        RuntimeValue(nullptr),
                        FlowControl::NONE
                    };
                }

                const BuiltinEntry* method =
                    type->findMethod(
                        functionName
                    );

                if (method != nullptr)
                {
                    FlowControl callControl =
                        FlowControl::NONE;

                    RuntimeValue result =
                        std::visit(
                            [&](const auto& func)
                                -> RuntimeValue
                            {
                                using T =
                                    std::decay_t<
                                        decltype(func)
                                    >;

                                if constexpr (
                                    std::is_same_v<
                                        T,
                                        BuiltinFunc
                                    >
                                )
                                {
                                    std::vector<
                                        RuntimeValue
                                    > args;

                                    args.reserve(
                                        node.children.size()
                                    );

                                    args.push_back(
                                        *receiver
                                    );

                                    for (
                                        size_t i = 1;
                                        i < node.children.size();
                                        ++i
                                    )
                                    {
                                        EvalResult argument =
                                            eval(
                                                *node.children[i]
                                            );

                                        if (
                                            argument.control ==
                                            FlowControl::EXIT
                                        )
                                        {
                                            callControl =
                                                FlowControl::EXIT;

                                            return RuntimeValue(nullptr);
                                        }

                                        if (
                                            argument.control !=
                                            FlowControl::NONE
                                        )
                                        {
                                            throw std::runtime_error(
                                                "Invalid control flow "
                                                "in function argument."
                                            );
                                        }

                                        args.push_back(
                                            std::move(
                                                argument.value
                                            )
                                        );
                                    }

                                    return func(args);
                                }
                                else if constexpr (
                                    std::is_same_v<
                                        T,
                                        BuiltinMutFunc
                                    >
                                )
                                {
                                    std::vector<
                                        RuntimeValue
                                    > temporaries;

                                    std::vector<
                                        RuntimeValue*
                                    > args;

                                    temporaries.reserve(
                                        node.children.size() - 1
                                    );

                                    args.reserve(
                                        node.children.size()
                                    );

                                    args.push_back(
                                        receiver
                                    );

                                    for (
                                        size_t i = 1;
                                        i < node.children.size();
                                        ++i
                                    )
                                    {
                                        FlowControl lvalueControl =
                                            FlowControl::NONE;

                                        RuntimeValue* reference =
                                            resolveLValue(
                                                *node.children[i],
                                                lvalueControl
                                            );

                                        if (
                                            lvalueControl ==
                                            FlowControl::EXIT
                                        )
                                        {
                                            callControl =
                                                FlowControl::EXIT;

                                            return RuntimeValue(nullptr);
                                        }

                                        if (
                                            reference != nullptr
                                        )
                                        {
                                            args.push_back(
                                                reference
                                            );
                                        }
                                        else
                                        {
                                            EvalResult argument =
                                                eval(
                                                    *node.children[i]
                                                );

                                            if (
                                                argument.control ==
                                                FlowControl::EXIT
                                            )
                                            {
                                                callControl =
                                                    FlowControl::EXIT;

                                                return RuntimeValue(nullptr);
                                            }

                                            if (
                                                argument.control !=
                                                FlowControl::NONE
                                            )
                                            {
                                                throw std::runtime_error(
                                                    "Invalid control flow "
                                                    "in function argument."
                                                );
                                            }

                                            temporaries.push_back(
                                                std::move(
                                                    argument.value
                                                )
                                            );

                                            args.push_back(
                                                &temporaries.back()
                                            );
                                        }
                                    }

                                    return func(args);
                                }
                            },
                            method->function
                        );

                    if (callControl == FlowControl::EXIT)
                    {
                        return {
                            RuntimeValue(nullptr),
                            FlowControl::EXIT
                        };
                    }

                    return {
                        std::move(result),
                        FlowControl::NONE
                    };
                }
            }
            /*
            * RuntimeValue intrínseco:
            * resolver pelo RuntimeValueTypeID.
            */
            else
            {
                const RuntimeValueTypeID typeID =
                    receiver->getTypeID();

                RuntimeValueType* type =
                    runtime.objects.findValueType(
                        typeID
                    );

                if (type == nullptr)
                {
                    return {
                        RuntimeValue(nullptr),
                        FlowControl::NONE
                    };
                }

                const BuiltinEntry* method =
                    type->findMethod(
                        functionName
                    );

                if (method != nullptr)
                {
                    FlowControl callControl =
                        FlowControl::NONE;

                    RuntimeValue result =
                        std::visit(
                            [&](const auto& func)
                                -> RuntimeValue
                            {
                                using T =
                                    std::decay_t<
                                        decltype(func)
                                    >;

                                if constexpr (
                                    std::is_same_v<
                                        T,
                                        BuiltinFunc
                                    >
                                )
                                {
                                    std::vector<
                                        RuntimeValue
                                    > args;

                                    args.reserve(
                                        node.children.size()
                                    );

                                    args.push_back(
                                        *receiver
                                    );

                                    for (
                                        size_t i = 1;
                                        i < node.children.size();
                                        ++i
                                    )
                                    {
                                        EvalResult argument =
                                            eval(
                                                *node.children[i]
                                            );

                                        if (
                                            argument.control ==
                                            FlowControl::EXIT
                                        )
                                        {
                                            callControl =
                                                FlowControl::EXIT;

                                            return RuntimeValue(nullptr);
                                        }

                                        if (
                                            argument.control !=
                                            FlowControl::NONE
                                        )
                                        {
                                            throw std::runtime_error(
                                                "Invalid control flow "
                                                "in function argument."
                                            );
                                        }

                                        args.push_back(
                                            std::move(
                                                argument.value
                                            )
                                        );
                                    }

                                    return func(args);
                                }
                                else if constexpr (
                                    std::is_same_v<
                                        T,
                                        BuiltinMutFunc
                                    >
                                )
                                {
                                    std::vector<
                                        RuntimeValue
                                    > temporaries;

                                    std::vector<
                                        RuntimeValue*
                                    > args;

                                    temporaries.reserve(
                                        node.children.size() - 1
                                    );

                                    args.reserve(
                                        node.children.size()
                                    );

                                    args.push_back(
                                        receiver
                                    );

                                    for (
                                        size_t i = 1;
                                        i < node.children.size();
                                        ++i
                                    )
                                    {
                                        FlowControl lvalueControl =
                                            FlowControl::NONE;

                                        RuntimeValue* reference =
                                            resolveLValue(
                                                *node.children[i],
                                                lvalueControl
                                            );

                                        if (
                                            lvalueControl ==
                                            FlowControl::EXIT
                                        )
                                        {
                                            callControl =
                                                FlowControl::EXIT;

                                            return RuntimeValue(nullptr);
                                        }

                                        if (
                                            reference != nullptr
                                        )
                                        {
                                            args.push_back(
                                                reference
                                            );
                                        }
                                        else
                                        {
                                            EvalResult argument =
                                                eval(
                                                    *node.children[i]
                                                );

                                            if (
                                                argument.control ==
                                                FlowControl::EXIT
                                            )
                                            {
                                                callControl =
                                                    FlowControl::EXIT;

                                                return RuntimeValue(nullptr);
                                            }

                                            if (
                                                argument.control !=
                                                FlowControl::NONE
                                            )
                                            {
                                                throw std::runtime_error(
                                                    "Invalid control flow "
                                                    "in function argument."
                                                );
                                            }

                                            temporaries.push_back(
                                                std::move(
                                                    argument.value
                                                )
                                            );

                                            args.push_back(
                                                &temporaries.back()
                                            );
                                        }
                                    }

                                    return func(args);
                                }
                            },
                            method->function
                        );

                    if (callControl == FlowControl::EXIT)
                    {
                        return {
                            RuntimeValue(nullptr),
                            FlowControl::EXIT
                        };
                    }

                    return {
                        std::move(result),
                        FlowControl::NONE
                    };
                }
            }
        }

        /*
        * Não era RuntimeObject nem RuntimeValue:
        * continuar com o mecanismo atual de biblioteca C++.
        */
        const ASTNode& libraryNode =
            objectNode;

        if (libraryNode.getType() != TypeNode::VARIABLE)
        {
            return {
                RuntimeValue(nullptr),
                FlowControl::NONE
            };
        }

        const std::string libraryName(
            libraryNode.getString()
        );

        Library* library =
            runtime.libraries.findLibrary(
                libraryName
            );

        if (library == nullptr)
        {
            return {
                RuntimeValue(nullptr),
                FlowControl::NONE
            };
        }

        if (
            !runtime.libraries.isImported(
                libraryName
            )
        )
        {
            throw std::runtime_error(
                "Library '" +
                libraryName +
                "' is not imported."
            );
        }

        auto it =
            library->functions.find(
                functionName
            );

        if (it == library->functions.end())
        {
            throw std::runtime_error(
                "Function '" +
                functionName +
                "' not found in library '" +
                libraryName +
                "'."
            );
        }

        FlowControl callControl =
            FlowControl::NONE;

        RuntimeValue result =
            std::visit(
                [&](const auto& func) -> RuntimeValue
                {
                    using T =
                        std::decay_t<
                            decltype(func)
                        >;

                    if constexpr (
                        std::is_same_v<
                            T,
                            BuiltinFunc
                        >
                    )
                    {
                        std::vector<RuntimeValue> args;

                        args.reserve(
                            node.children.size() - 1
                        );

                        for (
                            size_t i = 1;
                            i < node.children.size();
                            ++i
                        )
                        {
                            EvalResult argument =
                                eval(
                                    *node.children[i]
                                );

                            if (
                                argument.control ==
                                FlowControl::EXIT
                            )
                            {
                                callControl =
                                    FlowControl::EXIT;

                                return RuntimeValue(nullptr);
                            }

                            if (
                                argument.control !=
                                FlowControl::NONE
                            )
                            {
                                throw std::runtime_error(
                                    "Invalid control flow "
                                    "in function argument."
                                );
                            }

                            args.push_back(
                                std::move(
                                    argument.value
                                )
                            );
                        }

                        return func(args);
                    }
                    else if constexpr (
                        std::is_same_v<
                            T,
                            BuiltinMutFunc
                        >
                    )
                    {
                        std::vector<
                            RuntimeValue
                        > temporaries;

                        std::vector<
                            RuntimeValue*
                        > args;

                        temporaries.reserve(
                            node.children.size() - 1
                        );

                        args.reserve(
                            node.children.size() - 1
                        );

                        for (
                            size_t i = 1;
                            i < node.children.size();
                            ++i
                        )
                        {
                            FlowControl lvalueControl =
                                FlowControl::NONE;

                            RuntimeValue* reference =
                                resolveLValue(
                                    *node.children[i],
                                    lvalueControl
                                );

                            if (
                                lvalueControl ==
                                FlowControl::EXIT
                            )
                            {
                                callControl =
                                    FlowControl::EXIT;

                                return RuntimeValue(nullptr);
                            }

                            if (reference != nullptr)
                            {
                                args.push_back(
                                    reference
                                );
                            }
                            else
                            {
                                EvalResult argument =
                                    eval(
                                        *node.children[i]
                                    );

                                if (
                                    argument.control ==
                                    FlowControl::EXIT
                                )
                                {
                                    callControl =
                                        FlowControl::EXIT;

                                    return RuntimeValue(nullptr);
                                }

                                if (
                                    argument.control !=
                                    FlowControl::NONE
                                )
                                {
                                    throw std::runtime_error(
                                        "Invalid control flow "
                                        "in function argument."
                                    );
                                }

                                temporaries.push_back(
                                    std::move(
                                        argument.value
                                    )
                                );

                                args.push_back(
                                    &temporaries.back()
                                );
                            }
                        }

                        return func(args);
                    }
                },
                it->second.function
            );

        if (callControl == FlowControl::EXIT)
        {
            return {
                RuntimeValue(nullptr),
                FlowControl::EXIT
            };
        }

        return {
            std::move(result),
            FlowControl::NONE
        };
    }

    throw std::runtime_error(
        "Invalid calling of a function '" +
        std::string(target.getString()) +
        "'."
    );
}

EvalResult Interpreter::evalUni(const ASTNode& node) {

    EvalResult resultvalue = eval(*node.children[0]);
    auto value = std::move(resultvalue.value);

    switch (node.getOp()) {
        case ASTNode::NEGATIVE:
        {
            if (value.is<bool>())
                return {RuntimeValue(!value.get<bool>()),FlowControl::NONE};
            else if (value.is<int64_t>())
                return {RuntimeValue(-(value.get<int64_t>())),FlowControl::NONE};
            else if (value.is<double>())
                return {RuntimeValue(-(value.get<double>())),FlowControl::NONE};
            else
                return {RuntimeValue(nullptr),FlowControl::NONE};
        }
    }
    return {RuntimeValue(nullptr),FlowControl::NONE};

}

EvalResult Interpreter::evalMove(const ASTNode& node)
{
    if (node.children.size() != 2)
    {
        throw std::runtime_error(
            "Invalid move expression."
        );
    }

    const ASTNode& target =
        *node.children[0];

    const ASTNode& source =
        *node.children[1];

    if (target.getType() != TypeNode::VARIABLE)
    {
        throw std::runtime_error(
            "Move destination must be a variable."
        );
    }

    const std::string targetName(
        target.getString()
    );

    /*
     * Primeiro obtemos o novo valor.
     *
     * Se o RHS for uma variável, fazemos o move
     * diretamente do RuntimeValue armazenado nessa
     * variável, sem passar por evalVar() e portanto
     * sem fazer clone().
     */
    RuntimeValue value;

    if (source.getType() == TypeNode::VARIABLE)
    {
        const std::string sourceName(
            source.getString()
        );

        if (targetName == sourceName)
        {
            throw std::runtime_error(
                "Cannot move a variable into itself: " +
                sourceName
            );
        }

        RuntimeValue* sourceValue =
            runtime.current->findVar(sourceName);

        if (sourceValue == nullptr)
        {
            throw std::runtime_error(
                "Unknown variable: " +
                sourceName
            );
        }

        value =
            std::move(*sourceValue);

        if (!runtime.current->removeVar(sourceName))
        {
            throw std::runtime_error(
                "Failed to remove moved variable: " +
                sourceName
            );
        }
    }
    else
    {
        EvalResult result =
            eval(source);

        if (
            result.control !=
            FlowControl::NONE
        )
        {
            throw std::runtime_error(
                "Invalid control flow inside move expression."
            );
        }

        value =
            std::move(result.value);
    }

    /*
     * O destino perde completamente o valor anterior.
     */
    runtime.current->removeVar(
        targetName
    );

    /*
     * O novo valor passa para o destino por move.
     */
    runtime.current->createVar(
        targetName,
        std::move(value)
    );

    return {
        runtime.current->getVar(targetName),
        FlowControl::NONE
    };
}

EvalResult Interpreter::evalBlock(const ASTNode& node)
{
    runtime.pushEnvironment();

    struct EnvironmentGuard
    {
        ~EnvironmentGuard()
        {
            runtime.popEnvironment();
        }
    } environmentGuard;

    EvalResult result{
        RuntimeValue(nullptr),
        FlowControl::NONE
    };

    for (const auto& child : node.children)
    {
        result = eval(*child);

        if (result.control != FlowControl::NONE)
            return result;
    }

    return result;
}

EvalResult Interpreter::evalIf(const ASTNode& node)
{
    EvalResult cond = eval(*node.children[0]); //def-left

    /*
    caso nao seja bool caira sempre para o null pq todas as comparaçoes dao bool  
    */
    
    if (cond.control == FlowControl::EXIT) return cond;

    if (cond.control != FlowControl::NONE)
    {
        throw std::runtime_error(
            "Invalid control flow in if condition."
        );
    }    

    bool result = false; //deixar inicializado por padrao

    if (cond.value.is<bool>()) {
        result = cond.value.get<bool>();
    } else {
        return {
            RuntimeValue(nullptr),
            FlowControl::NONE
        };
    }
     
    if (result) return eval(*node.children[1]);

    //se tiver else:
    if (node.children.size() == 3)
        return eval(*node.children[2]);

    return {
        RuntimeValue(nullptr),
        FlowControl::NONE
    }; //failsafe
}

EvalResult Interpreter::evalWhile(const ASTNode& node)
{
    EvalResult result{
        RuntimeValue(nullptr),
        FlowControl::NONE
    };

    EvalResult cond = eval(*node.children[0]);

    if (cond.control == FlowControl::EXIT) return cond;

    if (cond.control != FlowControl::NONE)
    {
        throw std::runtime_error(
            "Invalid control flow in while condition."
        );
    }

    while (
        RuntimeValue::runtimeValueToBool(
            cond.value
        )
    )
    {
        result = eval(*node.children[1]);

        if (result.control == FlowControl::BREAK)
        {
            return {
                RuntimeValue(nullptr),
                FlowControl::NONE
            };
        }

        if (result.control == FlowControl::CONTINUE)
        {
            cond = eval(*node.children[0]);

            if (cond.control == FlowControl::EXIT) return cond;

            if (cond.control != FlowControl::NONE)
            {
                throw std::runtime_error(
                    "Invalid control flow in while condition."
                );
            }

            continue;
        }

        if (result.control == FlowControl::RETURN)
        {
            return result;
        }

        cond = eval(*node.children[0]);

        if (cond.control == FlowControl::EXIT) return cond;

        if (cond.control != FlowControl::NONE)
        {
            throw std::runtime_error(
                "Invalid control flow in while condition."
            );
        }
    }

    return {
        std::move(result.value),
        FlowControl::NONE
    };
}

EvalResult Interpreter::callIteratorMethod(
    NokiClassInstance& instance,
    const std::string& methodName
)
{
    const NokiClass& classDefinition =
        getCanonicalNokiClass(instance);

    auto candidates = collectNokiMethodCandidates(
        classDefinition,
        methodName,
        false
    );

    if (candidates.empty())
    {
        throw std::runtime_error(
            "Noki iterator class '" + classDefinition.getClassName() +
            "' must implement public method " + methodName + "()."
        );
    }

    auto callNode = ASTNode::ast_newFunctionCall(
        ASTNode::ast_newVar(methodName)
    );

    return resolveAndCallNokiMethod(
        std::move(candidates),
        *callNode,
        methodName,
        classDefinition,
        instance,
        false,
        false
    );
}

EvalResult Interpreter::createIterator(RuntimeValue iterable)
{
    if (iterable.isVector())
    {
        auto values = std::move(
            iterable.get<std::unique_ptr<RuntimeValue_Vector>>()
        );

        if (values == nullptr)
        {
            throw std::runtime_error(
                "Cannot iterate over a null vector."
            );
        }

        auto iterator =
            runtime.objects.createObject<RuntimeVectorIterator>(
                runtime.getIteratorTypeID(),
                std::move(values)
            );

        return {
            RuntimeValue::fromObject(std::move(iterator)),
            FlowControl::NONE
        };
    }

    if (!iterable.isObject() || iterable.getObject() == nullptr)
    {
        throw std::runtime_error(
            "The expression after 'in' must be an iterable object or vector."
        );
    }

    RuntimeObject* iterableObject =
        resolveRuntimeObjectReference(iterable.getObject());

    // Calling iter() on an iterator returns that iterator. Its value
    // semantics still apply: evaluating a variable may have cloned it.
    if (
        dynamic_cast<RuntimeIterator*>(iterableObject) != nullptr ||
        dynamic_cast<RuntimeNokiIterator*>(iterableObject) != nullptr
    )
    {
        return {
            std::move(iterable),
            FlowControl::NONE
        };
    }

    if (auto* range = dynamic_cast<RuntimeRange*>(iterableObject))
    {
        auto iterator =
            runtime.objects.createObject<RuntimeRangeIterator>(
                runtime.getIteratorTypeID(),
                range->getStart(),
                range->getStep(),
                range->getCount()
            );

        return {
            RuntimeValue::fromObject(std::move(iterator)),
            FlowControl::NONE
        };
    }

    auto* instance =
        dynamic_cast<NokiClassInstance*>(iterableObject);

    if (instance == nullptr)
    {
        throw std::runtime_error(
            "Object is not iterable: expected a vector, Range or Noki class instance."
        );
    }

    // Invoke __iter__ through the existing Noki method resolver.
    EvalResult iterResult =
        callIteratorMethod(*instance, "__iter__");

    if (iterResult.control == FlowControl::EXIT)
        return iterResult;

    if (iterResult.control != FlowControl::NONE)
    {
        throw std::runtime_error(
            "Invalid control flow returned by __iter__()."
        );
    }

    RuntimeValue iteratorValue = std::move(iterResult.value);

    if (!iteratorValue.isObject() || iteratorValue.getObject() == nullptr)
    {
        throw std::runtime_error(
            "__iter__() must return a Noki object implementing __next__()."
        );
    }

    RuntimeObject* iteratorObject =
        resolveRuntimeObjectReference(iteratorValue.getObject());

    // __iter__ may return a native iterator too, for example
    // `return iter(range(0, limit))`. Native iterators already implement
    // the runtime protocol; Noki class instances implement __next__().
    const bool nativeIterator =
        dynamic_cast<RuntimeIterator*>(iteratorObject) != nullptr ||
        dynamic_cast<RuntimeNokiIterator*>(iteratorObject) != nullptr;

    if (!nativeIterator)
    {
        auto* iteratorInstance =
            dynamic_cast<NokiClassInstance*>(iteratorObject);

        if (iteratorInstance == nullptr)
        {
            throw std::runtime_error(
                "__iter__() must return an iterator or a Noki class instance."
            );
        }

        const NokiClass& iteratorClass =
            getCanonicalNokiClass(*iteratorInstance);

        if (
            collectNokiMethodCandidates(
                iteratorClass,
                "__next__",
                false
            ).empty()
        )
        {
            throw std::runtime_error(
                "Object returned by __iter__() does not implement __next__()."
            );
        }
    }

    const bool iteratorIsOwner =
        !nativeIterator && iteratorObject == iterableObject;

    // Keep the evaluated iterable alive when __iter__ returns `this`.
    auto iterator =
        runtime.objects.createObject<RuntimeNokiIterator>(
            runtime.getIteratorTypeID(),
            std::move(iterable),
            std::move(iteratorValue),
            iteratorIsOwner
        );

    return {
        RuntimeValue::fromObject(std::move(iterator)),
        FlowControl::NONE
    };
}

EvalResult Interpreter::advanceIterator(RuntimeValue& iteratorValue)
{
    if (!iteratorValue.isObject() || iteratorValue.getObject() == nullptr)
    {
        throw std::runtime_error(
            "next() expects an iterator returned by iter()."
        );
    }

    RuntimeObject* iteratorObject =
        resolveRuntimeObjectReference(iteratorValue.getObject());

    if (auto* nativeIterator =
        dynamic_cast<RuntimeIterator*>(iteratorObject))
    {
        return {
            nativeIterator->next(),
            FlowControl::NONE
        };
    }

    auto* nokiIterator =
        dynamic_cast<RuntimeNokiIterator*>(iteratorObject);

    if (nokiIterator == nullptr)
    {
        throw std::runtime_error(
            "next() expects an iterator returned by iter()."
        );
    }

    if (nokiIterator->isFinished())
    {
        return {
            RuntimeValue(nullptr),
            FlowControl::NONE
        };
    }

    RuntimeValue& targetValue =
        nokiIterator->getIteratorValue();

    if (!targetValue.isObject() || targetValue.getObject() == nullptr)
    {
        throw std::runtime_error(
            "Noki iterator target is no longer valid."
        );
    }

    RuntimeObject* targetObject =
        resolveRuntimeObjectReference(targetValue.getObject());

    EvalResult nextResult{
        RuntimeValue(nullptr),
        FlowControl::NONE
    };

    if (auto* nativeTarget =
        dynamic_cast<RuntimeIterator*>(targetObject))
    {
        nextResult.value = nativeTarget->next();
    }
    else if (
        dynamic_cast<RuntimeNokiIterator*>(targetObject) != nullptr
    )
    {
        nextResult = advanceIterator(targetValue);
    }
    else if (auto* targetInstance =
        dynamic_cast<NokiClassInstance*>(targetObject))
    {
        nextResult =
            callIteratorMethod(*targetInstance, "__next__");
    }
    else
    {
        throw std::runtime_error(
            "Noki iterator target does not implement the iterator protocol."
        );
    }

    if (
        nextResult.control == FlowControl::NONE &&
        nextResult.value.is<void*>() &&
        nextResult.value.get<void*>() == nullptr
    )
    {
        nokiIterator->markFinished();
    }

    return nextResult;
}

EvalResult Interpreter::evalFor(const ASTNode& node)
{
    if (
        node.children.size() != 3 ||
        node.children[0] == nullptr ||
        node.children[1] == nullptr ||
        node.children[2] == nullptr ||
        node.children[0]->getType() != TypeNode::VARIABLE ||
        node.children[2]->getType() != TypeNode::BLOCK
    )
    {
        throw std::runtime_error(
            "Syntax error: Invalid for-loop syntax tree."
        );
    }

    // Evaluate the iterable exactly once. Existing iterators are the
    // exception to value-copy semantics: a for-loop over an iterator must
    // continue its current state, not iterate a deep clone of that state.
    RuntimeValue iterableValue;
    bool preservedIteratorIdentity = false;

    const ASTNode& iterableNode = *node.children[1];

    if (
        iterableNode.getType() == TypeNode::VARIABLE ||
        iterableNode.getType() == TypeNode::MEMBER_ACCESS ||
        iterableNode.getType() == TypeNode::INDEX
    )
    {
        FlowControl lvalueControl = FlowControl::NONE;
        RuntimeValue* iterableLValue =
            resolveLValue(iterableNode, lvalueControl);

        if (lvalueControl == FlowControl::EXIT)
        {
            return {
                RuntimeValue(nullptr),
                FlowControl::EXIT
            };
        }

        if (
            iterableLValue != nullptr &&
            iterableLValue->isObject() &&
            iterableLValue->getObject() != nullptr
        )
        {
            RuntimeObject* targetObject =
                resolveRuntimeObjectReference(
                    iterableLValue->getObject()
                );

            const bool isIterator =
                dynamic_cast<RuntimeIterator*>(targetObject) != nullptr ||
                dynamic_cast<RuntimeNokiIterator*>(targetObject) != nullptr;
            const bool isNokiInstance =
                dynamic_cast<NokiClassInstance*>(targetObject) != nullptr;

            if (isIterator || isNokiInstance)
            {
                if (dynamic_cast<RuntimeObjectReference*>(
                        iterableLValue->getObject()) != nullptr)
                {
                    iterableValue = *iterableLValue;
                }
                else
                {
                    auto reference =
                        runtime.objects.createObject<RuntimeObjectReference>(
                            runtime.getObjectReferenceTypeID(),
                            targetObject->getInstanceID()
                        );

                    iterableValue = RuntimeValue::fromObject(
                        std::move(reference)
                    );
                }

                // Iterators and user-defined iterable objects are stateful:
                // preserve their existing identity rather than iterating a
                // deep clone. Vectors and immutable Range keep value semantics.
                preservedIteratorIdentity = true;
            }
        }
    }

    if (!preservedIteratorIdentity)
    {
        EvalResult iterableResult = eval(iterableNode);

        if (iterableResult.control == FlowControl::EXIT)
            return iterableResult;

        if (iterableResult.control != FlowControl::NONE)
        {
            throw std::runtime_error(
                "Loop error: Invalid control flow in for-loop iterable."
            );
        }

        iterableValue = std::move(iterableResult.value);
    }

    EvalResult iteratorResult =
        createIterator(std::move(iterableValue));

    if (iteratorResult.control == FlowControl::EXIT)
        return iteratorResult;

    RuntimeValue iterator = std::move(iteratorResult.value);

    const std::string variableName(
        node.children[0]->getString()
    );

    // The loop variable has its own scope and is overwritten before
    // each body execution, regardless of assignments made in the body.
    runtime.pushEnvironment();

    struct EnvironmentGuard
    {
        ~EnvironmentGuard()
        {
            runtime.popEnvironment();
        }
    } environmentGuard;

    runtime.current->createVar(
        variableName,
        RuntimeValue(nullptr)
    );

    while (true)
    {
        EvalResult nextResult = advanceIterator(iterator);

        if (nextResult.control == FlowControl::EXIT)
            return nextResult;

        if (nextResult.control != FlowControl::NONE)
        {
            throw std::runtime_error(
                "Invalid control flow returned by iterator."
            );
        }

        RuntimeValue value = std::move(nextResult.value);

        // null is the agreed public end-of-iteration marker.
        if (value.is<void*>() && value.get<void*>() == nullptr)
            break;

        runtime.current->assignVar(
            variableName,
            std::move(value)
        );

        EvalResult bodyResult = eval(*node.children[2]);

        if (bodyResult.control == FlowControl::BREAK)
        {
            return {
                RuntimeValue(nullptr),
                FlowControl::NONE
            };
        }

        if (bodyResult.control == FlowControl::CONTINUE)
            continue;

        if (
            bodyResult.control == FlowControl::RETURN ||
            bodyResult.control == FlowControl::EXIT
        )
        {
            return bodyResult;
        }

        if (bodyResult.control != FlowControl::NONE)
        {
            throw std::runtime_error(
                "Invalid control flow inside for-loop body."
            );
        }
    }

    return {
        RuntimeValue(nullptr),
        FlowControl::NONE
    };
}

EvalResult Interpreter::evalImport(const ASTNode& node)
{
    const std::string name(node.getString());

    // Primeiro, tentar importar uma biblioteca C++.
    if (runtime.libraries.importLibrary(name))
    {
        return {
            RuntimeValue(true),
            FlowControl::NONE
        };
    }

    // Depois, tentar importar uma biblioteca Noki.
    const NokiLibraryImportResult result =
        runtime.libraries.importNokiLibrary(name);

    switch (result)
    {
        case NokiLibraryImportResult::IMPORTED:
            return {
                RuntimeValue(true),
                FlowControl::NONE
            };

        case NokiLibraryImportResult::EXIT:
            return {
                RuntimeValue(nullptr),
                FlowControl::EXIT
            };

        case NokiLibraryImportResult::NOT_FOUND:
            throw std::runtime_error(
                "Library not found: " + name
            );
    }

    throw std::runtime_error(
        "Invalid Noki library import result."
    );
}

EvalResult Interpreter::evalMemberAccess(const ASTNode& node)
{
    if (
        node.children.size() != 2 ||
        node.children[0] == nullptr ||
        node.children[1] == nullptr
    )
    {
        return {
            RuntimeValue(nullptr),
            FlowControl::NONE
        };
    }

    const ASTNode& objectNode = *node.children[0];
    const ASTNode& memberNode = *node.children[1];

    if (memberNode.getType() != TypeNode::VARIABLE)
    {
        return {
            RuntimeValue(nullptr),
            FlowControl::NONE
        };
    }

    const std::string memberName(
        memberNode.getString()
    );

    /*
     * 1. Resolver campos de instâncias.
     *
     * resolveLValue trata a identidade da instância,
     * a validação do campo e as regras de acesso.
     */
    FlowControl control = FlowControl::NONE;

    RuntimeValue* fieldValue =
        resolveLValue(node, control);

    if (control == FlowControl::EXIT)
    {
        return {
            RuntimeValue(nullptr),
            FlowControl::EXIT
        };
    }

    if (fieldValue != nullptr)
    {
        return {
            *fieldValue,
            FlowControl::NONE
        };
    }

    /*
     * 2. Resolver classes aninhadas.
     *
     * Exemplos:
     *     Outer.Inner
     *     Outer.Inner.Deep
     *     dummyA.Outer.Inner
     *
     * A expressão à esquerda pode ser uma variável que contém
     * NokiClass ou outra expressão MEMBER_ACCESS que resolve
     * para uma definição de classe.
     */
    RuntimeValue evaluatedBase;
    RuntimeValue* baseValue = nullptr;

    if (objectNode.getType() == TypeNode::VARIABLE)
    {
        baseValue =
            runtime.current->findVar(
                std::string(objectNode.getString())
            );
    }
    else if (
        objectNode.getType() == TypeNode::MEMBER_ACCESS
    )
    {
        EvalResult baseResult = eval(objectNode);

        if (baseResult.control == FlowControl::EXIT)
            return baseResult;

        if (baseResult.control != FlowControl::NONE)
        {
            throw std::runtime_error(
                "Invalid control flow while resolving "
                "a nested Noki class."
            );
        }

        evaluatedBase = std::move(baseResult.value);
        baseValue = &evaluatedBase;
    }

    if (
        baseValue != nullptr &&
        baseValue->isObject()
    )
    {
        auto* parentClass =
            dynamic_cast<NokiClass*>(
                baseValue->getObject()
            );

        if (parentClass != nullptr)
        {
            RuntimeValue* nestedValue =
                parentClass->findNestedClass(memberName);

            if (nestedValue == nullptr)
            {
                throw std::runtime_error(
                    "Nested class '" + memberName +
                    "' not found in class '" +
                    parentClass->getClassName() + "'."
                );
            }

            auto* nestedClass =
                dynamic_cast<NokiClass*>(
                    nestedValue->getObject()
                );

            if (
                nestedClass == nullptr ||
                !nestedClass->isCanonical()
            )
            {
                throw std::runtime_error(
                    "Invalid nested Noki class definition."
                );
            }

            if (
                !canAccessNestedNokiClass(
                    *parentClass,
                    *nestedClass
                )
            )
            {
                throw std::runtime_error(
                    "ACCESS DENIED: cannot access nested class '" +
                    memberName + "'."
                );
            }

            /*
             * A cópia do RuntimeValue cria uma referência
             * registada para a mesma definição canónica.
             * Não duplica a AST da classe.
             */
            return {
                *nestedValue,
                FlowControl::NONE
            };
        }
    }

    /*
     * 3. Resolver membros exportados por bibliotecas .noki.
     *
     * Este caminho só se aplica quando o receiver é o nome
     * simples de um módulo importado.
     */
    if (objectNode.getType() != TypeNode::VARIABLE)
    {
        return {
            RuntimeValue(nullptr),
            FlowControl::NONE
        };
    }

    const std::string moduleName(
        objectNode.getString()
    );

    Library* library =
        runtime.libraries.findLibrary(moduleName);

    if (
        library == nullptr ||
        !runtime.libraries.isImported(moduleName)
    )
    {
        return {
            RuntimeValue(nullptr),
            FlowControl::NONE
        };
    }

    auto moduleIt =
        library->nokiModules.find(moduleName);

    if (
        moduleIt == library->nokiModules.end() ||
        moduleIt->second == nullptr
    )
    {
        return {
            RuntimeValue(nullptr),
            FlowControl::NONE
        };
    }

    Environment* moduleEnvironment =
        moduleIt->second->getEnvironment();

    if (moduleEnvironment == nullptr)
    {
        throw std::runtime_error(
            "Noki module has no environment: " +
            moduleName
        );
    }

    RuntimeValue* moduleValue =
        moduleEnvironment->findLocalVar(memberName);

    if (moduleValue == nullptr)
    {
        return {
            RuntimeValue(nullptr),
            FlowControl::NONE
        };
    }

    return {
        *moduleValue,
        FlowControl::NONE
    };
}

EvalResult Interpreter::evalVector(const ASTNode& node)
{
    auto vector = std::make_unique<RuntimeValue_Vector>();

    for (const auto& child : node.children)
    {
        EvalResult rvalue = eval(*child);

        if (rvalue.control != FlowControl::NONE)
        {
            throw std::runtime_error(
                "Invalid control flow inside vector expression."
            );
        }

        vector->pushback(
            std::move(rvalue.value)
        );
    }

    return {
        RuntimeValue(std::move(vector)),
        FlowControl::NONE
    };
}

EvalResult Interpreter::evalIndex(const ASTNode& node)
{
    if (node.children.size() != 2)
    {
        return {
            RuntimeValue(nullptr),
            FlowControl::NONE
        };
    }

    EvalResult objectResult =
        eval(*node.children[0]);

    if (objectResult.control != FlowControl::NONE)
    {
        throw std::runtime_error(
            "Invalid control flow inside index expression."
        );
    }

    EvalResult indexResult =
        eval(*node.children[1]);

    if (indexResult.control != FlowControl::NONE)
    {
        throw std::runtime_error(
            "Invalid control flow inside index expression."
        );
    }

    RuntimeValue object = std::move(objectResult.value);
    RuntimeValue index = std::move(indexResult.value);

    if (!index.is<int64_t>())
    {
        return {
            RuntimeValue(nullptr),
            FlowControl::NONE
        };
    }

    if (object.isObject())
    {
        auto* range =
            dynamic_cast<RuntimeRange*>(object.getObject());

        if (range != nullptr)
        {
            try
            {
                return {
                    RuntimeValue(range->at(index.get<int64_t>())),
                    FlowControl::NONE
                };
            }
            catch (const std::out_of_range&)
            {
                return {
                    RuntimeValue(nullptr),
                    FlowControl::NONE
                };
            }
        }
    }

    if (!object.isVector())
    {
        return {
            RuntimeValue(nullptr),
            FlowControl::NONE
        };
    }

    auto* vector = object.getVector();

    if (vector == nullptr)
    {
        return {
            RuntimeValue(nullptr),
            FlowControl::NONE
        };
    }

    int64_t indexValue = index.get<int64_t>();

    if (indexValue < 0)
    {
        return {
            RuntimeValue(nullptr),
            FlowControl::NONE
        };
    }

    if (
        static_cast<size_t>(indexValue) >= vector->size()
    )
    {
        return {
            RuntimeValue(nullptr),
            FlowControl::NONE
        };
    }

    return {
        vector->at(static_cast<size_t>(indexValue)),
        FlowControl::NONE
    };
}

EvalResult Interpreter::evalFuncDecl(const ASTNode& node)
{
    if (node.getType() != TypeNode::FUNCTION_DECLARATION)
    {
        return {
            RuntimeValue(nullptr),
            FlowControl::NONE
        };
    }

    if (node.children.size() != 2)
    {
        return {
            RuntimeValue(nullptr),
            FlowControl::NONE
        };
    }

    const ASTNode& nameNode = *node.children[0];
    const ASTNode& bodyNode = *node.children[1];

    if (nameNode.getType() != TypeNode::VARIABLE)
    {
        return {
            RuntimeValue(nullptr),
            FlowControl::NONE
        };
    }

    if (bodyNode.getType() != TypeNode::BLOCK)
    {
        return {
            RuntimeValue(nullptr),
            FlowControl::NONE
        };
    }

    std::string name(nameNode.getString());

    if (name == "iter" || name == "next" || name == "ref")
    {
        throw std::runtime_error(
            "Cannot declare Noki function '" + name +
            "': this name is reserved for a language intrinsic."
        );
    }

    if (runtime.current->existLocalNokiFunction(name))
    {
        throw std::runtime_error(
            "Noki function '" +
            name +
            "' is already declared in this scope."
        );
    }

    const auto& parameters =
        std::get<
            std::unique_ptr<std::vector<FunctionParameter>>
        >(node.as);

    if (!parameters)
    {
        return {
            RuntimeValue(nullptr),
            FlowControl::NONE
        };
    }

    std::vector<FunctionParameter> functionParameters =
        *parameters;

    auto body = ASTNode::ast_clone(bodyNode);

    auto function = std::make_unique<NokiFunction>(
        std::move(name),
        std::move(functionParameters),
        std::move(body)
    );

    const std::string& functionName =
        function->getName();

    runtime.current->createNokiFunction(
        functionName,
        std::move(function)
    );

    return {
        RuntimeValue(nullptr),
        FlowControl::NONE
    };
}

static const ASTNode* findNokiFieldDeclaration(
    const ASTNode& declaration,
    const std::string& fieldName
)
{
    for (const auto& member : declaration.children)
    {
        if (
            member == nullptr ||
            member->getType() !=
                TypeNode::CLASS_FIELD_DECLARATION ||
            member->children.size() < 2 ||
            member->children[0] == nullptr ||
            member->children[0]->getType() !=
                TypeNode::VARIABLE
        )
        {
            continue;
        }

        if (
            std::string(member->children[0]->getString()) ==
            fieldName
        )
        {
            return member.get();
        }
    }

    return nullptr;
}

static const NokiClass& getCanonicalClass(
    const NokiClassInstance& instance
)
{
    const RuntimeObject* object =
        runtime.objects.findInstance(
            instance.getCanonicalDefinitionID()
        );

    const auto* classDefinition =
        dynamic_cast<const NokiClass*>(object);

    if (
        classDefinition == nullptr ||
        !classDefinition->isCanonical()
    )
    {
        throw std::runtime_error(
            "Noki class instance has no valid canonical definition."
        );
    }

    return *classDefinition;
}

static const ASTNode* findNokiFieldDeclaration(
    const NokiClass& startClass,
    const std::string& fieldName,
    const NokiClass*& declaringClass
)
{
    declaringClass = nullptr;

    for (
        const NokiClass* candidate = &startClass;
        candidate != nullptr;
        candidate = candidate->getBaseDefinition()
    )
    {
        const ASTNode* field =
            findNokiFieldDeclaration(
                candidate->getDeclaration(),
                fieldName
            );

        if (field != nullptr)
        {
            declaringClass = candidate;
            return field;
        }
    }

    return nullptr;
}

static const ASTNode* findNokiFieldDeclaration(
    const NokiClassInstance& instance,
    const std::string& fieldName,
    const NokiClass*& declaringClass
)
{
    const NokiClass& classDefinition =
        getCanonicalClass(instance);

    return findNokiFieldDeclaration(
        classDefinition,
        fieldName,
        declaringClass
    );
}

static RuntimeValue defaultNokiFieldValue(
    TypeNode fieldType
)
{
    switch (fieldType)
    {
    case TypeNode::INT:
    case TypeNode::ANYVALUE:
        return RuntimeValue(int64_t{0});

    case TypeNode::FLOAT:
        return RuntimeValue(0.0);

    case TypeNode::BOOL:
        return RuntimeValue(false);

    case TypeNode::STRING:
        return RuntimeValue(std::string{});

    case TypeNode::VECTOR:
        return RuntimeValue(
            std::make_unique<RuntimeValue_Vector>()
        );

    case TypeNode::CLASSTYPE:
    case TypeNode::FUNCTION_TYPE:
        // Referências a instâncias e funções começam a null até
        // o inicializador atribuir um valor.
        return RuntimeValue(nullptr);

    default:
        throw std::runtime_error(
            "Unsupported Noki class field type."
        );
    }
}

static const NokiClass& resolveNokiClassType(
    const std::string& className,
    const NokiClass& declaringClass
)
{
    Environment* moduleEnvironment =
        declaringClass.getModuleEnvironment();

    if (moduleEnvironment == nullptr)
    {
        throw std::runtime_error(
            "Noki class '" + declaringClass.getClassName() +
            "' has no module environment."
        );
    }

    RuntimeValue* value =
        moduleEnvironment->findLocalVar(className);

    if (value == nullptr)
    {
        throw std::runtime_error(
            "Class type '" + className + "' is not defined."
        );
    }

    if (!value->isObject())
    {
        throw std::runtime_error(
            "'" + className + "' is not a Noki class."
        );
    }

    const auto* classType =
        dynamic_cast<const NokiClass*>(value->getObject());

    if (
        classType == nullptr ||
        classType->getCanonicalDefinitionID() ==
            NokiClass::INVALID_CANONICAL_ID
    )
    {
        throw std::runtime_error(
            "'" + className + "' is not a Noki class."
        );
    }

    return *classType;
}

static bool nokiFieldTypeMatches(
    TypeNode fieldType,
    const std::string& classTypeName,
    const NokiClass& declaringClass,
    const RuntimeValue& value
)
{
    switch (fieldType)
    {
    case TypeNode::ANYVALUE:
        return true;

    case TypeNode::INT:
        return value.is<int64_t>();

    case TypeNode::FLOAT:
        return value.is<double>();

    case TypeNode::BOOL:
        return value.is<bool>();

    case TypeNode::STRING:
        return value.is<std::string>();

    case TypeNode::VECTOR:
        return value.isVector();

    case TypeNode::FUNCTION_TYPE:
    {
        if (value.is<void*>())
            return true;

        if (!value.isObject())
            return false;

        const RuntimeObject* object =
            resolveRuntimeObjectReference(value.getObject());
        return dynamic_cast<const FunctionRef*>(object) != nullptr;
    }

    case TypeNode::CLASSTYPE:
    {
        // Por segurança, o valor "zero" de um campo de classe é
        // null, e null é sempre um valor válido para um campo ou
        // parâmetro de tipo de classe.
        if (value.is<void*>())
            return true;

        if (!value.isObject())
            return false;

        const auto* instance =
            dynamic_cast<const NokiClassInstance*>(
                value.getObject()
            );

        if (instance == nullptr)
            return false;

        const NokiClass& expectedClass =
            resolveNokiClassType(
                classTypeName,
                declaringClass
            );

        return
            getCanonicalNokiClass(*instance)
                .isSameOrDerivedFrom(expectedClass);
    }

    default:
        return false;
    }
}

class NokiClassEnvironmentScope
{
public:
    explicit NokiClassEnvironmentScope(
        Environment* moduleEnvironment
    )
        : previous(runtime.current),
          module(moduleEnvironment)
    {
        if (module == nullptr)
        {
            throw std::runtime_error(
                "Noki class has no module environment."
            );
        }

        runtime.current = module;

        try
        {
            runtime.pushEnvironment();
        }
        catch (...)
        {
            runtime.current = previous;
            throw;
        }
    }

    ~NokiClassEnvironmentScope() noexcept
    {
        while (
            runtime.current != nullptr &&
            runtime.current != module &&
            runtime.current != &runtime.global
        )
        {
            try
            {
                runtime.popEnvironment();
            }
            catch (...)
            {
                break;
            }
        }

        runtime.current = previous;
    }

    NokiClassEnvironmentScope(
        const NokiClassEnvironmentScope&
    ) = delete;

    NokiClassEnvironmentScope& operator=(
        const NokiClassEnvironmentScope&
    ) = delete;

private:
    Environment* previous;
    Environment* module;
};

EvalResult Interpreter::instantiateNokiClass(
    const ASTNode& callNode,
    NokiClass& classDefinition)
{
    if (
        callNode.getType() != TypeNode::FUNCTION_CALL ||
        callNode.children.empty()
    )
    {
        throw std::runtime_error(
            "Invalid Noki class construction."
        );
    }

    // Cadeia de herança, da classe base mais antiga até à
    // classe instanciada.
    std::vector<const NokiClass*> chain;

    for (
        const NokiClass* candidate = &classDefinition;
        candidate != nullptr;
        candidate = candidate->getBaseDefinition()
    )
    {
        chain.push_back(candidate);
    }

    std::reverse(chain.begin(), chain.end());

    // Criar a instância sob ownership RAII.
    auto instance =
        runtime.objects.createObject<NokiClassInstance>(
            classDefinition.getClassTypeID(),
            classDefinition.getCanonicalDefinitionID(),
            classDefinition.getModuleEnvironment()
        );

    // Campos declarados por cada classe da cadeia,
    // pela mesma ordem de chain.
    std::vector<std::vector<const ASTNode*>> chainFields(
        chain.size()
    );

    // Primeiro criar todos os campos de toda a cadeia com os
    // valores predefinidos: zero de cada tipo (0, 0.0, false,
    // texto vazio ou vetor vazio). Cada campo existe uma única
    // vez na instância, mesmo quando é herdado.
    for (size_t level = 0; level < chain.size(); ++level)
    {
        const ASTNode& declaration =
            chain[level]->getDeclaration();

        chainFields[level].reserve(declaration.children.size());

        for (const auto& member : declaration.children)
        {
            if (
                member == nullptr ||
                member->getType() !=
                    TypeNode::CLASS_FIELD_DECLARATION
            )
            {
                continue;
            }

            if (
                member->children.size() < 2 ||
                member->children[0] == nullptr ||
                member->children[0]->getType() !=
                    TypeNode::VARIABLE ||
                member->children[1] == nullptr
            )
            {
                throw std::runtime_error(
                    "Invalid Noki class field declaration."
                );
            }

            const std::string fieldName(
                member->children[0]->getString()
            );

            instance->createField(
                fieldName,
                defaultNokiFieldValue(member->getTypeNode())
            );

            chainFields[level].push_back(member.get());
        }
    }

    // Inicializar os campos classe a classe, da base para a
    // derivada, no contexto do módulo da classe que os declara.
    for (size_t level = 0; level < chain.size(); ++level)
    {
        const NokiClass& levelClass = *chain[level];

        NokiClassEnvironmentScope scope(
            levelClass.getModuleEnvironment()
        );

        runtime.current->setExecutionReceiver(
            instance.get(),
            levelClass.getCanonicalDefinitionID()
        );

        // Todas as referências são criadas depois
        // de existirem todos os campos.
        exposeNokiFields(*instance, levelClass);

        // Avaliar os inicializadores pela ordem da declaração.
        for (const ASTNode* field : chainFields[level])
        {
            const std::string fieldName(
                field->children[0]->getString()
            );

            EvalResult initialValue =
                Interpreter::eval(*field->children[1]);

            if (initialValue.control == FlowControl::EXIT)
            {
                return {
                    RuntimeValue(nullptr),
                    FlowControl::EXIT
                };
            }

            if (initialValue.control != FlowControl::NONE)
            {
                throw std::runtime_error(
                    "Invalid control flow in initializer for field '" +
                    fieldName + "'."
                );
            }

            const TypeNode fieldType =
                field->getTypeNode();

            const std::string fieldClassTypeName =
                (
                    fieldType == TypeNode::CLASSTYPE &&
                    field->children.size() == 3 &&
                    field->children[2] != nullptr
                )
                    ? std::string(field->children[2]->getString())
                    : std::string();

            if (
                !nokiFieldTypeMatches(
                    fieldType,
                    fieldClassTypeName,
                    levelClass,
                    initialValue.value
                )
            )
            {
                throw std::runtime_error(
                    "Initializer type mismatch for Noki field '" +
                    fieldName + "'."
                );
            }

            RuntimeValue* fieldValue =
                instance->findField(fieldName);

            if (fieldValue == nullptr)
            {
                throw std::runtime_error(
                    "Noki class field storage is inconsistent."
                );
            }

            *fieldValue =
                std::move(initialValue.value);
        }
    }

    // Executar o construtor através do executor normal.
    //
    // Numa classe derivada, o init começa por chamar o init da
    // base (explícita ou implicitamente), pelo que a cadeia de
    // construtores corre da base para a derivada.
    //
    // true permite a construção sem argumentos quando
    // a classe não declara qualquer init.
    EvalResult constructorResult =
        evalNokiMethodCall(
            callNode,
            classDefinition,
            "init",
            *instance,
            true
        );

    if (
        constructorResult.control !=
        FlowControl::NONE
    )
    {
        return constructorResult;
    }

    return {
        RuntimeValue::fromObject(std::move(instance)),
        FlowControl::NONE
    };
}

EvalResult Interpreter::evalClassBaseInit(
    const ASTNode& node
)
{
    if (
        node.getType() != TypeNode::CLASS_BASE_INIT ||
        node.children.empty()
    )
    {
        throw std::runtime_error(
            "Invalid Noki base class initializer."
        );
    }

    if (runtime.current == nullptr)
    {
        throw std::runtime_error(
            "Base class initializer used outside a Noki init."
        );
    }

    // O receiver é a instância que está a ser construída e a
    // classe em execução é a que declara o init atual.
    auto* instance =
        dynamic_cast<NokiClassInstance*>(
            runtime.current->getExecutionReceiver()
        );

    const NokiClass* executingClass =
        findExecutingNokiClass();

    if (instance == nullptr || executingClass == nullptr)
    {
        throw std::runtime_error(
            "Base class initializer used outside a Noki init."
        );
    }

    const NokiClass* baseClass =
        executingClass->getBaseDefinition();

    if (baseClass == nullptr)
    {
        throw std::runtime_error(
            "Noki class '" + executingClass->getClassName() +
            "' has no base class."
        );
    }

    // allowDefaultConstruction permite que uma base sem init
    // seja inicializada sem argumentos.
    return evalNokiMethodCall(
        node,
        *baseClass,
        "init",
        *instance,
        true
    );
}

EvalResult Interpreter::evalClassDeclaration(
    const ASTNode& node
)
{
    if (
        node.getType() != TypeNode::CLASS_DECLARATION ||
        node.children.empty() ||
        node.children[0] == nullptr ||
        node.children[0]->getType() != TypeNode::VARIABLE
    )
    {
        throw std::runtime_error(
            "Invalid Noki class declaration AST."
        );
    }

    Environment* moduleEnvironment =
        runtime.current->getModuleEnvironment();

    // As declarações de topo pertencem ao ambiente do módulo.
    // As classes aninhadas são processadas recursivamente
    // dentro do registo da definição exterior.
    if (runtime.current != moduleEnvironment)
    {
        throw std::runtime_error(
            "Noki class declarations must be at module scope."
        );
    }

    const std::string className(
        node.children[0]->getString()
    );

    const std::string moduleName =
        moduleEnvironment->getModuleName();

    if (className.empty() || moduleName.empty())
    {
        throw std::runtime_error(
            "Noki class requires a valid name and module."
        );
    }

    if (
        className == "iter" ||
        className == "next" ||
        moduleEnvironment->existLocal(className) ||
        moduleEnvironment->existLocalNokiFunction(className) ||
        builtin::findFunction(className) != nullptr
    )
    {
        throw std::runtime_error(
            "Noki class name conflicts with an existing symbol: " +
            className
        );
    }

    const std::string qualifiedName =
        moduleName + "::" + className;

    if (runtime.objects.exists(qualifiedName))
    {
        throw std::runtime_error(
            "Noki class type is already registered: " +
            qualifiedName
        );
    }

    // Clonar a AST antes de alterar os registos.
    auto declarationCopy =
        ASTNode::ast_clone(node);

    if (declarationCopy == nullptr)
    {
        throw std::runtime_error(
            "Failed to clone Noki class declaration."
        );
    }

    // Resolver a classe base antes de registar qualquer tipo,
    // para que uma base inexistente não deixe registos por desfazer.
    const RuntimeObjectInstanceID baseDefinitionID =
        NokiClass::resolveBaseDefinitionID(
            node,
            *moduleEnvironment
        );

    const RuntimeObjectTypeID metaTypeID =
        runtime.getNokiClassMetaTypeID();

    // Reservar o primeiro ID antes de o registar, de modo
    // que push_back não tenha de alocar depois do registo.
    std::vector<RuntimeObjectTypeID> registeredTypeIDs;
    registeredTypeIDs.reserve(1);

    const RuntimeObjectTypeID classTypeID =
        runtime.objects.registerType(qualifiedName);

    registeredTypeIDs.push_back(classTypeID);

    try
    {
        moduleEnvironment->registerNokiClassTypeID(
            classTypeID
        );

        auto classObject =
            runtime.objects.createObject<NokiClass>(
                metaTypeID,
                moduleName,
                className,
                qualifiedName,
                classTypeID,
                moduleEnvironment,
                std::move(declarationCopy),
                NokiClass::INVALID_CANONICAL_ID,
                baseDefinitionID
            );

        classObject->establishCanonicalIdentity();

        // Registar todas as definições aninhadas antes
        // de publicar a classe no ambiente do módulo.
        classObject->registerNestedClasses(
            runtime.objects,
            metaTypeID,
            registeredTypeIDs
        );

        RuntimeValue classValue =
            RuntimeValue::fromObject(
                std::move(classObject)
            );

        moduleEnvironment->createConst(
            className,
            std::move(classValue)
        );
    }
    catch (...)
    {
        // Os objetos temporários da classe e dos seus filhos
        // são destruídos antes de entrar neste handler.
        bool rollbackFailed = false;

        for (
            auto it = registeredTypeIDs.rbegin();
            it != registeredTypeIDs.rend();
            ++it
        )
        {
            moduleEnvironment->unregisterNokiClassTypeID(
                *it
            );

            if (!runtime.objects.unregisterType(*it))
            {
                rollbackFailed = true;
            }
        }

        if (rollbackFailed)
        {
            throw std::runtime_error(
                "Critical error: failed to roll back "
                "Noki class type registrations."
            );
        }

        throw;
    }

    return {
        RuntimeValue(nullptr),
        FlowControl::NONE
    };
}

static const NokiClass& getCanonicalNokiClass(
    const NokiClassInstance& instance
)
{
    const RuntimeObject* object =
        runtime.objects.findInstance(
            instance.getCanonicalDefinitionID()
        );

    const auto* classDefinition =
        dynamic_cast<const NokiClass*>(object);

    if (
        classDefinition == nullptr ||
        !classDefinition->isCanonical()
    )
    {
        throw std::runtime_error(
            "Noki class instance has no valid canonical definition."
        );
    }

    return *classDefinition;
}

// Mesma regra de assinatura do parser: tipos dos parâmetros, por ordem.
static bool sameParameterTypes(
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
        // tipos diferentes, mesmo sendo ambos CLASSTYPE.
        if (
            left[i].getType() == TypeNode::CLASSTYPE &&
            left[i].getClassTypeName() !=
                right[i].getClassTypeName()
        )
        {
            return false;
        }
    }

    return true;
}

static std::vector<MethodCandidate> collectNokiMethodCandidates(
    const NokiClass& startClass,
    const std::string& methodName,
    bool isInit
)
{
    std::vector<MethodCandidate> candidates;

    for (
        const NokiClass* owner = &startClass;
        owner != nullptr;
        owner = isInit ? nullptr : owner->getBaseDefinition()
    )
    {
        for (const auto& member : owner->getDeclaration().children)
        {
            if (
                member == nullptr ||
                member->getType() !=
                    TypeNode::FUNCTION_DECLARATION ||
                member->children.size() != 2 ||
                member->children[0] == nullptr ||
                member->children[0]->getType() !=
                    TypeNode::VARIABLE
            )
            {
                continue;
            }

            if (
                member->children[0]->getString() !=
                methodName
            )
            {
                continue;
            }

            const auto* parameterStorage =
                std::get_if<
                    std::unique_ptr<
                        std::vector<FunctionParameter>
                    >
                >(&member->as);

            if (
                parameterStorage == nullptr ||
                !*parameterStorage
            )
            {
                throw std::runtime_error(
                    "Invalid Noki method parameter declaration."
                );
            }

            const auto* parameters =
                parameterStorage->get();

            // init nunca admite parâmetros MUT.
            if (isInit)
            {
                for (const FunctionParameter& parameter : *parameters)
                {
                    if (
                        parameter.getMode() ==
                        FunctionParameterMode::MUT
                    )
                    {
                        throw std::runtime_error(
                            "Noki init parameters cannot use mut."
                        );
                    }
                }
            }

            // Sobrescrita: uma declaração mais derivada com a mesma
            // assinatura oculta a declaração da base.
            if (!isInit)
            {
                bool hidden = false;

                for (const MethodCandidate& existing : candidates)
                {
                    if (
                        sameParameterTypes(
                            *existing.parameters,
                            *parameters
                        )
                    )
                    {
                        hidden = true;
                        break;
                    }
                }

                if (hidden)
                    continue;
            }

            candidates.push_back({
                member.get(),
                parameters,
                owner
            });
        }
    }

    return candidates;
}

static const NokiClass* findExecutingNokiClass()
{
    if (runtime.current == nullptr)
        return nullptr;

    const RuntimeObjectInstanceID classID =
        runtime.current->getExecutionClassID();

    if (classID == Environment::INVALID_EXECUTION_CLASS_ID)
        return nullptr;

    const auto* classDefinition =
        dynamic_cast<const NokiClass*>(
            runtime.objects.findInstance(classID)
        );

    if (
        classDefinition == nullptr ||
        !classDefinition->isCanonical()
    )
    {
        throw std::runtime_error(
            "Executing Noki class definition is unavailable."
        );
    }

    return classDefinition;
}

static void exposeNokiFields(
    NokiClassInstance& instance,
    const NokiClass& executingClass
)
{
    const RuntimeObjectInstanceID executingID =
        executingClass.getCanonicalDefinitionID();

    for (
        const NokiClass* owner = &executingClass;
        owner != nullptr;
        owner = owner->getBaseDefinition()
    )
    {
        const bool isExecutingClass =
            owner->getCanonicalDefinitionID() == executingID;

        for (const auto& member : owner->getDeclaration().children)
        {
            if (
                member == nullptr ||
                member->getType() !=
                    TypeNode::CLASS_FIELD_DECLARATION ||
                member->children.size() < 2 ||
                member->children[0] == nullptr ||
                member->children[0]->getType() !=
                    TypeNode::VARIABLE
            )
            {
                continue;
            }

            // Os campos privados de um ancestral não são visíveis
            // às classes derivadas.
            if (
                !isExecutingClass &&
                member->accessModifier ==
                    ASTNode::AccessModifier::PRIVATE
            )
            {
                continue;
            }

            const std::string fieldName(
                member->children[0]->getString()
            );

            RuntimeValue* value =
                instance.findField(fieldName);

            if (value == nullptr)
            {
                throw std::runtime_error(
                    "Noki class field storage is inconsistent."
                );
            }

            runtime.current->createReference(
                fieldName,
                value
            );
        }
    }
}

EvalResult Interpreter::evalNokiMethodCall(
    const ASTNode& callNode,
    const NokiClass& declaringClass,
    const std::string& methodName,
    NokiClassInstance& instance,
    bool allowDefaultConstruction)
{
    // A chamada pode ser uma chamada normal ou a cláusula
    // default(...) do init de uma classe derivada.
    if (
        (
            callNode.getType() != TypeNode::FUNCTION_CALL &&
            callNode.getType() != TypeNode::CLASS_BASE_INIT
        ) ||
        callNode.children.empty()
    )
    {
        throw std::runtime_error(
            "Invalid Noki method call."
        );
    }

    // init é sempre procurado só na classe indicada. Os métodos normais
    // são procurados em toda a cadeia, a partir de declaringClass, que
    // nesse caso é a classe de onde começa a procura (a classe real da
    // instância).
    const bool isInit =
        methodName == "init";

    return resolveAndCallNokiMethod(
        collectNokiMethodCandidates(
            declaringClass,
            methodName,
            isInit
        ),
        callNode,
        methodName,
        declaringClass,
        instance,
        isInit,
        allowDefaultConstruction
    );
}

// Recebe os candidatos já recolhidos (ver collectNokiMethodCandidates)
// e faz o resto da chamada: seleção da sobrecarga, verificação de
// acesso e execução do corpo. Partilhada entre Interpreter::
// evalNokiMethodCall e os pontos de despacho que já tiveram de
// recolher os candidatos antes, para saber se o método existe.
EvalResult Interpreter::resolveAndCallNokiMethod(
    std::vector<MethodCandidate> candidates,
    const ASTNode& callNode,
    const std::string& methodName,
    const NokiClass& declaringClass,
    NokiClassInstance& instance,
    bool isInit,
    bool allowDefaultConstruction)
{
    const size_t argumentCount =
        callNode.children.size() - 1;

    // Ausência de init.
    if (candidates.empty())
    {
        if (
            isInit &&
            allowDefaultConstruction &&
            argumentCount == 0
        )
        {
            return {
                RuntimeValue(nullptr),
                FlowControl::NONE
            };
        }

        if (isInit)
        {
            throw std::runtime_error(
                "Noki class '" +
                declaringClass.getClassName() +
                "' has no matching init constructor."
            );
        }

        throw std::runtime_error(
            "Method '" + methodName +
            "' not found in Noki class."
        );
    }

    // Filtrar as declarações pelo número de argumentos.
    std::vector<MethodCandidate> arityCandidates;

    for (const MethodCandidate& candidate : candidates)
    {
        if (
            candidate.parameters->size() ==
            argumentCount
        )
        {
            arityCandidates.push_back(candidate);
        }
    }

    if (arityCandidates.empty())
    {
        throw std::runtime_error(
            "No matching overload of '" +
            methodName +
            "' accepts " +
            std::to_string(argumentCount) +
            " arguments."
        );
    }

    // Os argumentos são avaliados antes de se escolher a sobrecarga,
    // por isso os modos de cada posição têm de ser iguais entre as
    // candidatas com esta aridade. Caso contrário, erro explícito.
    if (!isInit && arityCandidates.size() > 1)
    {
        const auto& firstParameters =
            *arityCandidates[0].parameters;

        for (const MethodCandidate& candidate : arityCandidates)
        {
            for (size_t i = 0; i < argumentCount; ++i)
            {
                if (
                    (*candidate.parameters)[i].getMode() !=
                    firstParameters[i].getMode()
                )
                {
                    throw std::runtime_error(
                        "Overloads of '" + methodName +
                        "' must use the same parameter modes."
                    );
                }
            }
        }
    }

    std::vector<RuntimeValue> argumentValues(
        argumentCount
    );

    std::vector<RuntimeValue*> argumentReferences(
        argumentCount,
        nullptr
    );

    // Avaliar os argumentos.
    //
    // Para init, todos são passados por valor.
    // Para os restantes métodos, preservar MUT/CONST/NORMAL.
    if (isInit)
    {
        for (size_t i = 0; i < argumentCount; ++i)
        {
            if (callNode.children[i + 1] == nullptr)
            {
                throw std::runtime_error(
                    "Invalid Noki init argument."
                );
            }

            EvalResult argument =
                eval(*callNode.children[i + 1]);

            if (argument.control == FlowControl::EXIT)
                return argument;

            if (argument.control != FlowControl::NONE)
            {
                throw std::runtime_error(
                    "Invalid control flow in Noki init argument."
                );
            }

            argumentValues[i] =
                std::move(argument.value);
        }
    }
    else
    {
        const auto& parameters =
            *arityCandidates[0].parameters;

        for (size_t i = 0; i < parameters.size(); ++i)
        {
            const FunctionParameter& parameter =
                parameters[i];

            if (callNode.children[i + 1] == nullptr)
            {
                throw std::runtime_error(
                    "Invalid Noki method argument."
                );
            }

            const ASTNode& argumentNode =
                *callNode.children[i + 1];

            if (
                parameter.getMode() ==
                FunctionParameterMode::MUT
            )
            {
                FlowControl control =
                    FlowControl::NONE;

                RuntimeValue* reference =
                    resolveLValue(
                        argumentNode,
                        control
                    );

                if (control == FlowControl::EXIT)
                {
                    return {
                        RuntimeValue(nullptr),
                        FlowControl::EXIT
                    };
                }

                if (control != FlowControl::NONE)
                {
                    throw std::runtime_error(
                        "Invalid control flow in mutable "
                        "Noki method argument."
                    );
                }

                if (reference == nullptr)
                {
                    throw std::runtime_error(
                        "Noki method parameter '" +
                        parameter.getName() +
                        "' requires a mutable lvalue."
                    );
                }

                argumentReferences[i] = reference;
            }
            else
            {
                EvalResult argument =
                    eval(argumentNode);

                if (argument.control == FlowControl::EXIT)
                    return argument;

                if (argument.control != FlowControl::NONE)
                {
                    throw std::runtime_error(
                        "Invalid control flow in Noki method argument."
                    );
                }

                argumentValues[i] =
                    std::move(argument.value);
            }
        }
    }

    // Verificar a compatibilidade dos tipos.
    std::vector<MethodCandidate> compatible;

    for (const MethodCandidate& candidate : arityCandidates)
    {
        bool matches = true;

        for (size_t i = 0; i < argumentCount; ++i)
        {
            RuntimeValue* value = nullptr;

            if (
                !isInit &&
                (*candidate.parameters)[i].getMode() ==
                    FunctionParameterMode::MUT
            )
            {
                value = argumentReferences[i];
            }
            else
            {
                value = &argumentValues[i];
            }

            if (
                value == nullptr ||
                !nokiFieldTypeMatches(
                    (*candidate.parameters)[i].getType(),
                    (*candidate.parameters)[i].getClassTypeName(),
                    *candidate.owner,
                    *value
                )
            )
            {
                matches = false;
                break;
            }
        }

        if (matches)
        {
            compatible.push_back(candidate);
        }
    }

    if (compatible.empty())
    {
        throw std::runtime_error(
            "No compatible overload of '" +
            methodName +
            "' found in Noki class."
        );
    }

    // Verificar qual assinatura é mais específica.
    //
    // Um tipo concreto prevalece sobre ANYVALUE.
    // Uma assinatura só domina outra quando é pelo menos
    // tão específica em todas as posições e mais específica
    // em pelo menos uma.
    auto dominates =
        [](const std::vector<FunctionParameter>& left,
           const std::vector<FunctionParameter>& right)
            -> bool
    {
        if (left.size() != right.size())
            return false;

        bool moreSpecific = false;

        for (size_t i = 0; i < left.size(); ++i)
        {
            const TypeNode leftType =
                left[i].getType();

            const TypeNode rightType =
                right[i].getType();

            if (leftType == rightType)
                continue;

            if (
                rightType == TypeNode::ANYVALUE &&
                leftType != TypeNode::ANYVALUE
            )
            {
                moreSpecific = true;
                continue;
            }

            return false;
        }

        return moreSpecific;
    };

    std::vector<const MethodCandidate*> bestCandidates;

    for (size_t i = 0; i < compatible.size(); ++i)
    {
        bool dominated = false;

        for (size_t j = 0; j < compatible.size(); ++j)
        {
            if (i == j)
                continue;

            if (
                dominates(
                    *compatible[j].parameters,
                    *compatible[i].parameters
                )
            )
            {
                dominated = true;
                break;
            }
        }

        if (!dominated)
        {
            bestCandidates.push_back(
                &compatible[i]
            );
        }
    }

    if (bestCandidates.size() != 1)
    {
        throw std::runtime_error(
            "Ambiguous overload of '" +
            methodName + "' in Noki class."
        );
    }

    const ASTNode& selectedMethod =
        *bestCandidates[0]->declaration;

    const auto& parameters =
        *bestCandidates[0]->parameters;

    // Classe que declara a sobrecarga escolhida.
    const NokiClass& owner =
        *bestCandidates[0]->owner;

    // Verificar o acesso à sobrecarga selecionada.
    if (
        !canAccessNokiMember(
            selectedMethod,
            owner
        )
    )
    {
        throw std::runtime_error(
            "Access denied to method '" +
            methodName + "'."
        );
    }

    // Validar a identidade canónica da instância.
    (void)getCanonicalNokiClass(instance);

    // Entrar no âmbito do módulo da classe que declara a sobrecarga.
    NokiClassEnvironmentScope scope(
        owner.getModuleEnvironment()
    );

    runtime.current->setExecutionReceiver(
        &instance,
        owner.getCanonicalDefinitionID()
    );

    // Disponibilizar como referências os campos visíveis à classe
    // que declara a sobrecarga.
    exposeNokiFields(instance, owner);

    // Criar ambiente próprio para parâmetros e variáveis locais.
    runtime.pushEnvironment();

    for (size_t i = 0; i < parameters.size(); ++i)
    {
        const FunctionParameter& parameter =
            parameters[i];

        if (isInit)
        {
            // Parâmetros de init são sempre constantes.
            runtime.current->createConst(
                parameter.getName(),
                std::move(argumentValues[i])
            );
        }
        else if (
            parameter.getMode() ==
            FunctionParameterMode::MUT
        )
        {
            runtime.current->createReference(
                parameter.getName(),
                argumentReferences[i]
            );
        }
        else if (
            parameter.getMode() ==
            FunctionParameterMode::CONST
        )
        {
            runtime.current->createConst(
                parameter.getName(),
                std::move(argumentValues[i])
            );
        }
        else
        {
            runtime.current->createVar(
                parameter.getName(),
                std::move(argumentValues[i])
            );
        }
    }

    // Executar o corpo da declaração selecionada.
    EvalResult result =
        eval(*selectedMethod.children[1]);

    if (result.control == FlowControl::EXIT)
        return result;

    if (result.control == FlowControl::RETURN)
    {
        if (isInit)
        {
            // init pode terminar sem devolver um valor.
            if (
                !result.value.is<void*>() ||
                result.value.get<void*>() != nullptr
            )
            {
                throw std::runtime_error(
                    "Noki init cannot return a value."
                );
            }

            return {
                RuntimeValue(nullptr),
                FlowControl::NONE
            };
        }

        return {
            std::move(result.value),
            FlowControl::NONE
        };
    }

    if (
        result.control == FlowControl::BREAK ||
        result.control == FlowControl::CONTINUE
    )
    {
        throw std::runtime_error(
            "Invalid break or continue outside a while loop."
        );
    }

    if (result.control != FlowControl::NONE)
    {
        throw std::runtime_error(
            "Invalid control flow in Noki method."
        );
    }

    return {
        RuntimeValue(nullptr),
        FlowControl::NONE
    };
}

static bool canAccessNokiMember(
    const ASTNode& memberDeclaration,
    const NokiClass& declaringClass
)
{
    if (
        memberDeclaration.accessModifier ==
        ASTNode::AccessModifier::PUBLIC
    )
    {
        return true;
    }

    if (
        memberDeclaration.accessModifier !=
            ASTNode::AccessModifier::PRIVATE &&
        memberDeclaration.accessModifier !=
            ASTNode::AccessModifier::PROTECTED
    )
    {
        return false;
    }

    if (runtime.current == nullptr)
        return false;

    const NokiClass* executingClass =
        findExecutingNokiClass();

    if (executingClass == nullptr)
        return false;

    // private: apenas a classe que declara o membro.
    if (
        memberDeclaration.accessModifier ==
        ASTNode::AccessModifier::PRIVATE
    )
    {
        return
            executingClass->getCanonicalDefinitionID() ==
            declaringClass.getCanonicalDefinitionID();
    }

    // protected: a classe que declara o membro e as suas derivadas.
    return executingClass->isSameOrDerivedFrom(declaringClass);
}