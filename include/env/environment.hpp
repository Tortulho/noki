#ifndef ENVIRO
#define ENVIRO

#include <limits>
#include <memory>
#include <unordered_map>
#include <string>
#include <utility>
#include <vector>
#include "runtimeobjectType.hpp"

#include "runtimeval.hpp"
#include "runtimefunc.hpp"
#include "runtime/objects/functionRegistry.hpp"

class Environment
{
    public:
        explicit Environment(
            Environment* parent = nullptr,
            std::string moduleName = "<main>",
            FunctionRegistry* functionRegistry = nullptr,
            bool moduleEnvironment = false
        )
            : parent(parent),
            functionRegistry(
                functionRegistry != nullptr
                    ? functionRegistry
                    : (parent != nullptr ? parent->functionRegistry : nullptr)
            ),
            moduleName(
                parent != nullptr
                    ? parent->moduleName
                    : std::move(moduleName)
            ),
            moduleEnvironmentRoot(moduleEnvironment)
        {}

        ~Environment();

        Environment(const Environment&) = delete;
        Environment& operator=(const Environment&) = delete;

        RuntimeValue* findVar(const std::string& name);
        RuntimeValue* findLocalVar(const std::string& name);

        RuntimeValue& getVar(const std::string& name);

        void createVar(const std::string& name, RuntimeValue value);
        void createConst(const std::string& name, RuntimeValue value);
        void createReference(
            const std::string& name,
            RuntimeValue* value
        );

        bool assignVar(const std::string& name, RuntimeValue value);
        bool removeVar(const std::string& name);

        bool existLocal(const std::string& name) const;
        bool exist(const std::string& name) const;

        inline Environment* getParent() const {
            return parent;
        }

        NokiFunction* findNokiFunction(const std::string& name);
        const NokiFunction* findNokiFunction(const std::string& name) const;
        NokiFunctionID findNokiFunctionID(const std::string& name) const noexcept;

        void createNokiFunction(
            const std::string& name,
            std::unique_ptr<NokiFunction> function
        );

        bool existLocalNokiFunction(
            const std::string& name
        ) const
        {
            return nokiFunctions.find(name) != nokiFunctions.end();
        }

        const std::string& getModuleName() const noexcept
        {
            return moduleName;
        }

        bool isModuleEnvironmentRoot() const noexcept
        {
            return moduleEnvironmentRoot;
        }

        // Define the source file associated with the global environment.
        // Child environments inherit this module identity from their parent.
        void setModuleName(std::string name)
        {
            moduleName = std::move(name);
        }

        Environment* getModuleEnvironment() noexcept;   

        void registerNokiClassTypeID(RuntimeObjectTypeID id);

        void unregisterNokiClassTypeID(
            RuntimeObjectTypeID id
        ) noexcept;

        std::vector<RuntimeObjectTypeID>
        takeNokiClassTypeIDs() noexcept;

        // Identificador inválido da classe em execução.
        static constexpr RuntimeObjectInstanceID
            INVALID_EXECUTION_CLASS_ID =
                std::numeric_limits<RuntimeObjectInstanceID>::max();

        // Define o receiver e a classe cuja declaração contém o
        // código em execução (ID da definição canónica).
        // Sem classID, a classe em execução fica inválida.
        void setExecutionReceiver(
            RuntimeObject* receiver,
            RuntimeObjectInstanceID classID =
                INVALID_EXECUTION_CLASS_ID
        ) noexcept
        {
            executionReceiver = receiver;
            executionClassID = classID;
            executionReceiverIsSet = true;
        }

        RuntimeObject* getExecutionReceiver() const noexcept
        {
            if (executionReceiverIsSet)
                return executionReceiver;

            return parent != nullptr
                ? parent->getExecutionReceiver()
                : nullptr;
        }

        RuntimeObjectInstanceID getExecutionClassID() const noexcept
        {
            if (executionReceiverIsSet)
                return executionClassID;

            return parent != nullptr
                ? parent->getExecutionClassID()
                : INVALID_EXECUTION_CLASS_ID;
        }

    private:
        std::unordered_map<std::string, RuntimeValue> variables;

        std::unordered_map<std::string, RuntimeValue> constValues;

        // Non-owning references used by mutable parameters.
        std::unordered_map<std::string, RuntimeValue*> references;

        Environment* parent = nullptr;

        std::unordered_map<
            std::string, std::unique_ptr<NokiFunction>
        > nokiFunctions;
        std::unordered_map<std::string, NokiFunctionID> nokiFunctionIDs;
        FunctionRegistry* functionRegistry = nullptr;

        std::string moduleName;
        bool moduleEnvironmentRoot = false;
        std::vector<RuntimeObjectTypeID> nokiClassTypeIDs;
        
        RuntimeObject* executionReceiver = nullptr;
        RuntimeObjectInstanceID executionClassID =
            INVALID_EXECUTION_CLASS_ID;
        bool executionReceiverIsSet = false;
};

#endif