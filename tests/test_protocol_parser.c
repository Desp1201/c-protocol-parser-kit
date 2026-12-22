#include "unity.h"

#include <string.h>

#include "proto/protocol_parser.h"

#define MAX_CAPTURED_FRAMES 8U

typedef struct {
    uint8_t cmd;
    uint8_t len;
    uint8_t payload[PROTO_MAX_PAYLOAD_LEN];
} captured_frame_t;

typedef struct {
    size_t count;
    captured_frame_t frames[MAX_CAPTURED_FRAMES];
} capture_ctx_t;

static void on_frame_capture(const proto_frame_t *frame, void *user_ctx)
{
    capture_ctx_t *ctx = (capture_ctx_t *)user_ctx;
    if ((ctx == NULL) || (ctx->count >= MAX_CAPTURED_FRAMES)) {
        return;
    }

    captured_frame_t *slot = &ctx->frames[ctx->count];
    slot->cmd = frame->cmd;
    slot->len = frame->len;
    if ((frame->len > 0U) && (frame->payload != NULL)) {
        (void)memcpy(slot->payload, frame->payload, (size_t)frame->len);
    }
    ctx->count++;
}

void setUp(void)
{
}

void tearDown(void)
{
}

static void test_encode_and_decode_basic_frame(void)
{
    proto_parser_t parser;
    capture_ctx_t ctx;
    (void)memset(&ctx, 0, sizeof(ctx));

    TEST_ASSERT_EQUAL_INT(PROTO_OK, proto_parser_init(&parser, on_frame_capture, &ctx));

    const uint8_t payload[] = {0xDEU, 0xADU, 0xBEU, 0xEFU};
    uint8_t wire[PROTO_MAX_FRAME_LEN];
    size_t wire_len = 0U;

    TEST_ASSERT_EQUAL_INT(PROTO_OK,
                          proto_encode_frame(0x10U, payload, (uint8_t)sizeof(payload),
                                             wire, sizeof(wire), &wire_len));
    TEST_ASSERT_EQUAL_UINT(PROTO_OVERHEAD_LEN + sizeof(payload), wire_len);

    proto_parser_feed_buf(&parser, wire, wire_len);

    TEST_ASSERT_EQUAL_UINT(1U, ctx.count);
    TEST_ASSERT_EQUAL_HEX8(0x10U, ctx.frames[0].cmd);
    TEST_ASSERT_EQUAL_UINT8(4U, ctx.frames[0].len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(payload, ctx.frames[0].payload, sizeof(payload));

    proto_stats_t stats;
    TEST_ASSERT_EQUAL_INT(PROTO_OK, proto_parser_get_stats(&parser, &stats));
    TEST_ASSERT_EQUAL_UINT32(1U, stats.frames_ok);
    TEST_ASSERT_EQUAL_UINT32(0U, stats.err_crc);
    TEST_ASSERT_EQUAL_UINT32(0U, stats.err_length);
    TEST_ASSERT_EQUAL_UINT32(0U, stats.bytes_dropped);
}

static void test_zero_length_payload_frame(void)
{
    proto_parser_t parser;
    capture_ctx_t ctx;
    (void)memset(&ctx, 0, sizeof(ctx));

    TEST_ASSERT_EQUAL_INT(PROTO_OK, proto_parser_init(&parser, on_frame_capture, &ctx));

    uint8_t wire[PROTO_MAX_FRAME_LEN];
    size_t wire_len = 0U;

    /* Command-only frame (e.g. PING) with NULL payload and 0 length. */
    TEST_ASSERT_EQUAL_INT(PROTO_OK,
                          proto_encode_frame(0x01U, NULL, 0U, wire, sizeof(wire), &wire_len));
    TEST_ASSERT_EQUAL_UINT(PROTO_OVERHEAD_LEN, wire_len);

    proto_parser_feed_buf(&parser, wire, wire_len);

    TEST_ASSERT_EQUAL_UINT(1U, ctx.count);
    TEST_ASSERT_EQUAL_HEX8(0x01U, ctx.frames[0].cmd);
    TEST_ASSERT_EQUAL_UINT8(0U, ctx.frames[0].len);
}

static void test_max_length_payload_boundary(void)
{
    proto_parser_t parser;
    capture_ctx_t ctx;
    (void)memset(&ctx, 0, sizeof(ctx));

    TEST_ASSERT_EQUAL_INT(PROTO_OK, proto_parser_init(&parser, on_frame_capture, &ctx));

    uint8_t payload[PROTO_MAX_PAYLOAD_LEN];
    for (size_t i = 0U; i < sizeof(payload); ++i) {
        payload[i] = (uint8_t)(i & 0xFFU);
    }

    uint8_t wire[PROTO_MAX_FRAME_LEN];
    size_t wire_len = 0U;

    TEST_ASSERT_EQUAL_INT(PROTO_OK,
                          proto_encode_frame(0x7FU, payload, PROTO_MAX_PAYLOAD_LEN,
                                             wire, sizeof(wire), &wire_len));
    TEST_ASSERT_EQUAL_UINT(PROTO_MAX_FRAME_LEN, wire_len);

    /* Feed byte-by-byte to simulate UART RX ISR streaming. */
    for (size_t i = 0U; i < wire_len; ++i) {
        proto_parser_feed_byte(&parser, wire[i]);
    }

    TEST_ASSERT_EQUAL_UINT(1U, ctx.count);
    TEST_ASSERT_EQUAL_HEX8(0x7FU, ctx.frames[0].cmd);
    TEST_ASSERT_EQUAL_UINT8(PROTO_MAX_PAYLOAD_LEN, ctx.frames[0].len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(payload, ctx.frames[0].payload, sizeof(payload));
}

static void test_concatenated_and_partial_frames(void)
{
    proto_parser_t parser;
    capture_ctx_t ctx;
    (void)memset(&ctx, 0, sizeof(ctx));

    TEST_ASSERT_EQUAL_INT(PROTO_OK, proto_parser_init(&parser, on_frame_capture, &ctx));

    const uint8_t p1[] = {0x01U, 0x02U};
    const uint8_t p2[] = {0xAAU, 0x55U, 0xFFU}; /* Payload containing SOF bytes! */
    const uint8_t p3[] = {0x42U};

    uint8_t stream[PROTO_MAX_FRAME_LEN * 3U];
    size_t l1 = 0U;
    size_t l2 = 0U;
    size_t l3 = 0U;

    TEST_ASSERT_EQUAL_INT(PROTO_OK, proto_encode_frame(0xA1U, p1, 2U, &stream[0], sizeof(stream), &l1));
    TEST_ASSERT_EQUAL_INT(PROTO_OK, proto_encode_frame(0xA2U, p2, 3U, &stream[l1], sizeof(stream) - l1, &l2));
    TEST_ASSERT_EQUAL_INT(PROTO_OK, proto_encode_frame(0xA3U, p3, 1U, &stream[l1 + l2], sizeof(stream) - l1 - l2, &l3));

    size_t total = l1 + l2 + l3;

    /* Feed in uneven 3-byte chunks to exercise mid-frame splits and back-to-back frames. */
    size_t offset = 0U;
    while (offset < total) {
        size_t chunk = (total - offset >= 3U) ? 3U : (total - offset);
        proto_parser_feed_buf(&parser, &stream[offset], chunk);
        offset += chunk;
    }

    TEST_ASSERT_EQUAL_UINT(3U, ctx.count);
    TEST_ASSERT_EQUAL_HEX8(0xA1U, ctx.frames[0].cmd);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(p1, ctx.frames[0].payload, sizeof(p1));
    TEST_ASSERT_EQUAL_HEX8(0xA2U, ctx.frames[1].cmd);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(p2, ctx.frames[1].payload, sizeof(p2));
    TEST_ASSERT_EQUAL_HEX8(0xA3U, ctx.frames[2].cmd);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(p3, ctx.frames[2].payload, sizeof(p3));
}

static void test_noise_and_repeated_sof0_resync(void)
{
    proto_parser_t parser;
    capture_ctx_t ctx;
    (void)memset(&ctx, 0, sizeof(ctx));

    TEST_ASSERT_EQUAL_INT(PROTO_OK, proto_parser_init(&parser, on_frame_capture, &ctx));

    const uint8_t payload[] = {0x12U, 0x34U};
    uint8_t wire[PROTO_MAX_FRAME_LEN];
    size_t wire_len = 0U;
    TEST_ASSERT_EQUAL_INT(PROTO_OK,
                          proto_encode_frame(0x22U, payload, 2U, wire, sizeof(wire), &wire_len));

    /* Leading noise: random bytes, false 0xAA + non-0x55, and repeated 0xAA right before valid 0xAA 0x55. */
    const uint8_t noise[] = {0x00U, 0xFFU, 0xAAU, 0x13U, 0xAAU};
    proto_parser_feed_buf(&parser, noise, sizeof(noise));
    proto_parser_feed_buf(&parser, wire, wire_len);

    TEST_ASSERT_EQUAL_UINT(1U, ctx.count);
    TEST_ASSERT_EQUAL_HEX8(0x22U, ctx.frames[0].cmd);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(payload, ctx.frames[0].payload, sizeof(payload));

    proto_stats_t stats;
    TEST_ASSERT_EQUAL_INT(PROTO_OK, proto_parser_get_stats(&parser, &stats));
    TEST_ASSERT_EQUAL_UINT32(1U, stats.frames_ok);
    TEST_ASSERT_EQUAL_UINT32(sizeof(noise), stats.bytes_dropped);
}

static void test_corrupted_crc_rejected_and_recovers(void)
{
    proto_parser_t parser;
    capture_ctx_t ctx;
    (void)memset(&ctx, 0, sizeof(ctx));

    TEST_ASSERT_EQUAL_INT(PROTO_OK, proto_parser_init(&parser, on_frame_capture, &ctx));

    const uint8_t payload[] = {0x5AU, 0xA5U};
    uint8_t bad_wire[PROTO_MAX_FRAME_LEN];
    uint8_t good_wire[PROTO_MAX_FRAME_LEN];
    size_t bad_len = 0U;
    size_t good_len = 0U;

    TEST_ASSERT_EQUAL_INT(PROTO_OK,
                          proto_encode_frame(0x30U, payload, 2U, bad_wire, sizeof(bad_wire), &bad_len));
    TEST_ASSERT_EQUAL_INT(PROTO_OK,
                          proto_encode_frame(0x31U, payload, 2U, good_wire, sizeof(good_wire), &good_len));

    /* Flip one bit in CRC low byte. */
    bad_wire[bad_len - 1U] ^= 0x01U;

    proto_parser_feed_buf(&parser, bad_wire, bad_len);
    proto_parser_feed_buf(&parser, good_wire, good_len);

    TEST_ASSERT_EQUAL_UINT(1U, ctx.count);
    TEST_ASSERT_EQUAL_HEX8(0x31U, ctx.frames[0].cmd);

    proto_stats_t stats;
    TEST_ASSERT_EQUAL_INT(PROTO_OK, proto_parser_get_stats(&parser, &stats));
    TEST_ASSERT_EQUAL_UINT32(1U, stats.frames_ok);
    TEST_ASSERT_EQUAL_UINT32(1U, stats.err_crc);
}

static void test_oversized_length_rejected_without_overflow(void)
{
    proto_parser_t parser;
    capture_ctx_t ctx;
    (void)memset(&ctx, 0, sizeof(ctx));

    TEST_ASSERT_EQUAL_INT(PROTO_OK, proto_parser_init(&parser, on_frame_capture, &ctx));

    /* Malicious/corrupted frame declaring LEN = 250 (> PROTO_MAX_PAYLOAD_LEN = 240). */
    const uint8_t bad_header[] = {PROTO_SOF0, PROTO_SOF1, 250U};
    proto_parser_feed_buf(&parser, bad_header, sizeof(bad_header));

    /* Immediately followed by a valid frame. */
    const uint8_t payload[] = {0x99U};
    uint8_t good_wire[PROTO_MAX_FRAME_LEN];
    size_t good_len = 0U;
    TEST_ASSERT_EQUAL_INT(PROTO_OK,
                          proto_encode_frame(0x40U, payload, 1U, good_wire, sizeof(good_wire), &good_len));
    proto_parser_feed_buf(&parser, good_wire, good_len);

    TEST_ASSERT_EQUAL_UINT(1U, ctx.count);
    TEST_ASSERT_EQUAL_HEX8(0x40U, ctx.frames[0].cmd);

    proto_stats_t stats;
    TEST_ASSERT_EQUAL_INT(PROTO_OK, proto_parser_get_stats(&parser, &stats));
    TEST_ASSERT_EQUAL_UINT32(1U, stats.frames_ok);
    TEST_ASSERT_EQUAL_UINT32(1U, stats.err_length);
}

static void test_ring_buffer_integration_flow(void)
{
    proto_parser_t parser;
    capture_ctx_t ctx;
    (void)memset(&ctx, 0, sizeof(ctx));

    ring_buffer_t rx_rb;
    uint8_t rx_storage[64];

    TEST_ASSERT_TRUE(rb_init(&rx_rb, rx_storage, sizeof(rx_storage)));
    TEST_ASSERT_EQUAL_INT(PROTO_OK, proto_parser_init(&parser, on_frame_capture, &ctx));

    const uint8_t p1[] = {0x0AU, 0x0BU, 0x0CU};
    uint8_t wire[PROTO_MAX_FRAME_LEN];
    size_t wire_len = 0U;
    TEST_ASSERT_EQUAL_INT(PROTO_OK,
                          proto_encode_frame(0x55U, p1, 3U, wire, sizeof(wire), &wire_len));

    /* Simulate UART ISR pushing first half, main loop draining, then ISR pushing second half. */
    TEST_ASSERT_EQUAL_UINT(4U, rb_push_buf(&rx_rb, &wire[0], 4U));
    TEST_ASSERT_EQUAL_UINT(4U, proto_parser_feed_rb(&parser, &rx_rb));
    TEST_ASSERT_EQUAL_UINT(0U, ctx.count);

    TEST_ASSERT_EQUAL_UINT(wire_len - 4U, rb_push_buf(&rx_rb, &wire[4], wire_len - 4U));
    TEST_ASSERT_EQUAL_UINT(wire_len - 4U, proto_parser_feed_rb(&parser, &rx_rb));

    TEST_ASSERT_EQUAL_UINT(1U, ctx.count);
    TEST_ASSERT_EQUAL_HEX8(0x55U, ctx.frames[0].cmd);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(p1, ctx.frames[0].payload, sizeof(p1));
    TEST_ASSERT_TRUE(rb_is_empty(&rx_rb));
}

static void test_encoder_error_conditions(void)
{
    uint8_t buf[16];
    const uint8_t payload[4] = {1U, 2U, 3U, 4U};
    size_t out_len = 0U;

    TEST_ASSERT_EQUAL_INT(PROTO_ERR_INVALID_ARG,
                          proto_encode_frame(0x01U, payload, 4U, NULL, sizeof(buf), &out_len));
    TEST_ASSERT_EQUAL_INT(PROTO_ERR_INVALID_ARG,
                          proto_encode_frame(0x01U, payload, 4U, buf, sizeof(buf), NULL));
    TEST_ASSERT_EQUAL_INT(PROTO_ERR_INVALID_ARG,
                          proto_encode_frame(0x01U, NULL, 4U, buf, sizeof(buf), &out_len));
    TEST_ASSERT_EQUAL_INT(PROTO_ERR_PAYLOAD_TOO_LARGE,
                          proto_encode_frame(0x01U, payload, (uint8_t)(PROTO_MAX_PAYLOAD_LEN + 1U),
                                             buf, sizeof(buf), &out_len));
    TEST_ASSERT_EQUAL_INT(PROTO_ERR_BUFFER_TOO_SMALL,
                          proto_encode_frame(0x01U, payload, 4U, buf, 9U, &out_len));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_encode_and_decode_basic_frame);
    RUN_TEST(test_zero_length_payload_frame);
    RUN_TEST(test_max_length_payload_boundary);
    RUN_TEST(test_concatenated_and_partial_frames);
    RUN_TEST(test_noise_and_repeated_sof0_resync);
    RUN_TEST(test_corrupted_crc_rejected_and_recovers);
    RUN_TEST(test_oversized_length_rejected_without_overflow);
    RUN_TEST(test_ring_buffer_integration_flow);
    RUN_TEST(test_encoder_error_conditions);
    return UNITY_END();
}
