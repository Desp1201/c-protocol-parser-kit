#include "unity.h"

#include "proto/ring_buffer.h"

void setUp(void)
{
}

void tearDown(void)
{
}

static void test_rb_init_validation(void)
{
    ring_buffer_t rb;
    uint8_t storage[8];

    TEST_ASSERT_FALSE(rb_init(NULL, storage, sizeof(storage)));
    TEST_ASSERT_FALSE(rb_init(&rb, NULL, sizeof(storage)));
    TEST_ASSERT_FALSE(rb_init(&rb, storage, 0U));

    TEST_ASSERT_TRUE(rb_init(&rb, storage, sizeof(storage)));
    TEST_ASSERT_TRUE(rb_is_empty(&rb));
    TEST_ASSERT_FALSE(rb_is_full(&rb));
    TEST_ASSERT_EQUAL_UINT(0U, rb_count(&rb));
    TEST_ASSERT_EQUAL_UINT(sizeof(storage), rb_free_space(&rb));
}

static void test_rb_fifo_push_peek_pop(void)
{
    ring_buffer_t rb;
    uint8_t storage[4];
    uint8_t byte = 0U;

    TEST_ASSERT_TRUE(rb_init(&rb, storage, sizeof(storage)));

    TEST_ASSERT_TRUE(rb_push(&rb, 0x11U));
    TEST_ASSERT_TRUE(rb_push(&rb, 0x22U));
    TEST_ASSERT_TRUE(rb_push(&rb, 0x33U));
    TEST_ASSERT_TRUE(rb_push(&rb, 0x44U));
    TEST_ASSERT_TRUE(rb_is_full(&rb));
    TEST_ASSERT_FALSE(rb_push(&rb, 0x55U));

    TEST_ASSERT_TRUE(rb_peek(&rb, &byte));
    TEST_ASSERT_EQUAL_HEX8(0x11U, byte);
    TEST_ASSERT_EQUAL_UINT(4U, rb_count(&rb));

    TEST_ASSERT_TRUE(rb_pop(&rb, &byte));
    TEST_ASSERT_EQUAL_HEX8(0x11U, byte);
    TEST_ASSERT_TRUE(rb_pop(&rb, &byte));
    TEST_ASSERT_EQUAL_HEX8(0x22U, byte);
    TEST_ASSERT_TRUE(rb_pop(&rb, &byte));
    TEST_ASSERT_EQUAL_HEX8(0x33U, byte);
    TEST_ASSERT_TRUE(rb_pop(&rb, &byte));
    TEST_ASSERT_EQUAL_HEX8(0x44U, byte);

    TEST_ASSERT_TRUE(rb_is_empty(&rb));
    TEST_ASSERT_FALSE(rb_pop(&rb, &byte));
}

static void test_rb_wraparound_multiple_cycles(void)
{
    ring_buffer_t rb;
    uint8_t storage[5];
    uint8_t out = 0U;

    TEST_ASSERT_TRUE(rb_init(&rb, storage, sizeof(storage)));

    for (uint8_t cycle = 0U; cycle < 10U; ++cycle) {
        uint8_t base = (uint8_t)(cycle * 3U);
        TEST_ASSERT_TRUE(rb_push(&rb, (uint8_t)(base + 0U)));
        TEST_ASSERT_TRUE(rb_push(&rb, (uint8_t)(base + 1U)));
        TEST_ASSERT_TRUE(rb_push(&rb, (uint8_t)(base + 2U)));
        TEST_ASSERT_EQUAL_UINT(3U, rb_count(&rb));

        TEST_ASSERT_TRUE(rb_pop(&rb, &out));
        TEST_ASSERT_EQUAL_HEX8((uint8_t)(base + 0U), out);
        TEST_ASSERT_TRUE(rb_pop(&rb, &out));
        TEST_ASSERT_EQUAL_HEX8((uint8_t)(base + 1U), out);
        TEST_ASSERT_TRUE(rb_pop(&rb, &out));
        TEST_ASSERT_EQUAL_HEX8((uint8_t)(base + 2U), out);
        TEST_ASSERT_TRUE(rb_is_empty(&rb));
    }
}

static void test_rb_bulk_push_pop_and_reset(void)
{
    ring_buffer_t rb;
    uint8_t storage[4];
    const uint8_t input[6] = {1U, 2U, 3U, 4U, 5U, 6U};
    uint8_t output[6] = {0U};

    TEST_ASSERT_TRUE(rb_init(&rb, storage, sizeof(storage)));

    /* Only 4 bytes fit in a 4-byte ring buffer. */
    TEST_ASSERT_EQUAL_UINT(4U, rb_push_buf(&rb, input, sizeof(input)));
    TEST_ASSERT_TRUE(rb_is_full(&rb));

    TEST_ASSERT_EQUAL_UINT(2U, rb_pop_buf(&rb, output, 2U));
    TEST_ASSERT_EQUAL_HEX8(1U, output[0]);
    TEST_ASSERT_EQUAL_HEX8(2U, output[1]);
    TEST_ASSERT_EQUAL_UINT(2U, rb_count(&rb));

    rb_reset(&rb);
    TEST_ASSERT_TRUE(rb_is_empty(&rb));
    TEST_ASSERT_EQUAL_UINT(4U, rb_free_space(&rb));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_rb_init_validation);
    RUN_TEST(test_rb_fifo_push_peek_pop);
    RUN_TEST(test_rb_wraparound_multiple_cycles);
    RUN_TEST(test_rb_bulk_push_pop_and_reset);
    return UNITY_END();
}
