CC      ?= gcc
CFLAGS  ?= -Wall -Wextra -std=c11 -O2 -I.

TARGET  := busyScheduler
SRCS    := sche.c disp.c taskA.c taskB.c taskC.c
HDRS    := common.h conf.h list.h
OBJS    := $(SRCS:.c=.o)

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS)

%.o: %.c $(HDRS)
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(TARGET)

.PHONY: all clean
