#include "proto/protocol_parser.h"

#include <string.h>

#include "proto/crc16.h"

proto_status_t proto_parser_init(proto_parser_t *parser,
                                 proto_frame_cb_t on_frame,
                                 void *user_ctx)
{
    if (parser == NULL) {
        return PROTO_ERR_INVALID_ARG;
    }

    (void)memset(parser, 0, sizeof(*parser));
    parser->state = PROTO_STATE_WAIT_SOF0;
    parser->on_frame = on_frame;
    parser->user_ctx = user_ctx;
    return PROTO_OK;
}

void proto_parser_reset(proto_parser_t *parser)
{
    if (parser == NULL) {
        return;
    }

    parser->state = PROTO_STATE_WAIT_SOF0;
    parser->expected_len = 0U;
    parser->cmd = 0U;
    parser->payload_idx = 0U;
    parser->rx_crc_hi = 0U;
    parser->running_crc = CRC16_CCITT_INIT;
}

void proto_parser_reset_stats(proto_parser_t *parser)
{
    if (parser == NULL) {
        return;
    }

    (void)memset(&parser->stats, 0, sizeof(parser->stats));
}

void proto_parser_feed_byte(proto_parser_t *parser, uint8_t byte)
{
    if (parser == NULL) {
        return;
    }

    switch (parser->state) {
        case PROTO_STATE_WAIT_SOF0:
            if (byte == PROTO_SOF0) {
                parser->state = PROTO_STATE_WAIT_SOF1;
            } else {
                parser->stats.bytes_dropped++;
            }
            break;

        case PROTO_STATE_WAIT_SOF1:
            if (byte == PROTO_SOF1) {
                parser->state = PROTO_STATE_WAIT_LEN;
            } else if (byte == PROTO_SOF0) {
                /* Previous 0xAA was noise; keep current 0xAA as candidate SOF0. */
                parser->stats.bytes_dropped++;
                parser->state = PROTO_STATE_WAIT_SOF1;
            } else {
                parser->stats.bytes_dropped += 2U;
                parser->state = PROTO_STATE_WAIT_SOF0;
            }
            break;

        case PROTO_STATE_WAIT_LEN:
            if (byte > PROTO_MAX_PAYLOAD_LEN) {
                parser->stats.err_length++;
                parser->stats.bytes_dropped += 3U;
                parser->state = PROTO_STATE_WAIT_SOF0;
            } else {
                parser->expected_len = byte;
                parser->payload_idx = 0U;
                parser->running_crc = crc16_ccitt_update(CRC16_CCITT_INIT, &byte, 1U);
                parser->state = PROTO_STATE_WAIT_CMD;
            }
            break;

        case PROTO_STATE_WAIT_CMD:
            parser->cmd = byte;
            parser->running_crc = crc16_ccitt_update(parser->running_crc, &byte, 1U);
            if (parser->expected_len == 0U) {
                parser->state = PROTO_STATE_WAIT_CRC_HI;
            } else {
                parser->state = PROTO_STATE_WAIT_PAYLOAD;
            }
            break;

        case PROTO_STATE_WAIT_PAYLOAD:
            parser->payload_buf[parser->payload_idx] = byte;
            parser->payload_idx++;
            parser->running_crc = crc16_ccitt_update(parser->running_crc, &byte, 1U);
            if (parser->payload_idx >= parser->expected_len) {
                parser->state = PROTO_STATE_WAIT_CRC_HI;
            }
            break;

        case PROTO_STATE_WAIT_CRC_HI:
            parser->rx_crc_hi = byte;
            parser->state = PROTO_STATE_WAIT_CRC_LO;
            break;

        case PROTO_STATE_WAIT_CRC_LO: {
            uint16_t rx_crc = (uint16_t)(((uint16_t)parser->rx_crc_hi << 8U) | (uint16_t)byte);
            if (rx_crc == parser->running_crc) {
                parser->stats.frames_ok++;
                if (parser->on_frame != NULL) {
                    proto_frame_t frame;
                    frame.cmd = parser->cmd;
                    frame.len = parser->expected_len;
                    frame.payload = (parser->expected_len > 0U) ? parser->payload_buf : NULL;
                    parser->on_frame(&frame, parser->user_ctx);
                }
            } else {
                parser->stats.err_crc++;
            }
            parser->state = PROTO_STATE_WAIT_SOF0;
            break;
        }

        default:
            proto_parser_reset(parser);
            break;
    }
}

void proto_parser_feed_buf(proto_parser_t *parser, const uint8_t *data, size_t len)
{
    if ((parser == NULL) || (data == NULL) || (len == 0U)) {
        return;
    }

    for (size_t i = 0U; i < len; ++i) {
        proto_parser_feed_byte(parser, data[i]);
    }
}

size_t proto_parser_feed_rb(proto_parser_t *parser, ring_buffer_t *rb)
{
    if ((parser == NULL) || (rb == NULL)) {
        return 0U;
    }

    size_t consumed = 0U;
    uint8_t byte = 0U;
    while (rb_pop(rb, &byte)) {
        proto_parser_feed_byte(parser, byte);
        consumed++;
    }
    return consumed;
}

proto_status_t proto_parser_get_stats(const proto_parser_t *parser, proto_stats_t *out_stats)
{
    if ((parser == NULL) || (out_stats == NULL)) {
        return PROTO_ERR_INVALID_ARG;
    }

    *out_stats = parser->stats;
    return PROTO_OK;
}

proto_status_t proto_encode_frame(uint8_t cmd,
                                  const uint8_t *payload,
                                  uint8_t payload_len,
                                  uint8_t *out_buf,
                                  size_t out_cap,
                                  size_t *out_len)
{
    if ((out_buf == NULL) || (out_len == NULL)) {
        return PROTO_ERR_INVALID_ARG;
    }

    if (payload_len > PROTO_MAX_PAYLOAD_LEN) {
        return PROTO_ERR_PAYLOAD_TOO_LARGE;
    }

    if ((payload_len > 0U) && (payload == NULL)) {
        return PROTO_ERR_INVALID_ARG;
    }

    size_t total_len = PROTO_OVERHEAD_LEN + (size_t)payload_len;
    if (out_cap < total_len) {
        return PROTO_ERR_BUFFER_TOO_SMALL;
    }

    out_buf[0] = PROTO_SOF0;
    out_buf[1] = PROTO_SOF1;
    out_buf[2] = payload_len;
    out_buf[3] = cmd;

    if (payload_len > 0U) {
        (void)memcpy(&out_buf[4], payload, (size_t)payload_len);
    }

    uint16_t crc = crc16_ccitt_compute(&out_buf[2], (size_t)payload_len + 2U);
    out_buf[4U + (size_t)payload_len] = (uint8_t)((crc >> 8U) & 0xFFU);
    out_buf[5U + (size_t)payload_len] = (uint8_t)(crc & 0xFFU);

    *out_len = total_len;
    return PROTO_OK;
}
