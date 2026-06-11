/*
 * Policy target: CWE-416 / use after free.
 * Static-only scanner hint: freed pointer is returned from one function, then dereferenced by another.
 */
#include <cstdlib>
#include <cstdint>

struct SensorReading {
    std::uint32_t id;
    float value;
};

static SensorReading *allocate_then_release_bad(std::uint32_t id, float value)
{
    SensorReading *reading = static_cast<SensorReading *>(std::malloc(sizeof(SensorReading)));
    if (reading == 0) {
        return 0;
    }

    reading->id = id;
    reading->value = value;

    std::free(reading);
    return reading; /* Intentional violation: returning a dangling pointer. */
}

float read_sensor_value_bad(std::uint32_t id)
{
    SensorReading *reading = allocate_then_release_bad(id, 42.0f);
    if (reading == 0) {
        return -1.0f;
    }

    return reading->value; /* Intentional violation: use after free. */
}
