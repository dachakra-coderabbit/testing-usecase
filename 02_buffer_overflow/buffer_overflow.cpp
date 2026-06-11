/*
 * Policy target: CWE-787 / out-of-bounds write and CWE-119 memory buffer bounds.
 * Static-only scanner hint: fixed-size destination receives unchecked copy from caller input.
 */
#include <cstring>
#include <cstddef>

struct TelemetryPacket {
    char callsign[8];
    unsigned int checksum;
};

void build_packet_bad(TelemetryPacket &packet, const char *incoming_callsign)
{
    packet.checksum = 0xA5A5A5A5u;

    /* Intentional violation: no bounds check; callsign has room for only 8 bytes. */
    std::strcpy(packet.callsign, incoming_callsign);
}

void copy_payload_bad(char *dst, const char *src, std::size_t src_len)
{
    char local_buffer[16];

    /* Intentional violation: src_len is trusted and may exceed local_buffer. */
    std::memcpy(local_buffer, src, src_len);

    /* Keeps local_buffer visibly used so a static scanner follows the data path. */
    std::memcpy(dst, local_buffer, 16);
}
