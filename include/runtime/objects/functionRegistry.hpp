#ifndef FUNCTIONREGISTRY_HPP
#define FUNCTIONREGISTRY_HPP

#include <cstdint>
#include <limits>
#include <unordered_map>

class NokiFunction;
class Environment;

using NokiFunctionID = std::uint64_t;

struct RegisteredNokiFunction
{
    NokiFunction* function = nullptr;
    Environment* owner = nullptr;
};

// Non-owning registry. Environments remain the sole owners of NokiFunction.
class FunctionRegistry
{
public:
    static constexpr NokiFunctionID INVALID_ID =
        std::numeric_limits<NokiFunctionID>::max();

    NokiFunctionID registerFunction(
        Environment* owner,
        NokiFunction* function
    );

    void unregisterFunction(NokiFunctionID id) noexcept;

    const RegisteredNokiFunction* find(
        NokiFunctionID id
    ) const noexcept;

private:
    NokiFunctionID nextID = 0;
    std::unordered_map<NokiFunctionID, RegisteredNokiFunction> functions;
};

#endif
