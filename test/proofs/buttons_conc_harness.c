// SPDX-License-Identifier: GPL-2.0
/*
 * I24 (concurrency model of driver/emsy_lcd/buttons.c):
 * Links directly against the real emsy_debounce.c and emsy_ring.c.
 * Models a single button with per-button mutex b->lock and shared spinlock
 * p->ring_lock across 4 nondeterministic steps of emsy_btn_thread and
 * emsy_btn_settle (with GPIO sampled while b->lock is held, and `now` captured
 * before sampling in settle). Proves:
 *   - Strict lock ordering b->lock -> p->ring_lock (no inversion)
 *   - Emitted events in the ring strictly alternate press/release (I4)
 *   - Per-button timestamps in the ring are non-decreasing and >= 20 ms apart (I12/I13)
 *
 * NOTE: This proves the concurrency protocol model; kernel runtime checks
 * (lockdep, KASAN, kmemleak, probe unwind C3, debugfs teardown C11) remain
 * covered by QEMU VM CI + code review.
 */
#include "emsy_debounce.h"
#include "emsy_ring.h"

bool nondet_bool(void);
u64 nondet_u64(void);

struct model {
	struct debounce db;
	struct emsy_ring ring;
	bool btn_lock_held;
	bool ring_lock_held;
	u64 settle_clock;
};

static void lock_btn(struct model *m)
{
	__CPROVER_assert(!m->ring_lock_held, "I24 lock order: b->lock before ring_lock");
	__CPROVER_assert(!m->btn_lock_held, "I24 b->lock not re-entered");
	m->btn_lock_held = true;
}

static void unlock_btn(struct model *m)
{
	__CPROVER_assert(m->btn_lock_held, "I24 b->lock held on unlock");
	m->btn_lock_held = false;
}

static void model_emit(struct model *m, bool pressed, u64 ts)
{
	struct emsy_btn_event ev = { .timestamp_ns = ts, .button = 0, .pressed = pressed };

	__CPROVER_assert(!m->ring_lock_held, "I24 ring_lock not re-entered");
	m->ring_lock_held = true;
	emsy_ring_push(&m->ring, &ev);
	m->ring_lock_held = false;
}

static void step_settle(struct model *m)
{
	u64 now = nondet_u64();
	bool level = nondet_bool();

	lock_btn(m);
	__CPROVER_assume(now < (1ULL << 63) && now >= m->settle_clock);
	m->settle_clock = now;
	if (m->db.window_open && now >= m->db.window_end_ns) {
		if (debounce_timeout(&m->db, now, level))
			model_emit(m, level, now);
	}
	unlock_btn(m);
}

static void maybe_preempt_settle(struct model *m)
{
	if (!m->btn_lock_held && nondet_bool())
		step_settle(m);
}

static void step_irq_thread(struct model *m)
{
	u64 ts = nondet_u64();
	bool level = nondet_bool();
	bool emit;

	__CPROVER_assume(ts < (1ULL << 63));
	lock_btn(m);
	emit = debounce_edge(&m->db, ts, level);
	maybe_preempt_settle(m);
	if (emit)
		model_emit(m, level, ts);
	unlock_btn(m);
}

void i24_buttons_conc(void)
{
	struct model m = { 0 };
	struct emsy_btn_event prev, cur;
	bool have_prev = false;
	int i;

	m.db.reported = nondet_bool();
	for (i = 0; i < 4; i++) {
		if (nondet_bool())
			step_irq_thread(&m);
		else
			step_settle(&m);
	}
	__CPROVER_assert(!m.btn_lock_held && !m.ring_lock_held, "I24 locks released");
	for (i = 0; i < 8; i++) {
		if (!emsy_ring_pop(&m.ring, &cur))
			break;
		if (have_prev) {
			__CPROVER_assert(cur.pressed != prev.pressed, "I24 I4 emits alternate");
			__CPROVER_assert(cur.timestamp_ns >= prev.timestamp_ns,
					 "I24 I13 per-button timestamps monotonic");
			__CPROVER_assert(cur.timestamp_ns - prev.timestamp_ns >= EMSY_DEBOUNCE_NS,
					 "I24 I12 >= 20 ms apart");
		}
		prev = cur;
		have_prev = true;
	}
}
