#ifndef RUNTIME
#define RUNTIME

#include <unordered_map>
#include <string>
#include <limits>
#include "runtimeval.hpp"
#include "environment.hpp"
#include "libmanager.hpp"
#include "runtimeobjectManager.hpp"
#include "runtime/objects/functionRegistry.hpp"
#include "nokiClass.hpp"

class Runtime
{
public:

    RuntimeObjectManager objects;
    FunctionRegistry functions;
    LibraryManager libraries;
    Environment global;
    Environment* current;

    Runtime();

    inline void pushEnvironment() {
        current = new Environment(current);
    }
    inline void popEnvironment() {
        if (current == &global){
            throw std::runtime_error("Cannot pop global environment.");
            return;
        }
        Environment* old = current;
        current = current->getParent();
        delete old;
    }

    RuntimeObjectTypeID getRangeTypeID() const noexcept
    {
        return rangeTypeID;
    }

    RuntimeObjectTypeID getIteratorTypeID() const noexcept
    {
        return iteratorTypeID;
    }

    RuntimeObjectTypeID getObjectReferenceTypeID() const noexcept
    {
        return objectReferenceTypeID;
    }

    RuntimeObjectTypeID getFunctionReferenceTypeID() const noexcept
    {
        return functionReferenceTypeID;
    }

    RuntimeObjectTypeID getNokiClassMetaTypeID()
    {
        if (
            nokiClassMetaTypeID ==
            std::numeric_limits<RuntimeObjectTypeID>::max()
        )
        {
            nokiClassMetaTypeID =
                objects.registerType(
                    "$noki$class-definition"
                );
        }

        return nokiClassMetaTypeID;
    }

private:
    void initializeLibraries();
    //void initializeValueTypes();
    RuntimeObjectTypeID nokiClassMetaTypeID =
    std::numeric_limits<RuntimeObjectTypeID>::max();

    RuntimeObjectTypeID rangeTypeID =
        std::numeric_limits<RuntimeObjectTypeID>::max();

    RuntimeObjectTypeID iteratorTypeID =
        std::numeric_limits<RuntimeObjectTypeID>::max();

    RuntimeObjectTypeID objectReferenceTypeID =
        std::numeric_limits<RuntimeObjectTypeID>::max();

    RuntimeObjectTypeID functionReferenceTypeID =
        std::numeric_limits<RuntimeObjectTypeID>::max();

};

extern Runtime runtime;

#endif