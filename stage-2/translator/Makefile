CC ?= cc
S1 := ../../stage-1/translator
CFLAGS = -std=c11 -Wall -Wextra -Werror -O2 -Iuser -I$(S1)/user
PRACTICE ?= ../firmware/practice.bin

.PHONY: all test test-vcan test-practice clean

all: translate

# Moataz's display code and decoder checks are used in place, not copied.
translate: user/translate.c user/save.c user/save.h $(S1)/user/show.c $(S1)/user/show.h
	$(CC) $(CFLAGS) user/translate.c user/save.c $(S1)/user/show.c -o $@

check-decoder: $(S1)/checks/decoder.c $(S1)/user/show.c $(S1)/user/show.h
	$(CC) $(CFLAGS) $(S1)/checks/decoder.c $(S1)/user/show.c -o $@

check-pack: checks/pack.c user/save.c user/save.h
	$(CC) $(CFLAGS) checks/pack.c user/save.c -o $@

check-file: checks/file.c user/save.c user/save.h
	$(CC) $(CFLAGS) checks/file.c user/save.c -o $@

check-export: checks/export.c user/save.c user/save.h
	$(CC) $(CFLAGS) checks/export.c user/save.c -o $@

test: translate check-decoder check-pack check-file check-export
	bash $(S1)/checks/test.sh
	bash checks/test.sh
	./check-pack
	./check-file
	./check-export

# Optional. These use vcan0 only, never a vehicle interface.
test-vcan: test
	bash checks/vcan-export.sh

test-practice: translate
	python3 checks/practice_compare.py "$(PRACTICE)"

clean:
	rm -f translate check-decoder check-pack check-file check-export checks/existing.bin checks/export-test-*.bin
