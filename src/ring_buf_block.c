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
    RingBufCtr head = atomic_load_explicit(&me->head, memory_order_relaxed);
    RingBufCtr const tail =
        atomic_load_explicit(&me->tail, memory_order_acquire);
    RingBufCtr const end = me->end;
    RingBufCtr n_free = (RingBufCtr)(tail - head - 1U);
    if (head >= tail) {
        n_free = (RingBufCtr)(n_free + end);
    }
    RingBufCtr const n = (len < n_free) ? len : n_free;
    if (n == 0U) {
        return 0U;
    }

    RingBufCtr const to_end = (RingBufCtr)(end - head);
    if (n < to_end) {
        memcpy(&me->buf[head], src, (size_t)n * sizeof(RingBufElement));
        head = (RingBufCtr)(head + n);
    }
    else {
        memcpy(&me->buf[head], src, (size_t)to_end * sizeof(RingBufElement));
        RingBufCtr const second = (RingBufCtr)(n - to_end);
        if (second > 0U) {
            memcpy(&me->buf[0], &src[to_end],
                   (size_t)second * sizeof(RingBufElement));
        }
        head = second;
    }
    atomic_store_explicit(&me->head, head, memory_order_release);
    return n;
}
//............................................................................
RingBufCtr RingBuf_get_block(RingBuf * const me,
                             RingBufElement * const dst,
                             RingBufCtr const len) {
    RingBufCtr tail = atomic_load_explicit(&me->tail, memory_order_relaxed);
    RingBufCtr const head =
        atomic_load_explicit(&me->head, memory_order_acquire);
    RingBufCtr const end = me->end;
    RingBufCtr used = (RingBufCtr)(head - tail);
    if (head < tail) {
        used = (RingBufCtr)(used + end);
    }
    RingBufCtr const n = (len < used) ? len : used;
    if (n == 0U) {
        return 0U;
    }

    RingBufCtr const to_end = (RingBufCtr)(end - tail);
    if (n < to_end) {
        memcpy(dst, &me->buf[tail], (size_t)n * sizeof(RingBufElement));
        tail = (RingBufCtr)(tail + n);
    }
    else {
        memcpy(dst, &me->buf[tail], (size_t)to_end * sizeof(RingBufElement));
        RingBufCtr const second = (RingBufCtr)(n - to_end);
        if (second > 0U) {
            memcpy(&dst[to_end], &me->buf[0],
                   (size_t)second * sizeof(RingBufElement));
        }
        tail = second;
    }
    atomic_store_explicit(&me->tail, tail, memory_order_release);
    return n;
}
