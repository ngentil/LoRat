# PC tests of the firmware: the protocol and air layer with the real receiver, the board's console on a simulated board,
# and Ratcomms' own tests of the code copied from it.      make -C firmware/pc test
R = ../../receiver
CFLAGS = -O2 -g -Wall -Wextra -I$(R) -I../src -I../sdr
CXXFLAGS = -O2 -g -Wall -Wextra -std=c++17 -I$(R) -I../src -I../ratcomms
COMMON = ../src/proto.c ../src/air.c ../src/auto.c ../src/chat.c ../src/update.c $(R)/rx.c $(R)/plain.c
all: twoboards console_test test_json test_vectors test_feed test_tables test_keep test_auto test_noise
test_noise: test_noise.cpp ../src/noise.h $(R)/rx.c $(R)/plain.c $(R)/rx.h
	$(CC) $(CFLAGS) -c $(R)/rx.c $(R)/plain.c
	$(CXX) $(CXXFLAGS) -o $@ test_noise.cpp rx.o plain.o -lm
test_auto: test_auto.c ../src/auto.c ../src/auto.h
	$(CC) $(CFLAGS) -o $@ test_auto.c ../src/auto.c -lm
test_keep: test_keep.c ../sdr/keep.h
	$(CC) $(CFLAGS) -o $@ test_keep.c
../src/vectors_gen.h: ../../tests/protocol-vectors.json ../tools/make_vectors_h.py
	python3 ../tools/make_vectors_h.py $< $@
test_vectors: test_vectors.c ../src/selftest.c ../src/json.c $(COMMON) ../src/vectors_gen.h
	$(CC) $(CFLAGS) -o $@ test_vectors.c ../src/selftest.c ../src/json.c $(COMMON) -lm
test_tables: test_tables.c $(COMMON) $(wildcard ../src/*.h $(R)/*.h)
	$(CC) $(CFLAGS) -o $@ test_tables.c $(COMMON) -lm
HEADERS = $(wildcard ../src/*.h $(R)/*.h)
twoboards: twoboards.c $(COMMON) $(HEADERS) ../sdr/keep.h
	$(CC) $(CFLAGS) -o $@ twoboards.c $(COMMON) -lm
console_test: console_test.c fakehw.c ../src/json.c $(COMMON) ../src/lorat.cpp ../ratcomms/router.cpp ../ratcomms/missing.cpp $(wildcard ../src/*.h $(R)/*.h)
	$(CC) $(CFLAGS) -c console_test.c fakehw.c ../src/json.c ../src/delta.c $(COMMON)
	$(CXX) $(CXXFLAGS) -c ../src/lorat.cpp ../ratcomms/router.cpp ../ratcomms/missing.cpp
	$(CXX) -o $@ console_test.o fakehw.o json.o proto.o air.o auto.o chat.o update.o rx.o plain.o lorat.o router.o missing.o delta.o -lm -lz
# feed.c itself, with a simulated clock and receiver (fake/platform.h takes the place of sdr/platform.h)
test_feed: test_feed.c ../src/feed.c ../src/feed.h ../src/air.h ../sdr/stream.h fake/platform.h
	$(CC) -O2 -g -Wall -Wextra -Ifake -I$(R) -I../src -I../sdr -o $@ test_feed.c ../src/feed.c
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
	./test_feed
	./test_keep
	./test_tables
	./test_auto
	./console_test
	./test_noise
	./twoboards messages 10 6
	./twoboards messages 5 50
	TB_SLOW=1 ./twoboards messages 2 30
	TB_SLOW=1 ./twoboards messages 2 50
	TB_SLOW=1 ./twoboards messages 2 3
	./twoboards chat 2 8
	TB_SLOW=1 ./twoboards chat 1 8
	for s in 1 2 3 4 5 6 7 8; do TB_SLOW=1 ./twoboards clocks 0 0 $$s || exit 1; done
	./twoboards clash 6 10
	TB_SLOW=1 ./twoboards clash 6 10
	./twoboards replays
	TB_SLOW=1 ./twoboards replays
	./twoboards breaking 7
	./twoboards breaking 9
	TB_SLOW=1 ./twoboards breaking 1
	./twoboards heldback 7 4
	TB_SLOW=1 ./twoboards heldback 7 1
	TB_SLOW=1 ./twoboards cooling 9200 15 1
	TB_SLOW=1 ./twoboards cooling -9200 15 2
	TB_SLOW=1 TB_WHAT=2 TB_XTAL=28000 TB_THINK=30500 TB_MAX=120 ./twoboards again 3 5
	TB_SLOW=1 TB_WHAT=1 TB_XTAL=31000 TB_MAX=200 ./twoboards again 3 5
	./twoboards wrap
	TB_SLOW=1 ./twoboards wrap
	./twoboards powercut
	./twoboards restarts
	TB_SLOW=1 ./twoboards restarts
	./twoboards clockjump
	TB_SLOW=1 ./twoboards clockjump
	./twoboards checkins
	TB_SLOW=1 ./twoboards checkins
	./twoboards auto 25 60 1
	TB_SLOW=1 ./twoboards auto 20 60 3
	./twoboards drift 1400 10 1
	TB_SLOW=1 TB_WARM=2000 ./twoboards drift 0 10 2
	./twoboards relock 2800 10 1
	TB_SLOW=1 ./twoboards relock 2800 10 2
	TB_SLOW=1 ./twoboards relock 2800 10 4
	./twoboards relock 5000 10 1
	TB_SLOW=1 ./twoboards relock 5000 10 8
	./twoboards settles
	TB_SLOW=1 ./twoboards settles
	./twoboards tone
	TB_LSB=1 ./twoboards alone
	TB_LSB=1 TB_SLOW=1 ./twoboards alone
	TB_LSB=1 TB_DC=14 ./twoboards alone
	TB_LSB=1 TB_DC=14 TB_SLOW=1 ./twoboards alone
	TB_LSB=2 TB_SLOW=1 ./twoboards alone
	TB_LSB=2 TB_SLOW=1 ./twoboards find 18500 15 4
	TB_STEADY=-19680 TB_DEAF=1 TB_MAX=90 TB_LSB=2 TB_SLOW=1 ./twoboards find -18800 10 3
	TB_STEADY=-19680 TB_DEAF=1 TB_MAX=90 TB_LSB=2 ./twoboards find -18800 10 3
	./twoboards find 0 6 1
	./twoboards find 48000 6 2
	./twoboards find -30000 4 3
	TB_SLOW=1 ./twoboards find -20000 3 4
	TB_SLOW=1 ./twoboards find 17400 10 3
	TB_NOSEEK=1 ./twoboards find -30000 6 5
	TB_GAP=-17400 TB_SLOW=1 ./twoboards restarts 1
	TB_LSB=4 TB_SLOW=1 ./twoboards find -17400 10 3
	TB_LSB=4 TB_GAP=-17400 TB_SLOW=1 ./twoboards restarts 1
	TB_LSB=4 TB_GAP=17400 ./twoboards restarts
	TB_LSB=2 TB_DC=10 TB_MAX=14 TB_SLOW=1 ./twoboards firsts 6 12 1
	TB_LSB=2 TB_DC=10 TB_MAX=60 TB_APART=8000 TB_SLOW=1 ./twoboards firsts 6 12 2
	TB_LSB=2 TB_DC=10 ./twoboards firsts 6 12 3
	TB_LSB=2 TB_DC=10 TB_MAX=60 TB_WHAT=0 TB_SLOW=1 ./twoboards again 5 12 1
	TB_LSB=2 TB_DC=10 TB_MAX=60 TB_WHAT=1 TB_SLOW=1 ./twoboards again 5 12 2
	TB_LSB=2 TB_DC=10 TB_MAX=60 TB_WHAT=2 TB_SLOW=1 ./twoboards again 5 12 3
	./twoboards pilot 48000 6 1
	./twoboards handover -36000 6 1
	./twoboards pilot -30000 6 2 fake
	TB_SLOW=1 ./twoboards pilot 24000 3 3
	./twoboards attacks
clean:
	rm -f twoboards console_test test_json test_vectors test_feed test_tables test_keep test_noise t_router t_rules t_timekeep t_missing *.o
