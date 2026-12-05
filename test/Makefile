CXXFLAGS=-std=c++17 -O1 -g -Wall -fsanitize=address,undefined -I../lib/checkers -I../lib/mesh -I../lib/session
test: test_main.cpp ../lib/checkers/checkers.cpp ../lib/mesh/mesh.cpp ../lib/session/session.cpp
	g++ $(CXXFLAGS) $^ -o test_bin && ./test_bin
