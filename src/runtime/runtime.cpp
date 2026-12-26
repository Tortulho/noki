#include "runtime.hpp"

#include "runtimevalRange.hpp"
#include "builtinEntry.hpp"
#include <limits>
#include <stdexcept>

//#include "dummy.hpp"
#include "file.hpp"
#include "strings.hpp"
#include "vectors.hpp"
#include "time.hpp"
#include "array.hpp"

namespace
{
    RuntimeValue rangeSizeMethod(
        const std::vector<RuntimeValue>& args
    )
    {
        if (args.size() != 1 || !args[0].isObject())
            throw std::runtime_error("Invalid Range.size() receiver.");

        const auto* range =
            dynamic_cast<const RuntimeRange*>(args[0].getObject());

        if (range == nullptr)
            throw std::runtime_error("Invalid Range.size() receiver.");

        if (range->getCount() >
            static_cast<uint64_t>(std::numeric_limits<int64_t>::max()))
        {
            throw std::overflow_error(
                "range size exceeds the maximum Noki integer value."
            );
        }

        return RuntimeValue(
            static_cast<int64_t>(range->getCount())
        );
    }
}

Runtime::Runtime()
    : functions(),
      libraries(objects, functions),
      global(nullptr, "<main>", &functions),
      current(&global)
{
    nokiClassMetaTypeID =
        objects.registerType("::noki::class-definition::");

    rangeTypeID =
        objects.registerType("::noki::range::");

    iteratorTypeID =
        objects.registerType("::noki::iterator::");

    objectReferenceTypeID =
        objects.registerType("::noki::object-reference::");

    functionReferenceTypeID =
        objects.registerType("::noki::function-reference::");

    RuntimeObjectType* rangeType =
        objects.findType(rangeTypeID);

    if (rangeType == nullptr)
        throw std::runtime_error("Failed to register Range runtime type.");

    rangeType->registerMethod(
        "size",
        BuiltinEntry{BuiltinFunc(rangeSizeMethod)}
    );

    initializeLibraries();
}

Runtime runtime;

void Runtime::initializeLibraries()
{
    // libraries.registerLibrary(
    //     createDummyLibrary()
    // );

    libraries.registerLibrary(
        createFileLibrary()
    );

    libraries.registerLibrary(
        createStringLibrary()
    );

    libraries.registerLibrary(
        createVectorLibrary()
    );

    libraries.registerLibrary(
        createTimeLibrary()
    );

    libraries.registerLibrary(
        create_array_Library()
    );
}