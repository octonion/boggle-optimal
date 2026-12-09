CXX ?= g++
CXXFLAGS ?= -std=c++20 -O3 -march=native
CORE = inventory group columns_original columns family_columns
EXPERIMENTS = cuts34 family_cells family_columns_profiled pivots orientation four four_panel objective stage verify_odd check

all: $(CORE)
experiments: $(EXPERIMENTS)

%: src/%.cpp
	$(CXX) $(CXXFLAGS) $< -o $@

clean:
	$(RM) $(CORE) $(EXPERIMENTS)

.PHONY: all experiments clean
