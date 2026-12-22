CC ?= cc
CFLAGS = -std=c11 -Wall -Wextra -Werror -O2 -Iuser

.PHONY: all test test-vcan test-practice clean

all: translate

translate: user/translate.c user/show.c user/show.h user/save.c user/save.h
	$(CC) $(CFLAGS) user/translate.c user/show.c user/save.c -o $@

check-decoder: checks/decoder.c user/show.c user/show.h
	$(CC) $(CFLAGS) checks/decoder.c user/show.c -o $@

check-pack: checks/pack.c user/save.c user/save.h
	$(CC) $(CFLAGS) checks/pack.c user/save.c -o $@

check-file: checks/file.c user/save.c user/save.h
	$(CC) $(CFLAGS) checks/file.c user/save.c -o $@

check-export: checks/export.c user/save.c user/save.h
	$(CC) $(CFLAGS) checks/export.c user/save.c -o $@

test: translate check-decoder check-pack check-file check-export
	bash checks/test.sh
	./check-pack
	./check-file
	./check-export

# These integration tests use vcan0 only, never a vehicle interface.
test-vcan: test
	bash checks/vcan.sh
	bash checks/vcan-export.sh

# Compare an export with the supplied 128-record practice dataset.
test-practice: translate
	@test -n "$(PRACTICE)" || (echo "Usage: make test-practice PRACTICE=/path/to/practice.bin"; exit 1)
	python3 checks/practice_compare.py "$(PRACTICE)"

clean:
	rm -f translate check-decoder check-pack check-file check-export checks/existing.bin checks/export-test-*.bin
