#include "proto/crc16.h"

#define CRC16_CCITT_POLY ((uint16_t)0x1021U)

uint16_t crc16_ccitt_update(uint16_t crc, const uint8_t *data, size_t len)
{
    if ((data == NULL) || (len == 0U)) {
        return crc;
    }

    for (size_t i = 0U; i < len; ++i) {
        crc ^= (uint16_t)((uint16_t)data[i] << 8U);
        for (uint8_t bit = 0U; bit < 8U; ++bit) {
            if ((crc & 0x8000U) != 0U) {
                crc = (uint16_t)((uint16_t)(crc << 1U) ^ CRC16_CCITT_POLY);
            } else {
                crc = (uint16_t)(crc << 1U);
            }
        }
    }

    return crc;
}

uint16_t crc16_ccitt_compute(const uint8_t *data, size_t len)
{
    return crc16_ccitt_update(CRC16_CCITT_INIT, data, len);
}
