CFLAGS := -std=c11 -Wall -Wextra -Werror
CXXFLAGS := -std=c++17 -Wall -Wextra -Werror
REPLAY := ../lib/replay/src

.PHONY: test format-test parser-test translator-test
test: format-test parser-test translator-test

check-format: checks/format.cpp $(REPLAY)/replay.cpp $(REPLAY)/replay.hpp
	$(CXX) $(CXXFLAGS) -I$(REPLAY) $(REPLAY)/replay.cpp checks/format.cpp -o $@

format-test: check-format
	./check-format < firmware/clip.bin > checks/actual.txt
	cmp checks/expected.txt checks/actual.txt

check-parser: checks/parser.c module/wire.c module/wire.h
	$(CC) $(CFLAGS) -Imodule module/wire.c checks/parser.c -o $@

parser-test: check-parser
	./check-parser

translator-test:
	$(MAKE) -C translator test
