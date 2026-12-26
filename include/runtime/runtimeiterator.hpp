#ifndef RUNTIMEITERATOR
#define RUNTIMEITERATOR

#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>

#include "runtimeobject.hpp"
#include "runtimeval.hpp"

class RuntimeObjectManager;
class RuntimeValue_Vector;

class RuntimeIterator : public RuntimeObject
{
public:
    RuntimeIterator(
        RuntimeObjectManager* manager,
        RuntimeObjectTypeID typeID
    );

    ~RuntimeIterator() override = default;

    // null is the language-level end-of-iteration marker.
    virtual RuntimeValue next() = 0;
};

class RuntimeVectorIterator final : public RuntimeIterator
{
public:
    RuntimeVectorIterator(
        RuntimeObjectManager* manager,
        RuntimeObjectTypeID typeID,
        std::unique_ptr<RuntimeValue_Vector> values,
        std::size_t index = 0,
        bool finished = false
    );

    std::unique_ptr<RuntimeObject> clone() const override;
    RuntimeValue next() override;

private:
    std::unique_ptr<RuntimeValue_Vector> values;
    std::size_t index;
    bool finished;
};

class RuntimeRangeIterator final : public RuntimeIterator
{
public:
    RuntimeRangeIterator(
        RuntimeObjectManager* manager,
        RuntimeObjectTypeID typeID,
        int64_t start,
        int64_t step,
        uint64_t count,
        uint64_t index = 0
    );

    std::unique_ptr<RuntimeObject> clone() const override;
    RuntimeValue next() override;

private:
    int64_t start;
    int64_t step;
    uint64_t count;
    uint64_t index;
};

// Adapter for Noki-defined iterators. It owns the evaluated iterable
// for the entire iterator lifetime, which is essential when __iter__()
// returns `this` as a non-owning RuntimeObjectReference.
class RuntimeNokiIterator final : public RuntimeObject
{
public:
    RuntimeNokiIterator(
        RuntimeObjectManager* manager,
        RuntimeObjectTypeID typeID,
        RuntimeValue iterableOwner,
        RuntimeValue iteratorValue,
        bool iteratorIsOwner,
        bool finished = false
    );

    std::unique_ptr<RuntimeObject> clone() const override;

    RuntimeValue& getIteratorValue() noexcept
    {
        return iteratorValue;
    }

    const RuntimeValue& getIteratorValue() const noexcept
    {
        return iteratorValue;
    }

    bool isFinished() const noexcept
    {
        return finished;
    }

    void markFinished() noexcept
    {
        finished = true;
    }

private:
    RuntimeValue iterableOwner;
    RuntimeValue iteratorValue;
    bool iteratorIsOwner;
    bool finished;
};

#endif
