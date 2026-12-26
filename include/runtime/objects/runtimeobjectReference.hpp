#ifndef RUNTIMEOBJECTREFERENCE
#define RUNTIMEOBJECTREFERENCE

#include "runtimeobject.hpp"

class RuntimeObjectManager;

// Non-owning reference to an existing runtime object. Copying this
// wrapper preserves the referenced instance identity; it never clones
// the referenced object.
class RuntimeObjectReference final : public RuntimeObject
{
public:
    RuntimeObjectReference(
        RuntimeObjectManager* manager,
        RuntimeObjectTypeID typeID,
        RuntimeObjectInstanceID targetID
    );

    std::unique_ptr<RuntimeObject> clone() const override;

    RuntimeObjectInstanceID getTargetID() const noexcept
    {
        return targetID;
    }

    RuntimeObject* resolve() const noexcept;

private:
    RuntimeObjectInstanceID targetID;
};

RuntimeObject* resolveRuntimeObjectReference(
    RuntimeObject* object
);

const RuntimeObject* resolveRuntimeObjectReference(
    const RuntimeObject* object
);

#endif
