#ifndef FUNCTIONREF_HPP
#define FUNCTIONREF_HPP

#include <string>
#include <vector>

#include "runtimeobject.hpp"
#include "runtime/objects/functionRegistry.hpp"
#include "runtime/runtimeval.hpp"

class RuntimeObjectManager;

enum class FunctionRefKind
{
    NOKI,
    NATIVE
};

// Callable wrapper. It owns captured argument values, never the function.
class FunctionRef final : public RuntimeObject
{
public:
    FunctionRef(
        RuntimeObjectManager* manager,
        RuntimeObjectTypeID typeID,
        FunctionRefKind kind,
        NokiFunctionID functionID,
        std::string builtinName,
        std::vector<RuntimeValue> boundArguments
    );

    std::unique_ptr<RuntimeObject> clone() const override;

    FunctionRefKind getKind() const noexcept { return kind; }
    NokiFunctionID getFunctionID() const noexcept { return functionID; }
    const std::string& getBuiltinName() const noexcept { return builtinName; }
    const std::vector<RuntimeValue>& getBoundArguments() const noexcept
    {
        return boundArguments;
    }

private:
    FunctionRefKind kind;
    NokiFunctionID functionID;
    std::string builtinName;
    std::vector<RuntimeValue> boundArguments;
};

#endif
