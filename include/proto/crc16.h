#ifndef PROTO_CRC16_H
#define PROTO_CRC16_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initial value for CRC-16/CCITT-FALSE (poly 0x1021, init 0xFFFF).
 */
#define CRC16_CCITT_INIT ((uint16_t)0xFFFFU)

/**
 * @brief Incrementally update a CRC-16/CCITT-FALSE checksum.
 *
 * Parameters: poly = 0x1021, init = 0xFFFF, refin = false, refout = false, xorout = 0x0000.
 *
 * @param crc  Previous CRC value (use CRC16_CCITT_INIT for the first chunk).
 * @param data Pointer to input bytes (may be NULL only when len == 0).
 * @param len  Number of bytes to process.
 * @return Updated 16-bit CRC value.
 */
uint16_t crc16_ccitt_update(uint16_t crc, const uint8_t *data, size_t len);

/**
 * @brief Compute CRC-16/CCITT-FALSE over a contiguous buffer.
 *
 * @param data Pointer to input bytes (may be NULL only when len == 0).
 * @param len  Number of bytes to process.
 * @return 16-bit CRC value.
 */
uint16_t crc16_ccitt_compute(const uint8_t *data, size_t len);

#ifdef __cplusplus
}
#endif

#endif /* PROTO_CRC16_H */
