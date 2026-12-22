#include "proto/ring_buffer.h"

bool rb_init(ring_buffer_t *rb, uint8_t *storage, size_t capacity)
{
    if ((rb == NULL) || (storage == NULL) || (capacity == 0U)) {
        return false;
    }

    rb->storage = storage;
    rb->capacity = capacity;
    rb->head = 0U;
    rb->tail = 0U;
    rb->count = 0U;
    return true;
}

void rb_reset(ring_buffer_t *rb)
{
    if (rb == NULL) {
        return;
    }

    rb->head = 0U;
    rb->tail = 0U;
    rb->count = 0U;
}

bool rb_push(ring_buffer_t *rb, uint8_t byte)
{
    if ((rb == NULL) || (rb->storage == NULL) || (rb->count >= rb->capacity)) {
        return false;
    }

    rb->storage[rb->head] = byte;
    rb->head = (rb->head + 1U) % rb->capacity;
    rb->count++;
    return true;
}

size_t rb_push_buf(ring_buffer_t *rb, const uint8_t *data, size_t len)
{
    if ((rb == NULL) || (data == NULL) || (len == 0U)) {
        return 0U;
    }

    size_t pushed = 0U;
    while ((pushed < len) && rb_push(rb, data[pushed])) {
        pushed++;
    }
    return pushed;
}

bool rb_pop(ring_buffer_t *rb, uint8_t *out)
{
    if ((rb == NULL) || (rb->storage == NULL) || (out == NULL) || (rb->count == 0U)) {
        return false;
    }

    *out = rb->storage[rb->tail];
    rb->tail = (rb->tail + 1U) % rb->capacity;
    rb->count--;
    return true;
}

size_t rb_pop_buf(ring_buffer_t *rb, uint8_t *out, size_t len)
{
    if ((rb == NULL) || (out == NULL) || (len == 0U)) {
        return 0U;
    }

    size_t popped = 0U;
    while ((popped < len) && rb_pop(rb, &out[popped])) {
        popped++;
    }
    return popped;
}

bool rb_peek(const ring_buffer_t *rb, uint8_t *out)
{
    if ((rb == NULL) || (rb->storage == NULL) || (out == NULL) || (rb->count == 0U)) {
        return false;
    }

    *out = rb->storage[rb->tail];
    return true;
}

size_t rb_count(const ring_buffer_t *rb)
{
    if (rb == NULL) {
        return 0U;
    }
    return rb->count;
}

size_t rb_free_space(const ring_buffer_t *rb)
{
    if ((rb == NULL) || (rb->count > rb->capacity)) {
        return 0U;
    }
    return rb->capacity - rb->count;
}

bool rb_is_empty(const ring_buffer_t *rb)
{
    return (rb == NULL) || (rb->count == 0U);
}

bool rb_is_full(const ring_buffer_t *rb)
{
    return (rb != NULL) && (rb->capacity > 0U) && (rb->count >= rb->capacity);
}
