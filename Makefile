CC     = gcc
CFLAGS = -Wall -Wextra -O2
BUILD  = build

.PHONY: all build clean rebuild

all: $(BUILD)/keygen $(BUILD)/santa

build: all

$(BUILD)/keygen: keygen.c NAME_LIST.h hash.h | $(BUILD)
	$(CC) $(CFLAGS) -o $@ $<

$(BUILD)/santa: santa.c NAME_LIST.h hash.h | $(BUILD)
	$(CC) $(CFLAGS) -o $@ $<

$(BUILD):
	mkdir -p $@

clean:
	rm -rf $(BUILD)

rebuild:
	$(MAKE) clean
	$(MAKE) all