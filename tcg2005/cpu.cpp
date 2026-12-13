#include "cpu.h"
#include <algorithm>
#include <stdexcept>

namespace tcg2005 {
namespace {
int strength(const CardView& card) {
    // Unknown defenders are worth trying. Do not infer their printed stats.
    if (!card.code) return 0;
    return card.position & POS_DEFENSE ? card.defense : card.attack;
}

int monsterCount(const PlayerView& side) {
    return std::count_if(side.monsters.begin(), side.monsters.end(),
                         [](const CardView& card) { return card.position != 0; });
}
}  // namespace

ChoiceId chooseCpu(const BoardView& view) {
    if (view.viewer != view.actor || view.result || view.choices.empty())
        throw std::invalid_argument("CPU needs the acting player's choices");
    const auto& self = view.players.at(view.viewer);
    const auto& opponent = view.players.at(1 - view.viewer);

    // Keep the first option on ties. Only compare cards explicitly offered by Core.
    auto pick = [&](Action action) {
        const Choice* best = nullptr;
        int bestScore = 0;
        for (const auto& choice : view.choices) {
            if (choice.action != action) continue;
            int score = 0;
            if (choice.zone) {
                const auto& card = view.card(*choice.zone);
                if (action == Action::Reposition && (card.position & POS_ATTACK)) continue;
                score = card.attack;
                if (action == Action::Target || action == Action::Tribute || action == Action::Discard)
                    score = -strength(card);
            }
            if (action == Action::Position && choice.position == POS_FACEUP_ATTACK) score = 1;
            if (!best || score > bestScore) {
                best = &choice;
                bestScore = score;
            }
        }
        return best;
    };

    // Wait for an advantage before clearing the field with Torrential Tribute.
    if (auto pass = pick(Action::Pass)) {
        auto activate = pick(Action::Activate);
        if (activate && (view.card(*activate->zone).code != 53582587 ||
                         monsterCount(opponent) > monsterCount(self))) return activate->id;
        return pass->id;
    }
    for (auto action : {Action::Activate, Action::SpecialSummon, Action::SetSpellTrap,
                        Action::Summon, Action::Reposition, Action::Place, Action::Position,
                        Action::Finish, Action::Tribute, Action::Discard, Action::Target,
                        Action::Material, Action::Yes, Action::No, Action::Option})
        if (auto choice = pick(action)) return choice->id;

    if (auto attack = pick(Action::Attack)) {
        int power = view.card(attack->zone.value()).attack;
        if (!monsterCount(opponent) || std::any_of(opponent.monsters.begin(), opponent.monsters.end(),
                [&](const CardView& c) { return c.position && strength(c) <= power; }))
            return attack->id;
    }
    if (auto battle = pick(Action::BattlePhase); battle && monsterCount(self)) return battle->id;
    for (auto action : {Action::EndTurn, Action::MainPhase2, Action::SetMonster, Action::Cancel})
        if (auto choice = pick(action)) return choice->id;
    throw std::runtime_error("No supported CPU action for this decision");
}
}  // namespace tcg2005
