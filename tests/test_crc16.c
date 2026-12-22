#include "unity.h"

#include "proto/crc16.h"

void setUp(void)
{
}

void tearDown(void)
{
}

static void test_crc16_standard_check_vector(void)
{
    /* Standard CRC-16/CCITT-FALSE check value for ASCII "123456789" is 0x29B1. */
    const uint8_t data[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
    uint16_t crc = crc16_ccitt_compute(data, sizeof(data));
    TEST_ASSERT_EQUAL_HEX16(0x29B1U, crc);
}

static void test_crc16_empty_and_null_safe(void)
{
    const uint8_t dummy = 0x55U;
    TEST_ASSERT_EQUAL_HEX16(CRC16_CCITT_INIT, crc16_ccitt_compute(&dummy, 0U));
    TEST_ASSERT_EQUAL_HEX16(CRC16_CCITT_INIT, crc16_ccitt_compute(NULL, 0U));
    TEST_ASSERT_EQUAL_HEX16(CRC16_CCITT_INIT, crc16_ccitt_compute(NULL, 5U));
}

static void test_crc16_incremental_matches_oneshot(void)
{
    const uint8_t data[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
    uint16_t crc = CRC16_CCITT_INIT;

    crc = crc16_ccitt_update(crc, &data[0], 3U);
    crc = crc16_ccitt_update(crc, &data[3], 4U);
    crc = crc16_ccitt_update(crc, &data[7], 2U);

    TEST_ASSERT_EQUAL_HEX16(0x29B1U, crc);
}

static void test_crc16_single_byte_streaming(void)
{
    const uint8_t data[] = {0x04U, 0x01U, 0xDEU, 0xADU, 0xBEU, 0xEFU};
    uint16_t oneshot = crc16_ccitt_compute(data, sizeof(data));

    uint16_t stream = CRC16_CCITT_INIT;
    for (size_t i = 0U; i < sizeof(data); ++i) {
        stream = crc16_ccitt_update(stream, &data[i], 1U);
    }

    TEST_ASSERT_EQUAL_HEX16(oneshot, stream);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_crc16_standard_check_vector);
    RUN_TEST(test_crc16_empty_and_null_safe);
    RUN_TEST(test_crc16_incremental_matches_oneshot);
    RUN_TEST(test_crc16_single_byte_streaming);
    return UNITY_END();
}
