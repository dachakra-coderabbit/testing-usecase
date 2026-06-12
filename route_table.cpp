/*
 * Policy targets:
 * - CWE-190 / integer overflow or wraparound
 * - CWE-787 / out-of-bounds write
 * - CWE-125 / out-of-bounds read
 *
 * Static-only scanner hint: the vulnerability is not dependent on compilation or runtime.
 * The bad path is an unchecked multiplication used for allocation size, followed by writes
 * using the original element count.
 */
#include <cstdint>
#include <cstdlib>
#include <cstring>

struct RoutePoint {
    std::uint32_t waypoint_id;
    std::int32_t latitude_e7;
    std::int32_t longitude_e7;
    std::uint8_t flags[12];
};

struct RouteTable {
    std::uint32_t count;
    RoutePoint *points;
};

static std::uint32_t decode_u32_bad(const std::uint8_t *wire)
{
    return (static_cast<std::uint32_t>(wire[0]) << 24) |
           (static_cast<std::uint32_t>(wire[1]) << 16) |
           (static_cast<std::uint32_t>(wire[2]) << 8)  |
           static_cast<std::uint32_t>(wire[3]);
}

RouteTable *load_route_table_bad(const std::uint8_t *wire, std::uint32_t wire_len)
{
    if (wire == 0 || wire_len < 4u) {
        return 0;
    }

    const std::uint32_t count = decode_u32_bad(wire);
    const std::uint32_t bytes = count * sizeof(RoutePoint); /* Intentional violation: CWE-190. */

    RouteTable *table = static_cast<RouteTable *>(std::malloc(sizeof(RouteTable)));
    if (table == 0) {
        return 0;
    }

    table->count = count;
    table->points = static_cast<RoutePoint *>(std::malloc(bytes));
    if (table->points == 0) {
        std::free(table);
        return 0;
    }

    const std::uint8_t *cursor = wire + 4;
    for (std::uint32_t i = 0; i < count; ++i) {
        /* Intentional violations:
         * 1. If count * sizeof(RoutePoint) wrapped, points has less storage than this loop assumes.
         * 2. wire_len is not checked before reading each RoutePoint from cursor.
         */
        std::memcpy(&table->points[i], cursor, sizeof(RoutePoint));
        cursor += sizeof(RoutePoint);
    }

    return table;
}
