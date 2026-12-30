#include "AWAIPlanner.h"
#include "AutomataWar/Core/Sim/AutomataSimulation.h"
#include <tuple>

namespace
{
    /** Tactical values compared in priority order instead of through opaque weights. */
    struct FPlanScore
    {
        int32 OutcomeRank = 0;
        int32 DamageDealt = 0;
        int32 PickupsCollected = 0;
        int32 ActionPointsCollected = 0;
        int32 bHasLineOfFire = 0;
        int32 DistanceGain = 0;
        int32 bFacesProgress = 0;
        int32 bDefendedWhileThreatened = 0;
        int32 WastedActions = 0;
        int32 RemainingActionPoints = 0;
        int32 CommandCount = 0;
        uint64 TieBreak = 0;

        /** Return the ordered tactical criteria with lower-is-better fields inverted. */
        auto Rank() const
        {
            return std::make_tuple(
                OutcomeRank, DamageDealt, PickupsCollected, ActionPointsCollected,
                bHasLineOfFire, DistanceGain, bFacesProgress, bDefendedWhileThreatened,
                -WastedActions, RemainingActionPoints, -CommandCount, TieBreak);
        }
    };

    /** One AP-affordable command sequence retained by the bounded beam search. */
    struct FPlanCandidate
    {
        TArray<EAWCommand> Commands;
        int32 Cost = 0;
        FPlanScore Score;
    };

    /** Difficulty-owned command vocabulary and bounded-search limits. */
    struct FPlannerSettings
    {
        TArray<EAWCommand> AllowedCommands;
        int32 MaxDepth = 8;
        int32 BeamWidth = 2;
    };

    /** Return the tactical search policy associated with a match difficulty. */
    FPlannerSettings GetPlannerSettings(EAWDifficulty Difficulty)
    {
        switch (Difficulty)
        {
        case EAWDifficulty::Normal:
            return {{EAWCommand::Move, EAWCommand::Fire, EAWCommand::TurnLeft,
                     EAWCommand::TurnRight, EAWCommand::TurnCannonLeft,
                     EAWCommand::TurnCannonRight, EAWCommand::ChargeShield},
                    16,
                    8};
        case EAWDifficulty::Hard:
            return {{EAWCommand::Move, EAWCommand::Fire, EAWCommand::TurnLeft,
                     EAWCommand::TurnRight, EAWCommand::TurnCannonLeft,
                     EAWCommand::TurnCannonRight, EAWCommand::ChargeShield,
                     EAWCommand::Accelerate},
                    32,
                    8};
        case EAWDifficulty::Easy:
        default:
            return {{EAWCommand::Move, EAWCommand::Fire, EAWCommand::TurnLeft,
                     EAWCommand::TurnRight},
                    8,
                    2};
        }
    }

    /** Reject incomplete snapshots rather than silently planning on a regenerated arena. */
    bool IsValidPlanningContext(const Automata::SimConfig &Config)
    {
        return Config.gridWidth > 0 && Config.gridHeight > 0 &&
               Config.initialState.gridWidth == Config.gridWidth &&
               Config.initialState.gridHeight == Config.gridHeight &&
               !Automata::EncodeRoundState(Config.initialState).empty();
    }

    /** Return whether Shooter's cannon reaches Target before canonical blocking geometry. */
    bool HasLineOfFire(const Automata::RoundState &State, int32 Shooter, int32 Target)
    {
        int32 X = State.robotX[Shooter];
        int32 Y = State.robotY[Shooter];
        const int32 Direction = static_cast<int32>(State.robotCannonFacing[Shooter]);
        while (true)
        {
            X += Automata::DirDX[Direction];
            Y += Automata::DirDY[Direction];
            if (X < 0 || X >= State.gridWidth || Y < 0 || Y >= State.gridHeight)
                return false;

            const Automata::CellType Cell = State.grid[static_cast<size_t>(Y * State.gridWidth + X)];
            if (Cell == Automata::CellType::Wall || Cell == Automata::CellType::Cover)
                return false;
            if (X == State.robotX[Target] && Y == State.robotY[Target])
                return true;
        }
    }

    /** Return whether the next unaccelerated move is open and closes enemy distance. */
    bool FacesProgress(const Automata::RoundState &State, int32 RobotIndex)
    {
        const int32 TargetIndex = 1 - RobotIndex;
        const int32 Direction = static_cast<int32>(State.robotFacing[RobotIndex]);
        const int32 X = State.robotX[RobotIndex] + Automata::DirDX[Direction];
        const int32 Y = State.robotY[RobotIndex] + Automata::DirDY[Direction];
        if (X < 0 || X >= State.gridWidth || Y < 0 || Y >= State.gridHeight ||
            (X == State.robotX[TargetIndex] && Y == State.robotY[TargetIndex]))
            return false;

        const Automata::CellType Cell = State.grid[static_cast<size_t>(Y * State.gridWidth + X)];
        if (Cell == Automata::CellType::Wall || Cell == Automata::CellType::Cover)
            return false;

        const int32 CurrentDistance = FMath::Abs(State.robotX[RobotIndex] - State.robotX[TargetIndex]) +
                                      FMath::Abs(State.robotY[RobotIndex] - State.robotY[TargetIndex]);
        const int32 NextDistance = FMath::Abs(X - State.robotX[TargetIndex]) +
                                   FMath::Abs(Y - State.robotY[TargetIndex]);
        return NextDistance < CurrentDistance;
    }

    /** Hash a command sequence so the supplied seed only affects exact tactical ties. */
    uint64 MakeTieBreak(int32 Seed, TConstArrayView<EAWCommand> Commands)
    {
        uint64 Hash = 14695981039346656037ULL;
        const auto Mix = [&Hash](uint8 Value)
        {
            Hash ^= Value;
            Hash *= 1099511628211ULL;
        };
        const uint32 UnsignedSeed = static_cast<uint32>(Seed);
        for (int32 Byte = 0; Byte < 4; ++Byte)
            Mix(static_cast<uint8>(UnsignedSeed >> (Byte * 8)));
        for (EAWCommand Command : Commands)
            Mix(static_cast<uint8>(Command));
        return Hash;
    }

    /** Each mode decides how to rank projected plans; the search and simulation stay shared. */
    class IAIBehaviorStrategy
    {
    public:
        virtual ~IAIBehaviorStrategy() = default;
        virtual bool IsBetter(const FPlanScore& Left, const FPlanScore& Right) const = 0;
    };

    class FClassicAIBehavior final : public IAIBehaviorStrategy
    {
    public:
        bool IsBetter(const FPlanScore& Left, const FPlanScore& Right) const override
        {
            return Left.Rank() > Right.Rank();
        }
    };

    class FSurvivalAIBehavior final : public IAIBehaviorStrategy
    {
        static auto Rank(const FPlanScore& Score)
        {
            // Survival rewards direct pursuit over detours for pickups. A useful attack
            // still comes first, so the opponent won't ignore a good opportunity to close the match.
            return std::make_tuple(
                Score.OutcomeRank, Score.DamageDealt, Score.DistanceGain,
                Score.bHasLineOfFire, Score.bFacesProgress, -Score.WastedActions,
                Score.PickupsCollected, Score.ActionPointsCollected,
                Score.bDefendedWhileThreatened, Score.RemainingActionPoints,
                -Score.CommandCount, Score.TieBreak);
        }

    public:
        bool IsBetter(const FPlanScore& Left, const FPlanScore& Right) const override
        {
            return Rank(Left) > Rank(Right);
        }
    };

    const IAIBehaviorStrategy& GetAIBehaviorStrategy(EAWMatchRuleType RuleType)
    {
        static const FClassicAIBehavior Classic;
        static const FSurvivalAIBehavior Survival;
        switch (RuleType)
        {
        case EAWMatchRuleType::Survival: return Survival;
        default: return Classic;
        }
    }

    /** Rank the projected terminal state while preserving AP for a future paid action. */
    int32 GetOutcomeRank(const Automata::MatchResult &Result,
                         const Automata::RoundState &FinalState)
    {
        const bool bLethal = FinalState.robotHP[0] <= 0;
        if (!bLethal && Result.finalActionPoints[1] < GetMinimumPositiveActionPointCost())
            return 0;
        if (!Result.bMatchEnded)
            return 3;

        switch (Result.outcome)
        {
        case Automata::MatchOutcome::Robot1Wins:
            return 4;
        case Automata::MatchOutcome::Draw:
            return 1;
        default:
            return 0;
        }
    }

    /** Add AI-owned pickup and wasted-action events to a projected plan score. */
    void ScoreEvents(FPlanScore &Score, const std::vector<Automata::SimEvent> &Events)
    {
        for (const Automata::SimEvent &Event : Events)
        {
            if (Event.robot != 1)
                continue;
            switch (Event.type)
            {
            case Automata::EventType::ActionPointsCollected:
                ++Score.PickupsCollected;
                Score.ActionPointsCollected += Event.paramB;
                break;
            case Automata::EventType::ExtraAmmoCollected:
            case Automata::EventType::ShieldCollected:
            case Automata::EventType::AcceleratorCollected:
                ++Score.PickupsCollected;
                break;
            case Automata::EventType::MoveBlockedWall:
            case Automata::EventType::MoveBlockedCover:
            case Automata::EventType::MoveBlockedRobot:
            case Automata::EventType::ShotBlocked:
                ++Score.WastedActions;
                break;
            default:
                break;
            }
        }
    }

    /** Return Manhattan distance between both canonical robot positions. */
    int32 GetRobotDistance(const Automata::RoundState &State)
    {
        return FMath::Abs(State.robotX[1] - State.robotX[0]) +
               FMath::Abs(State.robotY[1] - State.robotY[0]);
    }

    /** Return AI effects at the final projected command step, or initial effects for an empty plan. */
    const FAWRobotEffects &GetFinalEffects(const Automata::Simulation &Simulation,
                                           const Automata::SimConfig &Context)
    {
        return Simulation.GetSnapshots().empty()
                   ? Context.initialEffects[1]
                   : Simulation.GetSnapshots().back().robots[1].effects;
    }

    /** Project and score one candidate without mutating the authoritative round state. */
    void EvaluateCandidate(FPlanCandidate &Candidate, const Automata::SimConfig &Context, int32 Seed)
    {
        Automata::SimConfig Projection = Context;
        Projection.initialActionPoints[1] = FMath::Max(0, Context.initialActionPoints[1] - Candidate.Cost);

        const TArray<EAWCommand> UnknownHumanProgram;
        Automata::Simulation Simulation;
        const Automata::MatchResult Result = Simulation.RunMatch(
            UnknownHumanProgram, Candidate.Commands, Projection);
        const Automata::RoundState &FinalState = Simulation.GetFinalState();

        FPlanScore Score;
        Score.OutcomeRank = GetOutcomeRank(Result, FinalState);
        Score.DamageDealt = FMath::Max(0, Context.initialState.robotHP[0] - FinalState.robotHP[0]);
        ScoreEvents(Score, Simulation.GetEvents());
        Score.bHasLineOfFire = HasLineOfFire(FinalState, 1, 0) ? 1 : 0;
        Score.DistanceGain = GetRobotDistance(Context.initialState) - GetRobotDistance(FinalState);
        Score.bFacesProgress = FacesProgress(FinalState, 1) ? 1 : 0;
        Score.bDefendedWhileThreatened =
            HasLineOfFire(FinalState, 0, 1) && HasActiveShield(GetFinalEffects(Simulation, Context)) ? 1 : 0;
        Score.RemainingActionPoints = Result.finalActionPoints[1];
        Score.CommandCount = Candidate.Commands.Num();
        Score.TieBreak = MakeTieBreak(Seed, Candidate.Commands);
        Candidate.Score = Score;
    }

    /** Execute the bounded beam search and return its highest-ranked affordable plan. */
    FPlanCandidate FindBestPlan(const FPlannerSettings &Settings, int32 Seed,
                                const Automata::SimConfig &Config, const IAIBehaviorStrategy& Behavior)
    {
        const int32 AvailableActionPoints = FMath::Max(0, Config.initialActionPoints[1]);
        const int32 MaxDepth = FMath::Min3(
            Settings.MaxDepth, Automata::MaxCommands,
            AvailableActionPoints / GetMinimumPositiveActionPointCost());

        FPlanCandidate Best;
        EvaluateCandidate(Best, Config, Seed);
        TArray<FPlanCandidate> Beam = {Best};
        for (int32 Depth = 0; Depth < MaxDepth && !Beam.IsEmpty(); ++Depth)
        {
            TArray<FPlanCandidate> Expanded;
            Expanded.Reserve(Beam.Num() * Settings.AllowedCommands.Num());
            for (const FPlanCandidate &Candidate : Beam)
            {
                for (EAWCommand Command : Settings.AllowedCommands)
                {
                    const int32 CommandCost = GetActionPointCost(Command);
                    if (Candidate.Cost + CommandCost > AvailableActionPoints)
                        continue;

                    FPlanCandidate Next = Candidate;
                    Next.Commands.Add(Command);
                    Next.Cost += CommandCost;
                    EvaluateCandidate(Next, Config, Seed);
                    if (Behavior.IsBetter(Next.Score, Best.Score))
                        Best = Next;
                    Expanded.Add(MoveTemp(Next));
                }
            }

            Expanded.Sort([&Behavior](const FPlanCandidate &Left, const FPlanCandidate &Right)
                          { return Behavior.IsBetter(Left.Score, Right.Score); });
            if (Expanded.Num() > Settings.BeamWidth)
                Expanded.SetNum(Settings.BeamWidth);
            Beam = MoveTemp(Expanded);
        }
        return Best;
    }
}

TArray<EAWCommand> AutomataAI::GenerateCommandQueue(
    EAWDifficulty Difficulty, int32 Seed, const Automata::SimConfig &Config)
{
    if (!IsValidPlanningContext(Config) || Config.initialActionPoints[1] <= 0)
        return {EAWCommand::Wait};

    const IAIBehaviorStrategy& Behavior = GetAIBehaviorStrategy(Config.rules.Type);
    FPlanCandidate Best = FindBestPlan(GetPlannerSettings(Difficulty), Seed, Config, Behavior);
    return Best.Commands.IsEmpty() ? TArray<EAWCommand>{EAWCommand::Wait} : MoveTemp(Best.Commands);
}