CC     = gcc
CFLAGS = -Wall -Wextra -O2
BUILD  = build

.PHONY: all build clean rebuild test

all: $(BUILD)/keygen $(BUILD)/santa

build: all

$(BUILD)/keygen: keygen.c NAME_LIST.h crypt.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -o $@ $<

$(BUILD)/santa: santa.c crypt.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -o $@ $<

test: all
	python3 -m unittest discover -s tests -v

clean:
	rm -rf $(BUILD)

rebuild:
	$(MAKE) clean
	$(MAKE) all
