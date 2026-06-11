/*
 * Policy target: CWE-476 / NULL pointer dereference.
 * Static-only scanner hint: the null assignment and dereference are in the same function.
 */
#include <stdint.h>

typedef struct {
    uint32_t altitude_ft;
    uint32_t airspeed_kt;
} FlightData;

uint32_t read_altitude_bad(void)
{
    FlightData *data = 0;          /* Intentional violation: null pointer. */
    return data->altitude_ft;      /* Intentional violation: dereference of null. */
}
