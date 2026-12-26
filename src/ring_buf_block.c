//============================================================================
// Lock-Free Ring Buffer (LFRB) for embedded systems - optional block API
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
RingBufCtr RingBuf_put_block(RingBuf * const me,
                             RingBufElement const * const src,
                             RingBufCtr const len) {
    if (len == 0U) {
        return 0U;
    }
    RingBufCtr head = atomic_load_explicit(&me->head, memory_order_relaxed);
    RingBufCtr const tail =
        atomic_load_explicit(&me->tail, memory_order_acquire);
    RingBufCtr const end = me->end;
    RingBufCtr n_free;
    if (head < tail) {
        n_free = (RingBufCtr)(tail - head - 1U);
    }
    else {
        n_free = (RingBufCtr)((end - head) + tail - 1U);
    }
    RingBufCtr const n = (len < n_free) ? len : n_free;
    if (n == 0U) {
        return 0U;
    }

    RingBufElement * const buf = me->buf;
    RingBufCtr const to_end = (RingBufCtr)(end - head);
    RingBufCtr const first = (n < to_end) ? n : to_end;
    memcpy(&buf[head], src, (size_t)first * sizeof(RingBufElement));

    RingBufCtr const second = (RingBufCtr)(n - first);
    if (second > 0U) {
        memcpy(&buf[0], &src[first],
               (size_t)second * sizeof(RingBufElement));
        head = second;
    }
    else {
        head = (RingBufCtr)(head + first);
        if (head == end) {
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
    if (len == 0U) {
        return 0U;
    }
    RingBufCtr tail = atomic_load_explicit(&me->tail, memory_order_relaxed);
    RingBufCtr const head =
        atomic_load_explicit(&me->head, memory_order_acquire);
    RingBufCtr const end = me->end;
    RingBufCtr used;
    if (head >= tail) {
        used = (RingBufCtr)(head - tail);
    }
    else {
        used = (RingBufCtr)((end - tail) + head);
    }
    RingBufCtr const n = (len < used) ? len : used;
    if (n == 0U) {
        return 0U;
    }

    RingBufElement const * const buf = me->buf;
    RingBufCtr const to_end = (RingBufCtr)(end - tail);
    RingBufCtr const first = (n < to_end) ? n : to_end;
    memcpy(dst, &buf[tail], (size_t)first * sizeof(RingBufElement));

    RingBufCtr const second = (RingBufCtr)(n - first);
    if (second > 0U) {
        memcpy(&dst[first], &buf[0],
               (size_t)second * sizeof(RingBufElement));
        tail = second;
    }
    else {
        tail = (RingBufCtr)(tail + first);
        if (tail == end) {
            tail = 0U;
        }
    }
    atomic_store_explicit(&me->tail, tail, memory_order_release);
    return n;
}
