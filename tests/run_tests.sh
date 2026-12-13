#!/bin/sh
# Automated tests for busyScheduler (run via `make test`).
#
# Ticks are virtual (one scheduler iteration each) and the test
# build skips real delays, so the whole schedule is deterministic:
# every wakeup lands on an exact tick and can be asserted.
#
# Expected schedule (see taskA/B/C.c and disp.c):
#   tick 0: DISP runs, requests A (SLEEPING -> RUNNING), sleeps 4
#   tick 1: B runs, returns WAITING
#   tick 2: A cycle 1, sleeps 3 (wake at 5)
#   tick 3: idle (timers pending)
#   tick 4: DISP timer-wakes, requests C, parks
#   tick 5: A timer-wakes (queued behind C); C cycle 1, sleeps 2
#   tick 6: A cycle 2: signals B (WAITING -> RUNNING), sleeps 3
#   tick 7: C timer-wakes; B cycle 2 runs, sleeps 2 (wake at 9)
#   tick 8: C cycle 2, parks
#   tick 9: A and B timer-wake; A cycle 3, parks
#   tick 10: B cycle 3, parks
#   tick 11: quiescent -> MISSION COMPLETE, exit 0

set -u

cd "$(dirname "$0")/.." || exit 1

FAILURES=0

pass() { echo "PASS: $1"; }
fail() { echo "FAIL: $1"; FAILURES=$((FAILURES + 1)); }

# assert_contains <logfile> <fixed-string> <label>
assert_contains() {
    if grep -qF "$2" "$1"; then
        pass "$3"
    else
        fail "$3 (missing: $2)"
    fi
}

# assert_absent <logfile> <fixed-string> <label>
assert_absent() {
    if grep -qF "$2" "$1"; then
        fail "$3 (unexpected: $2)"
    else
        pass "$3"
    fi
}

TMPDIR_TEST=$(mktemp -d)
trap 'rm -rf "$TMPDIR_TEST"' EXIT

echo "== test-mode run (virtual ticks, no real delays)"
./busyScheduler_test >"$TMPDIR_TEST/test.log" 2>&1
code=$?
if [ "$code" -eq 0 ]; then
    pass "exit code 0"
else
    fail "exit code 0 (got $code)"
fi

LOG="$TMPDIR_TEST/test.log"

assert_contains "$LOG" "MISSION COMPLETE!" "mission complete"
assert_absent "$LOG" "MISSION INCOMPLETE" "no incomplete report"
assert_contains "$LOG" "Scheduler finished at tick 11 (quiescent)" "finishes quiescent at tick 11"
assert_absent "$LOG" "WARNING" "no warnings"

# Timer wakeups land on exact ticks.
assert_contains "$LOG" "tick 4: waking DISP (timer expired, wake_tick=4)" "DISP timer wake at tick 4"
assert_contains "$LOG" "tick 5: waking taskA (timer expired, wake_tick=5)" "taskA timer wake at tick 5"
assert_contains "$LOG" "tick 7: waking taskC (timer expired, wake_tick=7)" "taskC timer wake at tick 7"
assert_contains "$LOG" "tick 9: waking taskA (timer expired, wake_tick=9)" "taskA timer wake at tick 9"
assert_contains "$LOG" "tick 9: waking taskB (timer expired, wake_tick=9)" "taskB timer wake at tick 9"

# Sleep requests are recorded with their wake tick.
assert_contains "$LOG" "tick 0: DISP requests sleep for 4 ticks (wake at tick 4)" "DISP sleep request"
assert_contains "$LOG" "tick 2: taskA requests sleep for 3 ticks (wake at tick 5)" "taskA sleep request"
assert_contains "$LOG" "tick 5: taskC requests sleep for 2 ticks (wake at tick 7)" "taskC sleep request"

# Explicit request wakeups: from SLEEPING and from WAITING.
assert_contains "$LOG" "tick 0: waking taskA via request (was SLEEPING)" "taskA request wake from SLEEPING"
assert_contains "$LOG" "tick 4: waking taskC via request (was SLEEPING)" "taskC request wake from SLEEPING"
assert_contains "$LOG" "tick 1: taskB waiting for event (WAITING)" "taskB enters WAITING at tick 1"
assert_contains "$LOG" "tick 6: waking taskB via request (was WAITING)" "taskB WAITING wakeup path exercised"
assert_contains "$LOG" "DISP check: taskB is WAITING" "DISP observes taskB WAITING"

# Idle tick: virtual time advances while timers are pending.
assert_contains "$LOG" "tick 3: idle (no runnable task; timers pending)" "idle tick 3"

# Final states: every task parked in SLEEPING, no timer left pending,
# nobody left in WAITING, run/wake counts exact.
assert_contains "$LOG" "final: DISP state=SLEEPING timer=none runs=2 timer_wakes=1" "DISP final state"
assert_contains "$LOG" "final: taskA state=SLEEPING timer=none runs=3 timer_wakes=2" "taskA final state"
assert_contains "$LOG" "final: taskB state=SLEEPING timer=none runs=3 timer_wakes=1" "taskB final state"
assert_contains "$LOG" "final: taskC state=SLEEPING timer=none runs=2 timer_wakes=1" "taskC final state"
if grep ">> final:" "$LOG" | grep -q "state=WAITING"; then
    fail "no task left in WAITING"
else
    pass "no task left in WAITING"
fi
assert_absent "$LOG" "timer=pending" "no pending timers left"

# Wakeup order (timer wakes only): DISP, taskA, taskC, taskA, taskB.
seq=$(grep -o 'waking [A-Za-z]* (timer expired' "$LOG" | awk '{print $2}' | tr '\n' ' ')
if [ "$seq" = "DISP taskA taskC taskA taskB " ]; then
    pass "timer wakeup order"
else
    fail "timer wakeup order (got: $seq)"
fi

# Execution order across the whole run.
seq=$(grep -o 'Executing [A-Za-z]*' "$LOG" | awk '{print $2}' | tr '\n' ' ')
if [ "$seq" = "DISP taskB taskA DISP taskC taskA taskB taskC taskA taskB " ]; then
    pass "execution order"
else
    fail "execution order (got: $seq)"
fi

echo "== tick-bound run (MAX_TICKS=3: incomplete path)"
./busyScheduler_test_bound >"$TMPDIR_TEST/bound.log" 2>&1
code=$?
if [ "$code" -eq 1 ]; then
    pass "bound run exit code 1"
else
    fail "bound run exit code 1 (got $code)"
fi
BLOG="$TMPDIR_TEST/bound.log"
assert_contains "$BLOG" "Scheduler finished at tick 3 (MAX_TICKS reached)" "bound run stops at MAX_TICKS"
assert_contains "$BLOG" "MISSION INCOMPLETE" "bound run reports incomplete"
assert_contains "$BLOG" "task taskB is still WAITING (no wakeup source)" "bound run flags WAITING task"
assert_contains "$BLOG" "still has a pending timer" "bound run flags pending timers"

echo "== formal binary smoke run (real delays, same virtual schedule)"
./busyScheduler >"$TMPDIR_TEST/formal.log" 2>&1
code=$?
if [ "$code" -eq 0 ]; then
    pass "formal exit code 0"
else
    fail "formal exit code 0 (got $code)"
fi
assert_contains "$TMPDIR_TEST/formal.log" "MISSION COMPLETE!" "formal mission complete"
assert_contains "$TMPDIR_TEST/formal.log" "tick 6: waking taskB via request (was WAITING)" "formal WAITING wakeup"
assert_contains "$TMPDIR_TEST/formal.log" "Scheduler finished at tick 11 (quiescent)" "formal schedule matches test schedule"

echo
if [ "$FAILURES" -eq 0 ]; then
    echo "ALL TESTS PASSED"
    exit 0
fi
echo "$FAILURES TEST(S) FAILED"
exit 1
