CFLAGS = -std=c11 -Wall -Wextra -Werror -O2 -Iuser

.PHONY: test test-vcan
translate: user/translate.c user/show.c user/show.h
	$(CC) $(CFLAGS) user/translate.c user/show.c -o $@

check-decoder: checks/decoder.c user/show.c user/show.h
	$(CC) $(CFLAGS) checks/decoder.c user/show.c -o $@

test: translate check-decoder
	bash checks/test.sh

test-vcan: test
	bash checks/vcan.sh
