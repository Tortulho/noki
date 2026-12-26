#include "runtimevalRange.hpp"

#include <bit>
#include <limits>
#include <stdexcept>

#include "runtimeobjectManager.hpp"

namespace
{
    constexpr uint64_t SIGN_BIT = uint64_t{1} << 63;

    uint64_t orderedInteger(int64_t value) noexcept
    {
        return std::bit_cast<uint64_t>(value) ^ SIGN_BIT;
    }

    int64_t unorderedInteger(uint64_t value) noexcept
    {
        return std::bit_cast<int64_t>(value ^ SIGN_BIT);
    }

    uint64_t stepMagnitude(int64_t step) noexcept
    {
        if (step >= 0)
            return static_cast<uint64_t>(step);

        // Also works for INT64_MIN without negating it directly.
        return static_cast<uint64_t>(-(step + 1)) + 1;
    }

    uint64_t calculateCount(
        int64_t start,
        int64_t stop,
        int64_t step
    )
    {
        if (step == 0)
            throw std::runtime_error("range step cannot be zero.");

        uint64_t distance = 0;

        if (step > 0)
        {
            if (start >= stop)
                return 0;

            distance = orderedInteger(stop) - orderedInteger(start);
        }
        else
        {
            if (start <= stop)
                return 0;

            distance = orderedInteger(start) - orderedInteger(stop);
        }

        const uint64_t stride = stepMagnitude(step);
        const uint64_t quotient = distance / stride;
        const uint64_t remainder = distance % stride;

        return quotient + (remainder != 0 ? 1 : 0);
    }

    int64_t calculateAt(
        int64_t start,
        int64_t step,
        uint64_t index
    )
    {
        const uint64_t stride = stepMagnitude(step);

        if (index != 0 && stride > UINT64_MAX / index)
            throw std::overflow_error("range index arithmetic overflow.");

        const uint64_t offset = stride * index;
        const uint64_t orderedStart = orderedInteger(start);

        if (step > 0)
        {
            if (offset > UINT64_MAX - orderedStart)
                throw std::overflow_error("range index arithmetic overflow.");

            return unorderedInteger(orderedStart + offset);
        }

        if (offset > orderedStart)
            throw std::overflow_error("range index arithmetic overflow.");

        return unorderedInteger(orderedStart - offset);
    }
}

RuntimeRange::RuntimeRange(
    RuntimeObjectManager* manager,
    RuntimeObjectTypeID typeID,
    int64_t start,
    int64_t stop,
    int64_t step
)
    : RuntimeObject(manager, typeID),
      start(start),
      stop(stop),
      step(step),
      count(calculateCount(start, stop, step))
{
}

std::unique_ptr<RuntimeObject> RuntimeRange::clone() const
{
    RuntimeObjectManager* manager = getObjectManager();

    if (manager == nullptr)
        throw std::runtime_error("Cannot clone an unregistered range.");

    return manager->createObject<RuntimeRange>(
        getTypeID(),
        start,
        stop,
        step
    );
}

int64_t RuntimeRange::at(int64_t index) const
{
    uint64_t resolvedIndex = 0;

    if (index < 0)
    {
        const uint64_t fromEnd =
            static_cast<uint64_t>(-(index + 1)) + 1;

        if (fromEnd > count)
            throw std::out_of_range("range index out of bounds.");

        resolvedIndex = count - fromEnd;
    }
    else
    {
        resolvedIndex = static_cast<uint64_t>(index);
    }

    if (resolvedIndex >= count)
        throw std::out_of_range("range index out of bounds.");

    return calculateAt(start, step, resolvedIndex);
}

bool RuntimeRange::contains(int64_t value) const noexcept
{
    if (count == 0)
        return false;

    uint64_t distance = 0;

    if (step > 0)
    {
        if (value < start || value >= stop)
            return false;

        distance = orderedInteger(value) - orderedInteger(start);
    }
    else
    {
        if (value > start || value <= stop)
            return false;

        distance = orderedInteger(start) - orderedInteger(value);
    }

    return distance % stepMagnitude(step) == 0;
}
