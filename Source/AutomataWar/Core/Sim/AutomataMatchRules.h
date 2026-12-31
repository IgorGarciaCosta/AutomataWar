#pragma once

#include "AutomataSimulation.h"

namespace Automata
{
    /** Match policies operate on canonical simulation state, never on presentation state. */
    class IMatchRules
    {
    public:
        virtual ~IMatchRules() = default;
        virtual bool ShouldStop(const std::array<RobotState, 2>& Robots, const FAWMatchRuleConfig& Rules) const = 0;
        virtual void Evaluate(const std::array<RobotState, 2>& Robots, const FAWMatchRuleConfig& Rules, MatchResult& Result) const = 0;
        /** Advance mission-specific progress only at a completed round boundary. */
        virtual void AdvanceRound(FAWMatchRuleConfig& Rules) const {}
        virtual int32 StartingAP(int32 Slot, int32 StandardAP) const { return StandardAP; }
        virtual bool PrepareArena(RoundState& State, FAWMatchRuleConfig& Rules, int32 PlayerAP, uint64 Seed = 0) const { return true; }
        virtual bool ReachedObjective(const RobotState& Robot, int32 Slot, const FAWMatchRuleConfig& Rules) const { return false; }
    };

    /** The same policy is selected for live execution, planning, and replay reconstruction. */
    const IMatchRules& GetMatchRules(EAWMatchRuleType Type);
}
