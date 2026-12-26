#include "functionRegistry.hpp"

#include <stdexcept>

NokiFunctionID FunctionRegistry::registerFunction(
    Environment* owner,
    NokiFunction* function
)
{
    if (owner == nullptr || function == nullptr)
        throw std::runtime_error("Cannot register a null Noki function.");

    if (nextID == INVALID_ID)
        throw std::runtime_error("Noki function IDs exhausted.");

    const NokiFunctionID id = nextID++;
    const auto [it, inserted] = functions.emplace(
        id,
        RegisteredNokiFunction{function, owner}
    );
    (void)it;

    if (!inserted)
        throw std::runtime_error("Failed to allocate a unique Noki function ID.");

    return id;
}

void FunctionRegistry::unregisterFunction(NokiFunctionID id) noexcept
{
    functions.erase(id);
}

const RegisteredNokiFunction* FunctionRegistry::find(
    NokiFunctionID id
) const noexcept
{
    auto it = functions.find(id);
    return it == functions.end() ? nullptr : &it->second;
}
