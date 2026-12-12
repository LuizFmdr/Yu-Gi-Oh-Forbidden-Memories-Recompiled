# make -C tcg2005 -f test_rules.mk -j4 rules
include Makefile

.PHONY: rules
rules: cards $(HOST)/rules-test
	$(PYTHON) test_rules.py $(HOST)/rules-test

$(HOST)/rules-test: duel.cpp duel.h test_rules.cpp $(OBJS)
	$(CXX) $(FLAGS) -Wall -Wextra -Werror duel.cpp test_rules.cpp $(OBJS) -o $@

.PHONY: profile
profile: cards $(HOST)/profile-test
	@set -e; dir=$$(mktemp -d "$(BUILD)/profile.XXXXXXXX"); \
	    trap 'rm -rf "$$dir"' EXIT; \
	    $(HOST)/profile-test $(BUILD)/duel.tsv $(BUILD)/retail.tsv "$$dir" $(BUILD)/scripts

$(HOST)/profile-test: duel.cpp duel.h profile.cpp profile.h test_profile.cpp $(OBJS)
	$(CXX) $(FLAGS) -Wall -Wextra -Werror duel.cpp profile.cpp test_profile.cpp $(OBJS) -o $@
