#include "functionRef.hpp"

#include <stdexcept>

#include "runtimeobjectManager.hpp"

FunctionRef::FunctionRef(
    RuntimeObjectManager* manager,
    RuntimeObjectTypeID typeID,
    FunctionRefKind kind,
    NokiFunctionID functionID,
    std::string builtinName,
    std::vector<RuntimeValue> boundArguments
)
    : RuntimeObject(manager, typeID),
      kind(kind),
      functionID(functionID),
      builtinName(std::move(builtinName)),
      boundArguments(std::move(boundArguments))
{
    if (kind == FunctionRefKind::NOKI &&
        functionID == FunctionRegistry::INVALID_ID)
    {
        throw std::runtime_error("FunctionRef requires a valid Noki function ID.");
    }

    if (kind == FunctionRefKind::NATIVE && this->builtinName.empty())
        throw std::runtime_error("FunctionRef requires a builtin function name.");
}

std::unique_ptr<RuntimeObject> FunctionRef::clone() const
{
    RuntimeObjectManager* manager = getObjectManager();
    if (manager == nullptr)
        throw std::runtime_error("Cannot clone FunctionRef without its runtime manager.");

    return manager->createObject<FunctionRef>(
        getTypeID(),
        kind,
        functionID,
        builtinName,
        boundArguments
    );
}
