#ifndef NOKI_TIME
#define NOKI_TIME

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
class LibraryInitializer;

namespace nokitime
{
    // Tipo base abstrato: guarda um instante absoluto desde Unix Epoch.
    class TimeObject : public RuntimeObject
    {
    public:
        TimeObject(
            RuntimeObjectManager* manager,
            RuntimeObjectTypeID typeID,
            INT timestampNs
        );

        ~TimeObject() override = default;

        TimeObject(const TimeObject&) = delete;
        TimeObject& operator=(const TimeObject&) = delete;
        TimeObject(TimeObject&&) = delete;
        TimeObject& operator=(TimeObject&&) = delete;

        std::unique_ptr<RuntimeObject> clone() const override = 0;

        INT getValue() const noexcept;
        void setValue(INT timestampNs) noexcept;

    protected:
        INT value;
    };

    // Implementação concreta Unix Epoch. Mantém o clone polimórfico
    // e o registo de instâncias através do RuntimeObjectManager.
    class UnixTimeObject final : public TimeObject
    {
    public:
        UnixTimeObject(
            RuntimeObjectManager* manager,
            RuntimeObjectTypeID typeID,
            INT timestampNs
        );

        std::unique_ptr<RuntimeObject> clone() const override;
    };

    // Inicialização do tipo nativo "time".
    std::unique_ptr<LibraryInitializer> createInitializer(
        RuntimeObjectManager& manager
    );

    // Funções estáticas da biblioteca.
    RuntimeValue now(const VEC<RuntimeValue>& args);
    RuntimeValue create(const VEC<RuntimeValue>& args);

    RuntimeValue getrealtimeyear(const VEC<RuntimeValue>& args);
    RuntimeValue getrealtimemonth(const VEC<RuntimeValue>& args);
    RuntimeValue getrealtimeday(const VEC<RuntimeValue>& args);
    RuntimeValue getrealtimehour(const VEC<RuntimeValue>& args);
    RuntimeValue getrealtimemin(const VEC<RuntimeValue>& args);
    RuntimeValue getrealtimesec(const VEC<RuntimeValue>& args);

    // Leitura do objeto: BuiltinFunc (não altera os argumentos).
    RuntimeValue getyear(const VEC<RuntimeValue>& args);
    RuntimeValue getmonth(const VEC<RuntimeValue>& args);
    RuntimeValue getday(const VEC<RuntimeValue>& args);
    RuntimeValue gethour(const VEC<RuntimeValue>& args);

    // Valores absolutos desde Unix Epoch.
    RuntimeValue getmin(const VEC<RuntimeValue>& args);
    RuntimeValue getmin_float(const VEC<RuntimeValue>& args);
    RuntimeValue getsec(const VEC<RuntimeValue>& args);
    RuntimeValue getsec_float(const VEC<RuntimeValue>& args);
    RuntimeValue getms(const VEC<RuntimeValue>& args);
    RuntimeValue getns(const VEC<RuntimeValue>& args);

    // Componentes locais do calendário/relógio.
    RuntimeValue getRelativeyear(const VEC<RuntimeValue>& args);
    RuntimeValue getRelativemonth(const VEC<RuntimeValue>& args);
    RuntimeValue getRelativeday(const VEC<RuntimeValue>& args);
    RuntimeValue getRelativehour(const VEC<RuntimeValue>& args);
    RuntimeValue getRelativemin(const VEC<RuntimeValue>& args);
    RuntimeValue getRelativesec(const VEC<RuntimeValue>& args);
    RuntimeValue getRelativems(const VEC<RuntimeValue>& args);
    RuntimeValue getRelativens(const VEC<RuntimeValue>& args);

    RuntimeValue formatted(const VEC<RuntimeValue>& args);

    // Alterações do objeto: BuiltinMutFunc (altera a instância original).
    RuntimeValue set(VEC<RuntimeValue*>& args);

    // Setters absolutos: substituem o instante desde Unix Epoch.
    RuntimeValue setns(VEC<RuntimeValue*>& args);
    RuntimeValue setms(VEC<RuntimeValue*>& args);
    RuntimeValue setsec(VEC<RuntimeValue*>& args);
    RuntimeValue setsec_float(VEC<RuntimeValue*>& args);
    RuntimeValue setmin(VEC<RuntimeValue*>& args);
    RuntimeValue setmin_float(VEC<RuntimeValue*>& args);

    // Setters relativos: substituem apenas o componente indicado.
    RuntimeValue setRelativeyear(VEC<RuntimeValue*>& args);
    RuntimeValue setRelativemonth(VEC<RuntimeValue*>& args);
    RuntimeValue setRelativeday(VEC<RuntimeValue*>& args);
    RuntimeValue setRelativehour(VEC<RuntimeValue*>& args);
    RuntimeValue setRelativemin(VEC<RuntimeValue*>& args);
    RuntimeValue setRelativesec(VEC<RuntimeValue*>& args);
    RuntimeValue setRelativems(VEC<RuntimeValue*>& args);
    RuntimeValue setRelativens(VEC<RuntimeValue*>& args);

    // Incrementos temporais absolutos ou de calendário.
    RuntimeValue addns(VEC<RuntimeValue*>& args);
    RuntimeValue addms(VEC<RuntimeValue*>& args);
    RuntimeValue addsec(VEC<RuntimeValue*>& args);
    RuntimeValue addmin(VEC<RuntimeValue*>& args);
    RuntimeValue addhour(VEC<RuntimeValue*>& args);
    RuntimeValue addday(VEC<RuntimeValue*>& args);
    RuntimeValue addmonth(VEC<RuntimeValue*>& args);
    RuntimeValue addyear(VEC<RuntimeValue*>& args);
}

// Factory usada pelo Runtime, conforme o template de bibliotecas nativas.
Library createTimeLibrary();

#endif
