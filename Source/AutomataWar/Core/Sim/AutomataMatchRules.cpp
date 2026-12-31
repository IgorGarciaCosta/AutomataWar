#include "AutomataMatchRules.h"

namespace Automata
{
    namespace
    {
        class FClassicRules final : public IMatchRules
        {
        public:
            bool ShouldStop(const std::array<RobotState, 2>& R, const FAWMatchRuleConfig&) const override
            {
                return R[0].hp <= 0 || R[1].hp <= 0;
            }

            void Evaluate(const std::array<RobotState, 2>& R, const FAWMatchRuleConfig&, MatchResult& Result) const override
            {
                const bool H0 = R[0].hp <= 0, H1 = R[1].hp <= 0;
                const bool A0 = R[0].actionPoints < GetMinimumPositiveActionPointCost();
                const bool A1 = R[1].actionPoints < GetMinimumPositiveActionPointCost();
                Result.bMatchEnded = H0 || H1 || A0 || A1;
                if (H0 || H1)
                {
                    Result.endReason = EAWMatchEndReason::Health;
                    if (H0 != H1)
                        Result.outcome = H0 ? MatchOutcome::Robot1Wins : MatchOutcome::Robot0Wins;
                }
                else if (A0 != A1)
                {
                    Result.endReason = EAWMatchEndReason::ActionPoints;
                    Result.outcome = A0 ? MatchOutcome::Robot1Wins : MatchOutcome::Robot0Wins;
                }
                else
                {
                    if (A0 && A1)
                        Result.endReason = R[0].hp == R[1].hp ? EAWMatchEndReason::ActionPoints : EAWMatchEndReason::Health;
                    if (R[0].hp > R[1].hp)
                        Result.outcome = MatchOutcome::Robot0Wins;
                    else if (R[1].hp > R[0].hp)
                        Result.outcome = MatchOutcome::Robot1Wins;
                }
            }
        };

        class FEvacuationRules final : public IMatchRules
        {
        public:
            int32 StartingAP(int32 Slot, int32 StandardAP) const override
            {
                return Slot == 0 ? StandardAP * 4 / 5 : StandardAP;
            }

            bool PrepareArena(RoundState& State, FAWMatchRuleConfig& Rules, int32 PlayerAP, uint64 Seed) const override
            {
                const int32 Width = State.gridWidth, Height = State.gridHeight;
                if (Width < 3 || Height < 3 || State.grid.size() != size_t(Width * Height))
                    return false;

                // Evacuation has a fixed mission budget: AP pickups cannot refill it.
                for (size_t I = 0; I < State.grid.size(); ++I)
                    if (State.grid[I] == CellType::ActionPointItem)
                    {
                        State.grid[I] = CellType::Empty;
                        State.actionPointItemValues[I] = 0;
                    }

                // Pick a distant reachable cell using a conservative movement + turning budget.
                // The search accounts for cover, walls, and the opposing unit's starting tile.
                const int32 Start = State.robotY[0] * Width + State.robotX[0];
                const int32 Opponent = State.robotY[1] * Width + State.robotX[1];
                const int32 MaxDistance = FMath::Max(1, PlayerAP * 3 / 4 / (MoveActionPointCost + TurnActionPointCost));
                TArray<int32> Queue;
                TArray<int32> Distance;
                Distance.Init(INDEX_NONE, Width * Height);
                Distance[Start] = 0;
                Queue.Add(Start);
                int32 Best = Start;
                for (int32 Cursor = 0; Cursor < Queue.Num(); ++Cursor)
                {
                    const int32 Current = Queue[Cursor];
                    if (Current != Start && Distance[Current] > Distance[Best])
                        Best = Current;
                    if (Distance[Current] >= MaxDistance)
                        continue;
                    const int32 X = Current % Width, Y = Current / Width;
                    for (int32 Dir = 0; Dir < 4; ++Dir)
                    {
                        const int32 NX = X + DirDX[Dir], NY = Y + DirDY[Dir];
                        if (NX < 0 || NX >= Width || NY < 0 || NY >= Height)
                            continue;
                        const int32 Next = NY * Width + NX;
                        if (Next == Opponent || Distance[Next] != INDEX_NONE ||
                            State.grid[Next] == CellType::Wall || State.grid[Next] == CellType::Cover)
                            continue;
                        Distance[Next] = Distance[Current] + 1;
                        Queue.Add(Next);
                    }
                }
                if (Best == Start)
                    return false;
                Rules.ExtractionX = Best % Width;
                Rules.ExtractionY = Best / Width;
                State.grid[Best] = CellType::Empty;
                State.actionPointItemValues[Best] = 0;
                return true;
            }

            bool ReachedObjective(const RobotState& Robot, int32 Slot, const FAWMatchRuleConfig& Rules) const override
            {
                return Slot == 0 && Robot.hp > 0 && Robot.x == Rules.ExtractionX && Robot.y == Rules.ExtractionY;
            }

            bool ShouldStop(const std::array<RobotState, 2>& R, const FAWMatchRuleConfig& Rules) const override
            {
                return R[0].hp <= 0 || ReachedObjective(R[0], 0, Rules);
            }

            void Evaluate(const std::array<RobotState, 2>& R, const FAWMatchRuleConfig& Rules, MatchResult& Result) const override
            {
                // A final affordable move may reach extraction even when AP is zero afterward.
                // Reservation is made when commands are submitted, so depletion is checked only
                // after the remaining paid-for commands have executed.
                if (R[0].hp <= 0)
                {
                    Result.bMatchEnded = true;
                    Result.outcome = MatchOutcome::Robot1Wins;
                    Result.endReason = EAWMatchEndReason::Health;
                }
                else if (ReachedObjective(R[0], 0, Rules))
                {
                    Result.bMatchEnded = true;
                    Result.outcome = MatchOutcome::Robot0Wins;
                    Result.endReason = EAWMatchEndReason::Extraction;
                }
                else if (R[0].actionPoints < GetMinimumPositiveActionPointCost())
                {
                    Result.bMatchEnded = true;
                    Result.outcome = MatchOutcome::Robot1Wins;
                    Result.endReason = EAWMatchEndReason::ActionPoints;
                }
            }
        };
        class FRecoveryRules final : public IMatchRules
        {
        public:
            bool PrepareArena(RoundState& State, FAWMatchRuleConfig& Rules, int32 PlayerAP, uint64 Seed) const override
            {
                const int32 Width = State.gridWidth, Height = State.gridHeight;
                if (Width < 3 || Height < 3 || State.grid.size() != size_t(Width * Height))
                    return false;
                const int32 Start = State.robotY[0] * Width + State.robotX[0];
                const int32 Opponent = State.robotY[1] * Width + State.robotX[1];
                const int32 MinDistance = FMath::Max(4, FMath::Min(Width, Height) / 4);
                const int32 MaxDistance = PlayerAP * 3 / 4 / (MoveActionPointCost + TurnActionPointCost);
                TArray<int32> Queue{Start}, Candidates;
                TArray<int32> Distance;
                Distance.Init(INDEX_NONE, Width * Height);
                Distance[Start] = 0;
                // Restrict the seeded selection to reachable, unoccupied cells with a meaningful journey.
                for (int32 Cursor = 0; Cursor < Queue.Num(); ++Cursor)
                {
                    const int32 Current = Queue[Cursor];
                    const int32 X = Current % Width, Y = Current / Width;
                    if (FMath::Abs(X - State.robotX[0]) + FMath::Abs(Y - State.robotY[0]) >= MinDistance &&
                        State.grid[Current] == CellType::Empty)
                        Candidates.Add(Current);
                    if (Distance[Current] >= MaxDistance)
                        continue;
                    for (int32 Dir = 0; Dir < 4; ++Dir)
                    {
                        const int32 NX = X + DirDX[Dir], NY = Y + DirDY[Dir];
                        if (NX < 0 || NX >= Width || NY < 0 || NY >= Height)
                            continue;
                        const int32 Next = NY * Width + NX;
                        if (Next == Opponent || Distance[Next] != INDEX_NONE ||
                            State.grid[Next] == CellType::Wall || State.grid[Next] == CellType::Cover)
                            continue;
                        Distance[Next] = Distance[Current] + 1;
                        Queue.Add(Next);
                    }
                }
                if (Candidates.IsEmpty())
                    return false;
                FRandomStream Random(static_cast<int32>(Seed ^ (Seed >> 32)));
                const int32 Target = Candidates[Random.RandRange(0, Candidates.Num() - 1)];
                Rules.ExtractionX = Target % Width;
                Rules.ExtractionY = Target / Width;
                return true;
            }

            bool ReachedObjective(const RobotState& Robot, int32 Slot, const FAWMatchRuleConfig& Rules) const override
            {
                return Slot == 0 && Robot.hp > 0 && Robot.x == Rules.ExtractionX && Robot.y == Rules.ExtractionY;
            }

            bool ShouldStop(const std::array<RobotState, 2>& R, const FAWMatchRuleConfig& Rules) const override
            {
                return R[0].hp <= 0 || ReachedObjective(R[0], 0, Rules);
            }

            void Evaluate(const std::array<RobotState, 2>& R, const FAWMatchRuleConfig& Rules, MatchResult& Result) const override
            {
                if (R[0].hp <= 0)
                {
                    Result.bMatchEnded = true;
                    Result.outcome = MatchOutcome::Robot1Wins;
                    Result.endReason = EAWMatchEndReason::Health;
                }
                else if (ReachedObjective(R[0], 0, Rules))
                {
                    Result.bMatchEnded = true;
                    Result.outcome = MatchOutcome::Robot0Wins;
                    Result.endReason = EAWMatchEndReason::Recovery;
                }
                else if (R[0].actionPoints < GetMinimumPositiveActionPointCost())
                {
                    Result.bMatchEnded = true;
                    Result.outcome = MatchOutcome::Robot1Wins;
                    Result.endReason = EAWMatchEndReason::ActionPoints;
                }
            }
        };

        class FEfficiencyRules final : public IMatchRules
        {
        public:
            bool ShouldStop(const std::array<RobotState, 2>& R, const FAWMatchRuleConfig&) const override
            {
                return R[0].hp <= 0 || R[1].hp <= 0;
            }

            void Evaluate(const std::array<RobotState, 2>& R, const FAWMatchRuleConfig&, MatchResult& Result) const override
            {
                // The opponent running out of AP is not a victory in this challenge.
                if (R[0].hp <= 0 || R[1].hp <= 0)
                {
                    Result.bMatchEnded = true;
                    Result.outcome = R[0].hp <= 0 ? MatchOutcome::Robot1Wins : MatchOutcome::Robot0Wins;
                    Result.endReason = EAWMatchEndReason::Health;
                }
                else if (R[0].actionPoints < GetMinimumPositiveActionPointCost())
                {
                    Result.bMatchEnded = true;
                    Result.outcome = MatchOutcome::Robot1Wins;
                    Result.endReason = EAWMatchEndReason::ActionPoints;
                }
            }
        };

        class FSurvivalRules final : public IMatchRules
        {
        public:
            bool ShouldStop(const std::array<RobotState, 2>& R, const FAWMatchRuleConfig&) const override
            {
                return R[0].hp <= 0;
            }

            void Evaluate(const std::array<RobotState, 2>& R, const FAWMatchRuleConfig& Rules, MatchResult& Result) const override
            {
                // Death takes precedence over survival on the final round.
                // AP exhaustion or destroying the opponent does not decide this mission.
                if (R[0].hp <= 0)
                {
                    Result.bMatchEnded = true;
                    Result.outcome = MatchOutcome::Robot1Wins;
                    Result.endReason = EAWMatchEndReason::Health;
                }
                else if (Rules.RemainingRounds <= 1)
                {
                    Result.bMatchEnded = true;
                    Result.outcome = MatchOutcome::Robot0Wins;
                    Result.endReason = EAWMatchEndReason::Survival;
                }
            }

            void AdvanceRound(FAWMatchRuleConfig& Rules) const override
            {
                Rules.RemainingRounds = FMath::Max(0, Rules.RemainingRounds - 1);
            }
        };
    }

    const IMatchRules& GetMatchRules(EAWMatchRuleType Type)
    {
        static const FClassicRules Classic;
        static const FEvacuationRules Evacuation;
        static const FSurvivalRules Survival;
        static const FRecoveryRules Recovery;
        static const FEfficiencyRules Efficiency;
        switch (Type)
        {
        case EAWMatchRuleType::Evacuation: return Evacuation;
        case EAWMatchRuleType::Survival: return Survival;
        case EAWMatchRuleType::Recovery: return Recovery;
        case EAWMatchRuleType::Efficiency: return Efficiency;
        default: return Classic;
        }
    }
}
