#ifndef PROTO_RING_BUFFER_H
#define PROTO_RING_BUFFER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Zero-malloc byte ring buffer (caller owns storage).
 */
typedef struct {
    uint8_t *storage;
    size_t capacity;
    size_t head;
    size_t tail;
    size_t count;
} ring_buffer_t;

/**
 * @brief Initialize a ring buffer with caller-provided storage.
 *
 * @param rb       Ring buffer instance.
 * @param storage  Backing byte array.
 * @param capacity Size of backing array in bytes (must be > 0).
 * @return true on success, false on invalid arguments.
 */
bool rb_init(ring_buffer_t *rb, uint8_t *storage, size_t capacity);

/**
 * @brief Reset ring buffer to empty state (retains backing storage).
 */
void rb_reset(ring_buffer_t *rb);

/**
 * @brief Push a single byte into the ring buffer.
 *
 * @return true if stored, false if full or invalid argument.
 */
bool rb_push(ring_buffer_t *rb, uint8_t byte);

/**
 * @brief Push up to len bytes into the ring buffer.
 *
 * @return Number of bytes actually pushed (stops early if full).
 */
size_t rb_push_buf(ring_buffer_t *rb, const uint8_t *data, size_t len);

/**
 * @brief Pop a single byte from the ring buffer.
 *
 * @param rb   Ring buffer instance.
 * @param out  Destination pointer for popped byte.
 * @return true if a byte was popped, false if empty or invalid argument.
 */
bool rb_pop(ring_buffer_t *rb, uint8_t *out);

/**
 * @brief Pop up to len bytes from the ring buffer.
 *
 * @return Number of bytes actually popped.
 */
size_t rb_pop_buf(ring_buffer_t *rb, uint8_t *out, size_t len);

/**
 * @brief Peek at the oldest byte without removing it.
 */
bool rb_peek(const ring_buffer_t *rb, uint8_t *out);

/**
 * @brief Number of bytes currently stored in the ring buffer.
 */
size_t rb_count(const ring_buffer_t *rb);

/**
 * @brief Remaining free capacity in bytes.
 */
size_t rb_free_space(const ring_buffer_t *rb);

/**
 * @brief Return true if the ring buffer contains no bytes.
 */
bool rb_is_empty(const ring_buffer_t *rb);

/**
 * @brief Return true if the ring buffer is full.
 */
bool rb_is_full(const ring_buffer_t *rb);

#ifdef __cplusplus
}
#endif

#endif /* PROTO_RING_BUFFER_H */
