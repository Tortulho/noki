#ifndef RUNTIMEVALRANGE
#define RUNTIMEVALRANGE

#include <cstdint>
#include <memory>

#include "runtimeobject.hpp"

class RuntimeObjectManager;

class RuntimeRange final : public RuntimeObject
{
public:
    RuntimeRange(
        RuntimeObjectManager* manager,
        RuntimeObjectTypeID typeID,
        int64_t start,
        int64_t stop,
        int64_t step
    );

    std::unique_ptr<RuntimeObject> clone() const override;

    int64_t getStart() const noexcept { return start; }
    int64_t getStop() const noexcept { return stop; }
    int64_t getStep() const noexcept { return step; }
    uint64_t getCount() const noexcept { return count; }

    int64_t at(int64_t index) const;
    bool contains(int64_t value) const noexcept;

private:
    int64_t start;
    int64_t stop;
    int64_t step;
    uint64_t count;
};

#endif
