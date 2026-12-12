# make -C tcg2005 -f test_rules.mk -j4 rules
include Makefile

.PHONY: rules
rules: cards $(HOST)/rules-test
	$(PYTHON) test_rules.py $(HOST)/rules-test

$(HOST)/rules-test: duel.cpp duel.h test_rules.cpp $(OBJS)
	$(CXX) $(FLAGS) -Wall -Wextra -Werror duel.cpp test_rules.cpp $(OBJS) -o $@
