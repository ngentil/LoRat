# PC tests of the firmware's protocol and air layer, with the real receiver.   make -C firmware/pc test
R = ../../receiver
CFLAGS = -O2 -g -Wall -Wextra -I$(R) -I../src
twoboards: twoboards.c ../src/proto.c ../src/air.c $(R)/rx.c $(R)/plain.c
	$(CC) $(CFLAGS) -o $@ $^ -lm
test: twoboards
	./twoboards messages 10 5
	./twoboards powercut
	./twoboards attacks
clean:
	rm -f twoboards
