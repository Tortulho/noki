#ifndef NOKI_MYLIB_TEMPLATE
#define NOKI_MYLIB_TEMPLATE

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "lib.hpp"
#include "runtimeobject.hpp"
#include "runtimeval.hpp"

#define INT int64_t
#define FLT double
#define BOOL bool
#define STR std::string
#define VEC std::vector

#define isINT is<INT>
#define isFLT is<FLT>
#define isBOOL is<BOOL>
#define isSTRING is<STR>
#define isVEC is<VEC>

#define getINT get<INT>
#define getFLT get<FLT>
#define getBOOL get<BOOL>
#define getSTRING get<STR>
#define getVEC get<VEC>

class RuntimeObjectManager;

/*
 * TEMPLATE DE BIBLIOTECA NATIVA NOKI
 *
 * Personalização inicial:
 *   1. Renomear mylib.hpp / mylib.cpp.
 *   2. Substituir "mylib" pelo nome da biblioteca.
 *   3. Substituir "MyLib" pelo nome usado na função
 *      createMyLibLibrary().
 *   4. Alterar ExampleObject e as classes derivadas para o domínio
 *      da biblioteca.
 *
 * O exemplo regista um único tipo Noki, "Example", que pode ter
 * diferentes implementações C++ concretas. A função create() cria
 * uma dessas implementações; o método describe() chama uma função
 * virtual e demonstra o despacho polimórfico.
 */
namespace mylib
{
    // -----------------------------------------------------------------
    // Tipo base nativo
    // -----------------------------------------------------------------

    class ExampleObject : public RuntimeObject
    {
    public:
        ExampleObject(
            RuntimeObjectManager* manager,
            RuntimeObjectTypeID typeID,
            std::int64_t initialValue
        );

        ~ExampleObject() override = default;

        std::int64_t getValue() const noexcept;
        void setValue(std::int64_t newValue) noexcept;

        // Interface polimórfica: cada classe derivada implementa-a.
        virtual std::string getDescription() const = 0;

    protected:
        std::int64_t value;
    };

    // -----------------------------------------------------------------
    // Implementações concretas de exemplo
    // Acrescenta novas classes derivadas para criar novos comportamentos.
    // Todas partilham o mesmo tipo registado no RuntimeObjectManager.
    // -----------------------------------------------------------------

    class BasicExampleObject final : public ExampleObject
    {
    public:
        BasicExampleObject(
            RuntimeObjectManager* manager,
            RuntimeObjectTypeID typeID,
            std::int64_t initialValue
        );

        std::string getDescription() const override;
        std::unique_ptr<RuntimeObject> clone() const override;
    };

    class ExtendedExampleObject final : public ExampleObject
    {
    public:
        ExtendedExampleObject(
            RuntimeObjectManager* manager,
            RuntimeObjectTypeID typeID,
            std::int64_t initialValue
        );

        std::string getDescription() const override;
        std::unique_ptr<RuntimeObject> clone() const override;
    };

    // -----------------------------------------------------------------
    // Registo da biblioteca e funções expostas ao Noki
    // -----------------------------------------------------------------

    std::unique_ptr<LibraryInitializer> createInitializer(
        RuntimeObjectManager& manager
    );

    // Sobrecargas Noki:
    //   mylib.create("basic", 10)  -> variante e valor inicial explícitos.
    //   mylib.create("basic")     -> valor inicial por omissão (0).
    RuntimeValue create(
        const std::vector<RuntimeValue>& args
    );

    // Função mutável: mylib.modify(object, newValue)
    // Recebe os argumentos por referência e altera a instância original.
    RuntimeValue modify(
        std::vector<RuntimeValue*>& args
    );

    // Sobrecargas Noki:
    //   object.describe()             -> descrição normal.
    //   object.describe("prefixo")   -> descrição precedida de um prefixo.
    RuntimeValue describe(
        const std::vector<RuntimeValue>& args
    );
}

// Factory usada para registar a biblioteca no Runtime.
Library createMyLibLibrary();

#endif
