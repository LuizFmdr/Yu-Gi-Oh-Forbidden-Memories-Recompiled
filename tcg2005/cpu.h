#pragma once

#include "controller.h"

namespace tcg2005 {
// Pass only the current actor's snapshot. The policy has no engine or deck access.
ChoiceId chooseCpu(const BoardView& view);
}  // namespace tcg2005
