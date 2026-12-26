#include "runtimeobjectReference.hpp"

#include <stdexcept>

#include "runtimeobjectManager.hpp"

RuntimeObjectReference::RuntimeObjectReference(
    RuntimeObjectManager* manager,
    RuntimeObjectTypeID typeID,
    RuntimeObjectInstanceID targetID
)
    : RuntimeObject(manager, typeID),
      targetID(targetID)
{
    if (manager == nullptr || !manager->existsInstance(targetID))
    {
        throw std::runtime_error(
            "Cannot create a reference to a nonexistent runtime object."
        );
    }
}

std::unique_ptr<RuntimeObject> RuntimeObjectReference::clone() const
{
    RuntimeObjectManager* manager = getObjectManager();

    if (manager == nullptr || !manager->existsInstance(targetID))
    {
        throw std::runtime_error(
            "Cannot clone an invalid runtime object reference."
        );
    }

    return manager->createObject<RuntimeObjectReference>(
        getTypeID(),
        targetID
    );
}

RuntimeObject* RuntimeObjectReference::resolve() const noexcept
{
    RuntimeObjectManager* manager = getObjectManager();

    if (manager == nullptr)
        return nullptr;

    return manager->findInstance(targetID);
}

RuntimeObject* resolveRuntimeObjectReference(RuntimeObject* object)
{
    // References currently target an actual object, not another
    // reference, but keep a small guard in case that changes later.
    for (unsigned int depth = 0; object != nullptr && depth < 16; ++depth)
    {
        auto* reference =
            dynamic_cast<RuntimeObjectReference*>(object);

        if (reference == nullptr)
            return object;

        object = reference->resolve();

        if (object == nullptr)
        {
            throw std::runtime_error(
                "Runtime object reference is no longer valid."
            );
        }
    }

    if (object == nullptr)
    {
        throw std::runtime_error(
            "Runtime object reference is no longer valid."
        );
    }

    throw std::runtime_error(
        "Runtime object reference chain is cyclic or too deep."
    );
}

const RuntimeObject* resolveRuntimeObjectReference(
    const RuntimeObject* object
)
{
    return resolveRuntimeObjectReference(
        const_cast<RuntimeObject*>(object)
    );
}
