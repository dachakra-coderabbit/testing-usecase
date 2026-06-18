/*
 * Unit tests for buffer_overflow.cpp
 *
 * Covers: build_packet_bad() and copy_payload_bad()
 * CWE-787 / CWE-119 – out-of-bounds write / memory buffer bounds violations.
 *
 * Build (no external framework required):
 *   g++ -std=c++17 -Wall -Wextra -o test_buffer_overflow \
 *       test_buffer_overflow.cpp buffer_overflow.cpp && ./test_buffer_overflow
 *
 * For overflow / undefined-behaviour tests compile with AddressSanitizer:
 *   g++ -std=c++17 -fsanitize=address,undefined -fno-omit-frame-pointer \
 *       -o test_buffer_overflow_asan \
 *       test_buffer_overflow.cpp buffer_overflow.cpp && ./test_buffer_overflow_asan
 *
 * Note: tests guarded with OVERFLOW_TESTS_ENABLED deliberately invoke
 * CWE-787 out-of-bounds writes. Run them only under ASAN/UBSan to verify
 * that sanitisers correctly catch the violations.
 */

#include <cstring>
#include <cstddef>
#include <cstdio>
#include <cstdlib>

/* -------------------------------------------------------------------------
 * Re-declare the types and functions under test.
 * (No header is provided with buffer_overflow.cpp, so we mirror them here.)
 * ------------------------------------------------------------------------- */
struct TelemetryPacket {
    char callsign[8];
    unsigned int checksum;
};

void build_packet_bad(TelemetryPacket &packet, const char *incoming_callsign);
void copy_payload_bad(char *dst, const char *src, std::size_t src_len);

/* -------------------------------------------------------------------------
 * Minimal self-contained test harness
 * ------------------------------------------------------------------------- */
namespace {

static int g_total  = 0;
static int g_passed = 0;
static int g_failed = 0;

void check(bool condition, const char *expr, const char *file, int line)
{
    ++g_total;
    if (condition) {
        ++g_passed;
        std::printf("  PASS  %s\n", expr);
    } else {
        ++g_failed;
        std::printf("  FAIL  %s  (%s:%d)\n", expr, file, line);
    }
}

#define CHECK(expr)        check((expr), #expr, __FILE__, __LINE__)
#define CHECK_EQ(a, b)     check((a) == (b), #a " == " #b, __FILE__, __LINE__)
#define CHECK_NE(a, b)     check((a) != (b), #a " != " #b, __FILE__, __LINE__)
#define CHECK_MEM_EQ(a,b,n) check(std::memcmp((a),(b),(n))==0, \
                                  "memcmp(" #a ", " #b ", " #n ")==0", \
                                  __FILE__, __LINE__)

void begin_suite(const char *name)
{
    std::printf("\n=== %s ===\n", name);
}

int summary()
{
    std::printf("\n--- Results: %d/%d passed", g_passed, g_total);
    if (g_failed)
        std::printf(", %d FAILED", g_failed);
    std::printf(" ---\n");
    return g_failed ? EXIT_FAILURE : EXIT_SUCCESS;
}

} // namespace

/* =========================================================================
 * Tests for build_packet_bad()
 * ========================================================================= */

/* build_packet_bad always writes 0xA5A5A5A5 to packet.checksum */
static void test_build_packet_checksum_always_set()
{
    TelemetryPacket pkt{};
    pkt.checksum = 0u;
    build_packet_bad(pkt, "A");
    CHECK_EQ(pkt.checksum, 0xA5A5A5A5u);
}

/* Checksum is written even for an empty callsign */
static void test_build_packet_checksum_empty_callsign()
{
    TelemetryPacket pkt{};
    pkt.checksum = 0xDEADBEEFu;
    build_packet_bad(pkt, "");
    CHECK_EQ(pkt.checksum, 0xA5A5A5A5u);
}

/* Empty callsign: callsign[0] must be '\0' */
static void test_build_packet_empty_callsign()
{
    TelemetryPacket pkt{};
    build_packet_bad(pkt, "");
    CHECK_EQ(pkt.callsign[0], '\0');
    CHECK_EQ(pkt.checksum,    0xA5A5A5A5u);
}

/* Single character callsign */
static void test_build_packet_single_char_callsign()
{
    TelemetryPacket pkt{};
    build_packet_bad(pkt, "X");
    CHECK_EQ(pkt.callsign[0], 'X');
    CHECK_EQ(pkt.callsign[1], '\0');
    CHECK_EQ(pkt.checksum,    0xA5A5A5A5u);
}

/* Four-character callsign – well within the 7-usable-byte limit */
static void test_build_packet_four_char_callsign()
{
    TelemetryPacket pkt{};
    const char *cs = "ABCD";
    build_packet_bad(pkt, cs);
    CHECK_EQ(std::strcmp(pkt.callsign, "ABCD"), 0);
    CHECK_EQ(pkt.checksum, 0xA5A5A5A5u);
}

/* Maximum safe callsign: 7 characters + null terminator = exactly 8 bytes */
static void test_build_packet_max_safe_callsign()
{
    TelemetryPacket pkt{};
    const char *cs = "ABCDEFG"; /* 7 chars + '\0' = 8 bytes */
    build_packet_bad(pkt, cs);
    CHECK_EQ(std::strcmp(pkt.callsign, "ABCDEFG"), 0);
    /* Verify null terminator lands in position 7 (last byte of callsign[8]) */
    CHECK_EQ(pkt.callsign[7], '\0');
    CHECK_EQ(pkt.checksum, 0xA5A5A5A5u);
}

/* Regression: callsign field must be null-terminated for standard string ops */
static void test_build_packet_callsign_is_null_terminated()
{
    TelemetryPacket pkt{};
    build_packet_bad(pkt, "TEST");
    /* Locate the null terminator within the field */
    bool found_null = false;
    for (int i = 0; i < 8; ++i) {
        if (pkt.callsign[i] == '\0') { found_null = true; break; }
    }
    CHECK(found_null);
}

/* Callsign content must exactly match what was passed in */
static void test_build_packet_callsign_content_exact_match()
{
    TelemetryPacket pkt{};
    const char *cs = "KG5VZR";
    build_packet_bad(pkt, cs);
    CHECK_EQ(std::strcmp(pkt.callsign, cs), 0);
}

/* Checksum field must not be zero after the call */
static void test_build_packet_checksum_nonzero()
{
    TelemetryPacket pkt{};
    pkt.checksum = 0u;
    build_packet_bad(pkt, "CALL");
    CHECK_NE(pkt.checksum, 0u);
}

/* =========================================================================
 * Tests for copy_payload_bad()
 *
 * Behaviour summary:
 *   1. memcpy(local_buffer[16], src, src_len) – copies src_len bytes to stack buf
 *   2. memcpy(dst, local_buffer, 16)          – ALWAYS writes exactly 16 bytes to dst
 *
 * Therefore dst must always be at least 16 bytes.
 * For src_len < 16, only dst[0..src_len-1] carry meaningful src data;
 * dst[src_len..15] will contain unspecified stack bytes.
 * ========================================================================= */

/* src_len == 0: dst still receives 16 bytes (unspecified content – just must not crash) */
static void test_copy_payload_zero_src_len()
{
    char src[] = "anything";
    char dst[32]{};
    /* Should not crash; dst gets 16 bytes of unspecified stack content */
    copy_payload_bad(dst, src, 0);
    /* No assertion on content – bytes are unspecified – but execution must survive */
    CHECK(true); /* reached here without crash */
}

/* src_len == 1: dst[0] must equal src[0] */
static void test_copy_payload_single_byte()
{
    const char src[] = "\xAB";
    char dst[32]{};
    copy_payload_bad(dst, src, 1);
    CHECK_EQ((unsigned char)dst[0], 0xABu);
}

/* src_len == 8: first 8 bytes of dst must match src */
static void test_copy_payload_eight_bytes()
{
    const char src[8] = {0x01,0x02,0x03,0x04,0x05,0x06,0x07,0x08};
    char dst[32]{};
    copy_payload_bad(dst, src, 8);
    CHECK_MEM_EQ(dst, src, 8);
}

/* src_len == 16 (boundary): dst must equal src exactly */
static void test_copy_payload_exact_boundary()
{
    const char src[16] = {
        0x10,0x11,0x12,0x13,0x14,0x15,0x16,0x17,
        0x18,0x19,0x1A,0x1B,0x1C,0x1D,0x1E,0x1F
    };
    char dst[32]{};
    copy_payload_bad(dst, src, 16);
    CHECK_MEM_EQ(dst, src, 16);
}

/* Destination always receives exactly 16 bytes regardless of src_len */
static void test_copy_payload_dst_always_16_bytes()
{
    const char src[16] = "Hello, world!!\n";
    char dst_a[32]{};
    char dst_b[32]{};

    copy_payload_bad(dst_a, src, 4);  /* src_len < 16 */
    copy_payload_bad(dst_b, src, 16); /* src_len == 16 */

    /* First 4 bytes must match in both cases */
    CHECK_MEM_EQ(dst_a, src, 4);
    CHECK_MEM_EQ(dst_b, src, 4);
    /* dst_b[4..15] must equal src[4..15] */
    CHECK_MEM_EQ(dst_b + 4, src + 4, 12);
}

/* All-zero source, partial copy: dst[0..n-1] must be zero */
static void test_copy_payload_zero_src_data()
{
    const char src[16]{};   /* zero-initialised */
    char dst[32];
    std::memset(dst, 0xFF, sizeof(dst));
    copy_payload_bad(dst, src, 8);
    /* dst[0..7] should be 0x00 (copied from zero src) */
    for (int i = 0; i < 8; ++i)
        CHECK_EQ((unsigned char)dst[i], 0x00u);
}

/* Regression: copy_payload_bad does NOT stop at null bytes (binary-safe) */
static void test_copy_payload_binary_data_with_nulls()
{
    const char src[16] = {0x01,0x00,0x03,0x00,0x05,0x00,0x07,0x00,
                          0x09,0x00,0x0B,0x00,0x0D,0x00,0x0F,0x00};
    char dst[32]{};
    copy_payload_bad(dst, src, 16);
    CHECK_MEM_EQ(dst, src, 16);
}

/* Repeated pattern across all 16 bytes */
static void test_copy_payload_repeated_pattern()
{
    char src[16];
    std::memset(src, 0x5A, sizeof(src));
    char dst[32]{};
    copy_payload_bad(dst, src, 16);
    for (int i = 0; i < 16; ++i)
        CHECK_EQ((unsigned char)dst[i], 0x5Au);
}

/* =========================================================================
 * OVERFLOW TESTS – disabled by default (invoke undefined behaviour)
 *
 * Enable by compiling with:
 *   -DOVERFLOW_TESTS_ENABLED -fsanitize=address,undefined
 *
 * Purpose: verify that ASAN/UBSan correctly detect CWE-787 violations.
 * ========================================================================= */
#ifdef OVERFLOW_TESTS_ENABLED

static void test_build_packet_overflow_8_char_callsign()
{
    /* callsign[8] can only safely hold 7 chars + '\0'.
     * Passing 8 chars causes strcpy to write a 9th byte (the null terminator)
     * past the end of the field – a CWE-787 out-of-bounds write.
     * ASAN should report a heap/stack-buffer-overflow here. */
    TelemetryPacket pkt{};
    build_packet_bad(pkt, "ABCDEFGH"); /* 8 chars + '\0' = 9 bytes – OVERFLOW */
    /* If we reach here without ASAN aborting, report failure */
    CHECK(false); /* should not be reached under ASAN */
}

static void test_copy_payload_overflow_src_len_exceeds_buffer()
{
    /* local_buffer is 16 bytes; passing src_len=17 overflows it.
     * ASAN should report a stack-buffer-overflow. */
    const char src[32]{};
    char dst[32]{};
    copy_payload_bad(dst, src, 17); /* src_len > 16 – OVERFLOW */
    CHECK(false); /* should not be reached under ASAN */
}

#endif /* OVERFLOW_TESTS_ENABLED */

/* =========================================================================
 * main
 * ========================================================================= */
int main()
{
    begin_suite("build_packet_bad");
    test_build_packet_checksum_always_set();
    test_build_packet_checksum_empty_callsign();
    test_build_packet_empty_callsign();
    test_build_packet_single_char_callsign();
    test_build_packet_four_char_callsign();
    test_build_packet_max_safe_callsign();
    test_build_packet_callsign_is_null_terminated();
    test_build_packet_callsign_content_exact_match();
    test_build_packet_checksum_nonzero();

    begin_suite("copy_payload_bad");
    test_copy_payload_zero_src_len();
    test_copy_payload_single_byte();
    test_copy_payload_eight_bytes();
    test_copy_payload_exact_boundary();
    test_copy_payload_dst_always_16_bytes();
    test_copy_payload_zero_src_data();
    test_copy_payload_binary_data_with_nulls();
    test_copy_payload_repeated_pattern();

#ifdef OVERFLOW_TESTS_ENABLED
    begin_suite("build_packet_bad [OVERFLOW – ASAN only]");
    test_build_packet_overflow_8_char_callsign();

    begin_suite("copy_payload_bad [OVERFLOW – ASAN only]");
    test_copy_payload_overflow_src_len_exceeds_buffer();
#endif

    return summary();
}
