//============================================================================
// Lock-Free Ring Buffer (LFRB) for embedded systems
// GitHub: https://github.com/QuantumLeaps/lock-free-ring-buffer
//
//                    Q u a n t u m  L e a P s
//                    ------------------------
//                    Modern Embedded Software
//
// Copyright (C) 2005 Quantum Leaps, <state-machine.com>.
//
// SPDX-License-Identifier: MIT
//
// Permission is hereby granted, free of charge, to any person obtaining a
// copy of this software and associated documentation files (the "Software"),
// to deal in the Software without restriction, including without limitation
// the rights to use, copy, modify, merge, publish, distribute, sublicense,
// and/or sell copies of the Software, and to permit persons to whom the
// Software is furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL
// THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
// FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER
// DEALINGS IN THE SOFTWARE.
//============================================================================
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ring_buf.h"

//............................................................................
void RingBuf_ctor(RingBuf * const me,
                  RingBufElement sto[], RingBufCtr sto_len) {
    me->buf  = &sto[0];
    me->end  = sto_len;
    atomic_store(&me->head, 0U);  // initialize head atomically
    atomic_store(&me->tail, 0U);  // initialize tail atomically
}
//............................................................................
bool RingBuf_put(RingBuf * const me, RingBufElement const el) {
    RingBufCtr head =
        atomic_load_explicit(&me->head, memory_order_relaxed) + 1U;
    if (head == me->end) {
        head = 0U;
    }
    RingBufCtr tail = atomic_load_explicit(&me->tail, memory_order_acquire);
    if (head != tail) { // buffer NOT full?
        me->buf[atomic_load_explicit(&me->head, memory_order_relaxed)] = el;
        atomic_store_explicit(&me->head, head, memory_order_release);
        return true;
    }
    else {
        return false; // buffer full
    }
}
//............................................................................
bool RingBuf_get(RingBuf * const me, RingBufElement *pel) {
    RingBufCtr tail = atomic_load_explicit(&me->tail, memory_order_relaxed);
    RingBufCtr head = atomic_load_explicit(&me->head, memory_order_acquire);
    if (head != tail) { // buffer NOT empty?
        *pel = me->buf[tail];
        ++tail;
        if (tail == me->end) {
            tail = 0U;
        }
        atomic_store_explicit(&me->tail, tail, memory_order_release);
        return true;
    }
    else {
        return false; // buffer empty
    }
}
//............................................................................
RingBufCtr RingBuf_num_free(RingBuf * const me) {
    RingBufCtr head = atomic_load_explicit(&me->head, memory_order_acquire);
    RingBufCtr tail = atomic_load_explicit(&me->tail, memory_order_relaxed);
    if (head == tail) { // buffer empty?
        return (RingBufCtr)(me->end - 1U);
    }
    else if (head < tail) {
        return (RingBufCtr)(tail - head - 1U);
    }
    else {
        return (RingBufCtr)(me->end + tail - head - 1U);
    }
}

//............................................................................
void RingBuf_process_all(RingBuf * const me, RingBufHandler handler) {
    RingBufCtr tail = atomic_load_explicit(&me->tail, memory_order_relaxed);
    RingBufCtr head = atomic_load_explicit(&me->head, memory_order_acquire);
    while (head != tail) { // buffer NOT empty?
        (*handler)(me->buf[tail]);
        ++tail;
        if (tail == me->end) {
            tail = 0U;
        }
        atomic_store_explicit(&me->tail, tail, memory_order_release);
    }
}
//............................................................................
RingBufCtr RingBuf_put_block(RingBuf * const me,
                             RingBufElement const * const src,
                             RingBufCtr const len) {
    RingBufCtr head = atomic_load_explicit(&me->head, memory_order_relaxed);
    RingBufCtr tail = atomic_load_explicit(&me->tail, memory_order_acquire);
    RingBufCtr free;
    if (head < tail) {
        free = (RingBufCtr)(tail - head - 1U);
    }
    else {
        free = (RingBufCtr)((me->end - head) + tail - 1U);
    }
    RingBufCtr const n = (len < free) ? len : free;
    if (n == 0U) {
        return 0U;
    }

    RingBufCtr const to_end = (RingBufCtr)(me->end - head);
    RingBufCtr const first = (n < to_end) ? n : to_end;
    memcpy(&me->buf[head], src, (size_t)first * sizeof(RingBufElement));

    RingBufCtr const second = (RingBufCtr)(n - first);
    if (second > 0U) {
        memcpy(&me->buf[0], &src[first],
               (size_t)second * sizeof(RingBufElement));
        head = second;
    }
    else {
        head = (RingBufCtr)(head + first);
        if (head == me->end) {
            head = 0U;
        }
    }
    atomic_store_explicit(&me->head, head, memory_order_release);
    return n;
}
//............................................................................
RingBufCtr RingBuf_get_block(RingBuf * const me,
                             RingBufElement * const dst,
                             RingBufCtr const len) {
    RingBufCtr tail = atomic_load_explicit(&me->tail, memory_order_relaxed);
    RingBufCtr head = atomic_load_explicit(&me->head, memory_order_acquire);
    RingBufCtr used;
    if (head >= tail) {
        used = (RingBufCtr)(head - tail);
    }
    else {
        used = (RingBufCtr)((me->end - tail) + head);
    }
    RingBufCtr const n = (len < used) ? len : used;
    if (n == 0U) {
        return 0U;
    }

    RingBufCtr const to_end = (RingBufCtr)(me->end - tail);
    RingBufCtr const first = (n < to_end) ? n : to_end;
    memcpy(dst, &me->buf[tail], (size_t)first * sizeof(RingBufElement));

    RingBufCtr const second = (RingBufCtr)(n - first);
    if (second > 0U) {
        memcpy(&dst[first], &me->buf[0],
               (size_t)second * sizeof(RingBufElement));
        tail = second;
    }
    else {
        tail = (RingBufCtr)(tail + first);
        if (tail == me->end) {
            tail = 0U;
        }
    }
    atomic_store_explicit(&me->tail, tail, memory_order_release);
    return n;
}
