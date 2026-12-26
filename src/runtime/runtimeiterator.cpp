#include "runtimeiterator.hpp"

#include <stdexcept>
#include <bit>
#include <cstdint>
#include <limits>

#include "runtimeobjectManager.hpp"
#include "runtimevalRange.hpp"
#include "runtimeobjectReference.hpp"
#include "nokiClassInstance.hpp"
#include "runtime.hpp"

RuntimeIterator::RuntimeIterator(
    RuntimeObjectManager* manager,
    RuntimeObjectTypeID typeID
)
    : RuntimeObject(manager, typeID)
{
}

RuntimeVectorIterator::RuntimeVectorIterator(
    RuntimeObjectManager* manager,
    RuntimeObjectTypeID typeID,
    std::unique_ptr<RuntimeValue_Vector> values,
    std::size_t index,
    bool finished
)
    : RuntimeIterator(manager, typeID),
      values(std::move(values)),
      index(index),
      finished(finished)
{
}

std::unique_ptr<RuntimeObject> RuntimeVectorIterator::clone() const
{
    RuntimeObjectManager* manager = getObjectManager();

    if (manager == nullptr)
        throw std::runtime_error("Cannot clone an unregistered vector iterator.");

    std::unique_ptr<RuntimeValue_Vector> valuesCopy;

    if (values != nullptr)
        valuesCopy = std::make_unique<RuntimeValue_Vector>(*values);

    return manager->createObject<RuntimeVectorIterator>(
        getTypeID(),
        std::move(valuesCopy),
        index,
        finished
    );
}

RuntimeValue RuntimeVectorIterator::next()
{
    if (finished || values == nullptr || index >= values->size())
    {
        finished = true;
        return RuntimeValue(nullptr);
    }

    // null is intentionally the end marker for all iterators in V2.
    // Therefore, a vector element equal to null terminates iteration.
    RuntimeValue value = values->at(static_cast<int64_t>(index));
    ++index;

    if (value.is<void*>() && value.get<void*>() == nullptr)
    {
        finished = true;
        index = values->size();
    }

    return value;
}

RuntimeRangeIterator::RuntimeRangeIterator(
    RuntimeObjectManager* manager,
    RuntimeObjectTypeID typeID,
    int64_t start,
    int64_t step,
    uint64_t count,
    uint64_t index
)
    : RuntimeIterator(manager, typeID),
      start(start),
      step(step),
      count(count),
      index(index)
{
}

std::unique_ptr<RuntimeObject> RuntimeRangeIterator::clone() const
{
    RuntimeObjectManager* manager = getObjectManager();

    if (manager == nullptr)
        throw std::runtime_error("Cannot clone an unregistered range iterator.");

    return manager->createObject<RuntimeRangeIterator>(
        getTypeID(),
        start,
        step,
        count,
        index
    );
}

RuntimeValue RuntimeRangeIterator::next()
{
    if (index >= count)
        return RuntimeValue(nullptr);

    // Calculate this element directly; no intermediate vector is built.
    const uint64_t currentIndex = index++;
    const uint64_t magnitude = step >= 0
        ? static_cast<uint64_t>(step)
        : static_cast<uint64_t>(-(step + 1)) + 1;

    constexpr uint64_t signBit = uint64_t{1} << 63;
    const uint64_t orderedStart =
        std::bit_cast<uint64_t>(start) ^ signBit;

    if (currentIndex != 0 && magnitude > std::numeric_limits<uint64_t>::max() / currentIndex)
        throw std::overflow_error("range iterator arithmetic overflow.");

    const uint64_t offset = magnitude * currentIndex;
    uint64_t orderedValue = 0;

    if (step > 0)
    {
        if (offset > std::numeric_limits<uint64_t>::max() - orderedStart)
            throw std::overflow_error("range iterator arithmetic overflow.");
        orderedValue = orderedStart + offset;
    }
    else
    {
        if (offset > orderedStart)
            throw std::overflow_error("range iterator arithmetic overflow.");
        orderedValue = orderedStart - offset;
    }

    const int64_t value = std::bit_cast<int64_t>(orderedValue ^ signBit);
    return RuntimeValue(value);
}

RuntimeNokiIterator::RuntimeNokiIterator(
    RuntimeObjectManager* manager,
    RuntimeObjectTypeID typeID,
    RuntimeValue iterableOwner,
    RuntimeValue iteratorValue,
    bool iteratorIsOwner,
    bool finished
)
    : RuntimeObject(manager, typeID),
      iterableOwner(std::move(iterableOwner)),
      iteratorValue(std::move(iteratorValue)),
      iteratorIsOwner(iteratorIsOwner),
      finished(finished)
{
}

std::unique_ptr<RuntimeObject> RuntimeNokiIterator::clone() const
{
    RuntimeObjectManager* manager = getObjectManager();

    if (manager == nullptr)
        throw std::runtime_error("Cannot clone an unregistered Noki iterator.");

    RuntimeValue ownerCopy(iterableOwner);
    RuntimeValue iteratorCopy;

    if (iteratorIsOwner)
    {
        if (!ownerCopy.isObject() || ownerCopy.getObject() == nullptr)
            throw std::runtime_error("Invalid owner for Noki iterator.");

        RuntimeObject* ownerObject = ownerCopy.getObject();

        if (dynamic_cast<RuntimeObjectReference*>(ownerObject) != nullptr)
        {
            // A copied reference keeps the same target identity.
            iteratorCopy = ownerCopy;
        }
        else if (dynamic_cast<NokiClassInstance*>(ownerObject) != nullptr)
        {
            auto reference = manager->createObject<RuntimeObjectReference>(
                runtime.getObjectReferenceTypeID(),
                ownerObject->getInstanceID()
            );

            iteratorCopy = RuntimeValue::fromObject(
                std::move(reference)
            );
        }
        else
        {
            throw std::runtime_error(
                "Noki iterator owner is not a class instance."
            );
        }
    }
    else
    {
        iteratorCopy = iteratorValue;
    }

    return manager->createObject<RuntimeNokiIterator>(
        getTypeID(),
        std::move(ownerCopy),
        std::move(iteratorCopy),
        iteratorIsOwner,
        finished
    );
}
