#ifndef INTERPRETER
#define INTERPRETER

#include "runtime/runtimeval.hpp"
#include "runtime/runtime.hpp"
#include "runtime/objects/functionRef.hpp"
#include "ast.hpp"

#include <string>

class NokiClass;
class NokiClassInstance;
class NokiFunction;

// Candidato a uma sobrecarga de método (ou de init) de uma classe
// Noki. Definida em interpreter.cpp: aqui só é preciso o nome, para
// que resolveAndCallNokiMethod possa receber um std::vector dela.
struct MethodCandidate;

enum class FlowControl
{
    NONE,
    BREAK,
    CONTINUE,
    RETURN,
    INVALID,
    EXIT,
};

struct EvalResult
{
    RuntimeValue value;
    FlowControl control = FlowControl::NONE;
};

class Interpreter
{
public:
    static EvalResult eval(const ASTNode& node);

private:
    static EvalResult evalBinary(const ASTNode& node);
    static EvalResult evalAssign(const ASTNode& node);
    static EvalResult evalVar(const ASTNode& node);
    static EvalResult evalFuncCall(const ASTNode& node);
    static EvalResult createFunctionReference(const ASTNode& node);
    static EvalResult callFunctionReference(
        const ASTNode& callNode,
        FunctionRef& functionReference
    );
    static EvalResult invokeNokiFunction(
        NokiFunction& function,
        std::vector<RuntimeValue> arguments,
        std::vector<RuntimeValue*> argumentReferences
    );
    static EvalResult evalUni(const ASTNode& node);
    static EvalResult evalBlock(const ASTNode& node);
    static EvalResult evalIf(const ASTNode& node);
    static EvalResult evalWhile(const ASTNode& node);
    static EvalResult evalFor(const ASTNode& node);
    static EvalResult createIterator(RuntimeValue iterable);
    static EvalResult advanceIterator(RuntimeValue& iterator);
    static EvalResult callIteratorMethod(
        NokiClassInstance& instance,
        const std::string& methodName
    );
    static EvalResult evalImport(const ASTNode& node);
    static EvalResult evalMemberAccess(const ASTNode& node);
    static EvalResult evalVector(const ASTNode& node);
    static EvalResult evalIndex(const ASTNode& node);

    static RuntimeValue* resolveLValue(
        const ASTNode& node,
        FlowControl& control
    );

    // Resolve um nó MEMBER_ACCESS (já validado: 2 filhos,
    // children[1] é VARIABLE) para uma instância Noki, incluindo
    // 'super.campo'. Devolve true e preenche outInstance/
    // outFieldDeclaration/outDeclaringClass quando o receiver é
    // 'super' ou uma instância Noki (mesmo que o campo não exista,
    // para que o chamador dê o erro com a mensagem apropriada);
    // devolve false, sem lançar exceção, quando o receiver não é
    // uma instância Noki (por exemplo, uma Library ou uma classe
    // aninhada), para que o chamador tente outra interpretação do
    // acesso. Usada por resolveLValue e por evalAssign, para que as
    // duas nunca possam divergir sobre o que 'super.campo' significa.
    static bool resolveNokiFieldAccess(
        const ASTNode& node,
        FlowControl& control,
        NokiClassInstance*& outInstance,
        const ASTNode*& outFieldDeclaration,
        const NokiClass*& outDeclaringClass
    );

    // Recebe os candidatos de uma sobrecarga de método (ou de init)
    // já recolhidos e faz o resto da chamada: seleção da sobrecarga,
    // avaliação dos argumentos, verificação de acesso e execução do
    // corpo. Membro privado porque usa eval/resolveLValue, que são
    // privados; chamada por evalNokiMethodCall e pelos pontos de
    // despacho que já têm de recolher os candidatos antes, só para
    // saber se o método existe.
    static EvalResult resolveAndCallNokiMethod(
        std::vector<MethodCandidate> candidates,
        const ASTNode& callNode,
        const std::string& methodName,
        const NokiClass& declaringClass,
        NokiClassInstance& instance,
        bool isInit,
        bool allowDefaultConstruction
    );

    static EvalResult evalFuncDecl(const ASTNode& node);
    static EvalResult evalMove(const ASTNode& node);
    static EvalResult evalClassDeclaration(const ASTNode& node);
    static EvalResult evalClassBaseInit(const ASTNode& node);

    static EvalResult instantiateNokiClass(
        const ASTNode& callNode,
        NokiClass& classDefinition
    );

    static EvalResult evalNokiMethodCall(
        const ASTNode& callNode,
        const NokiClass& declaringClass,
        const std::string& methodName,
        NokiClassInstance& instance,
        bool allowDefaultConstruction
    );
};

#endif