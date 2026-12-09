CXX ?= g++
CXXFLAGS ?= -std=c++20 -O3 -march=native
PROGRAMS = inventory adjacency universal33 blocks lanes cuts34 striped34 vowel_union verify_dual shifted_search

all: $(PROGRAMS)

universal33: src/universal33.cpp
	$(CXX) $(CXXFLAGS) -fopenmp $< -o $@

%: src/%.cpp
	$(CXX) $(CXXFLAGS) $< -o $@

clean:
	$(RM) $(PROGRAMS)

.PHONY: all clean
