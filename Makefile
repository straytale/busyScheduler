CC      ?= gcc
CFLAGS  ?= -Wall -Wextra -std=c11 -O2 -I.

TARGET  := busyScheduler
# Every .c file in this directory is a scheduler/task source, so a
# new task file is picked up automatically (see TASK_REGISTRY in
# conf.h).  The test harness is a shell script under tests/.
SRCS    := $(wildcard *.c)
HDRS    := common.h conf.h list.h
OBJS    := $(SRCS:.c=.o)

TEST_BIN       := busyScheduler_test
TEST_BOUND_BIN := busyScheduler_test_bound

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS)

%.o: %.c $(HDRS)
	$(CC) $(CFLAGS) -c $< -o $@

# Test builds: BUSY_TEST_MODE makes delay_ms() a no-op (ticks are
# virtual, so the schedule is identical and runs instantly).
# The "bound" variant uses a tiny MAX_TICKS to exercise the
# tick-bound / MISSION INCOMPLETE path.
$(TEST_BIN): $(SRCS) $(HDRS)
	$(CC) $(CFLAGS) -DBUSY_TEST_MODE -DMAX_TICKS=50 -o $@ $(SRCS)

$(TEST_BOUND_BIN): $(SRCS) $(HDRS)
	$(CC) $(CFLAGS) -DBUSY_TEST_MODE -DMAX_TICKS=3 -o $@ $(SRCS)

test: $(TARGET) $(TEST_BIN) $(TEST_BOUND_BIN)
	sh tests/run_tests.sh

clean:
	rm -f $(OBJS) $(TARGET) $(TEST_BIN) $(TEST_BOUND_BIN)

.PHONY: all test clean
