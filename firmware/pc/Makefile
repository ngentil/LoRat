# PC tests of the firmware: the protocol and air layer with the real receiver, the board's console on a pretend board,
# and Ratcomms' own tests of the code copied from it.      make -C firmware/pc test
R = ../../receiver
CFLAGS = -O2 -g -Wall -Wextra -I$(R) -I../src -I../sdr
CXXFLAGS = -O2 -g -Wall -Wextra -std=c++17 -I$(R) -I../src -I../ratcomms
COMMON = ../src/proto.c ../src/air.c $(R)/rx.c $(R)/plain.c
all: twoboards console_test test_json test_vectors
../src/vectors_gen.h: ../../tests/protocol-vectors.json ../tools/make_vectors_h.py
	python3 ../tools/make_vectors_h.py $< $@
test_vectors: test_vectors.c ../src/selftest.c ../src/json.c $(COMMON) ../src/vectors_gen.h
	$(CC) $(CFLAGS) -o $@ test_vectors.c ../src/selftest.c ../src/json.c $(COMMON) -lm
twoboards: twoboards.c $(COMMON)
	$(CC) $(CFLAGS) -o $@ $^ -lm
console_test: console_test.c fakehw.c ../src/json.c $(COMMON) ../src/lorat.cpp ../ratcomms/router.cpp ../ratcomms/missing.cpp
	$(CC) $(CFLAGS) -c console_test.c fakehw.c ../src/json.c $(COMMON)
	$(CXX) $(CXXFLAGS) -c ../src/lorat.cpp ../ratcomms/router.cpp ../ratcomms/missing.cpp
	$(CXX) -o $@ console_test.o fakehw.o json.o proto.o air.o rx.o plain.o lorat.o router.o missing.o -lm
test_json: test_json.c ../src/json.c
	$(CC) $(CFLAGS) -o $@ $^
ratcomms_tests:
	$(CXX) -std=c++17 -Wall -Wextra -fsanitize=address,undefined -I../ratcomms ../ratcomms/test/test_router.cpp ../ratcomms/router.cpp -o t_router && ./t_router
	$(CXX) -std=c++17 -Wall -Wextra -fsanitize=address,undefined -I../ratcomms ../ratcomms/test/test_rules.cpp ../ratcomms/router.cpp -o t_rules && ./t_rules
	$(CXX) -std=c++17 -Wall -Wextra -fsanitize=address,undefined -I../ratcomms ../ratcomms/test/test_timekeep.cpp -o t_timekeep && ./t_timekeep
	$(CXX) -std=c++17 -Wall -Wextra -fsanitize=address,undefined -I../ratcomms ../ratcomms/test/test_missing.cpp ../ratcomms/missing.cpp -o t_missing && ./t_missing
test: all ratcomms_tests
	./test_json
	./test_vectors
	./console_test
	./twoboards messages 10 6
	TB_SLOW=1 ./twoboards messages 2 3
	./twoboards powercut
	./twoboards attacks
clean:
	rm -f twoboards console_test test_json test_vectors t_router t_rules t_timekeep t_missing *.o
