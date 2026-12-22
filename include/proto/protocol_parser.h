#ifndef PROTO_PROTOCOL_PARSER_H
#define PROTO_PROTOCOL_PARSER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "proto/ring_buffer.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Wire format:
 *   [SOF0 (0xAA)] [SOF1 (0x55)] [LEN (0..PROTO_MAX_PAYLOAD_LEN)] [CMD] [PAYLOAD (LEN bytes)] [CRC16_HI] [CRC16_LO]
 *
 * CRC16 is CRC-16/CCITT-FALSE over [LEN, CMD, PAYLOAD...], big-endian.
 */
#define PROTO_SOF0            ((uint8_t)0xAAU)
#define PROTO_SOF1            ((uint8_t)0x55U)
#define PROTO_OVERHEAD_LEN    ((size_t)6U)

#ifndef PROTO_MAX_PAYLOAD_LEN
#define PROTO_MAX_PAYLOAD_LEN ((uint8_t)240U)
#endif

#define PROTO_MAX_FRAME_LEN   (PROTO_OVERHEAD_LEN + (size_t)PROTO_MAX_PAYLOAD_LEN)

typedef enum {
    PROTO_OK = 0,
    PROTO_ERR_INVALID_ARG = -1,
    PROTO_ERR_PAYLOAD_TOO_LARGE = -2,
    PROTO_ERR_BUFFER_TOO_SMALL = -3
} proto_status_t;

typedef enum {
    PROTO_STATE_WAIT_SOF0 = 0,
    PROTO_STATE_WAIT_SOF1,
    PROTO_STATE_WAIT_LEN,
    PROTO_STATE_WAIT_CMD,
    PROTO_STATE_WAIT_PAYLOAD,
    PROTO_STATE_WAIT_CRC_HI,
    PROTO_STATE_WAIT_CRC_LO
} proto_state_t;

/**
 * @brief Decoded frame view passed to the application callback.
 *
 * Note: payload points into the parser's internal buffer and is valid only
 * during the callback invocation. Copy it if needed afterwards.
 */
typedef struct {
    uint8_t cmd;
    uint8_t len;
    const uint8_t *payload;
} proto_frame_t;

/**
 * @brief Diagnostic counters for protocol health monitoring.
 */
typedef struct {
    uint32_t frames_ok;
    uint32_t err_crc;
    uint32_t err_length;
    uint32_t bytes_dropped;
} proto_stats_t;

typedef void (*proto_frame_cb_t)(const proto_frame_t *frame, void *user_ctx);

/**
 * @brief Zero-malloc streaming protocol parser instance.
 */
typedef struct {
    proto_state_t state;
    uint8_t expected_len;
    uint8_t cmd;
    uint8_t payload_idx;
    uint8_t rx_crc_hi;
    uint16_t running_crc;
    uint8_t payload_buf[PROTO_MAX_PAYLOAD_LEN];
    proto_frame_cb_t on_frame;
    void *user_ctx;
    proto_stats_t stats;
} proto_parser_t;

/**
 * @brief Initialize a protocol parser instance.
 *
 * @param parser   Parser instance owned by caller.
 * @param on_frame Callback invoked for each valid decoded frame (may be NULL).
 * @param user_ctx Optional opaque user context passed to callback.
 * @return PROTO_OK on success, PROTO_ERR_INVALID_ARG if parser is NULL.
 */
proto_status_t proto_parser_init(proto_parser_t *parser,
                                 proto_frame_cb_t on_frame,
                                 void *user_ctx);

/**
 * @brief Reset parser FSM state (preserves callback and statistics).
 */
void proto_parser_reset(proto_parser_t *parser);

/**
 * @brief Reset diagnostic counters to zero.
 */
void proto_parser_reset_stats(proto_parser_t *parser);

/**
 * @brief Feed a single incoming byte to the parser state machine.
 */
void proto_parser_feed_byte(proto_parser_t *parser, uint8_t byte);

/**
 * @brief Feed a buffer of incoming bytes (handles partial, noisy, and concatenated frames).
 */
void proto_parser_feed_buf(proto_parser_t *parser, const uint8_t *data, size_t len);

/**
 * @brief Drain bytes from a ring buffer and feed them into the parser.
 *
 * @return Number of bytes consumed from the ring buffer.
 */
size_t proto_parser_feed_rb(proto_parser_t *parser, ring_buffer_t *rb);

/**
 * @brief Retrieve a copy of the parser's diagnostic statistics.
 */
proto_status_t proto_parser_get_stats(const proto_parser_t *parser, proto_stats_t *out_stats);

/**
 * @brief Encode a command and optional payload into a wire-format frame.
 *
 * @param cmd         Command ID byte.
 * @param payload     Payload bytes (may be NULL when payload_len == 0).
 * @param payload_len Payload length (0..PROTO_MAX_PAYLOAD_LEN).
 * @param out_buf     Destination buffer for encoded wire frame.
 * @param out_cap     Capacity of destination buffer in bytes.
 * @param out_len     Output parameter receiving total encoded frame length.
 * @return PROTO_OK on success, or negative proto_status_t error code.
 */
proto_status_t proto_encode_frame(uint8_t cmd,
                                  const uint8_t *payload,
                                  uint8_t payload_len,
                                  uint8_t *out_buf,
                                  size_t out_cap,
                                  size_t *out_len);

#ifdef __cplusplus
}
#endif

#endif /* PROTO_PROTOCOL_PARSER_H */
