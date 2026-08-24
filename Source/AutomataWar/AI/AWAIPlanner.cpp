#include "AWAIPlanner.h"
#include "AutomataWar/Core/Sim/AutomataSimulation.h"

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
    };

    /** One AP-affordable command sequence retained by the bounded beam search. */
    struct FPlanCandidate
    {
        TArray<EAWCommand> Commands;
        int32 Cost = 0;
        FPlanScore Score;
    };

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

    /** Compare scores lexicographically from match outcome down to deterministic tie-break. */
    bool IsBetter(const FPlanScore &Left, const FPlanScore &Right)
    {
        if (Left.OutcomeRank != Right.OutcomeRank)
            return Left.OutcomeRank > Right.OutcomeRank;
        if (Left.DamageDealt != Right.DamageDealt)
            return Left.DamageDealt > Right.DamageDealt;
        if (Left.PickupsCollected != Right.PickupsCollected)
            return Left.PickupsCollected > Right.PickupsCollected;
        if (Left.ActionPointsCollected != Right.ActionPointsCollected)
            return Left.ActionPointsCollected > Right.ActionPointsCollected;
        if (Left.bHasLineOfFire != Right.bHasLineOfFire)
            return Left.bHasLineOfFire > Right.bHasLineOfFire;
        if (Left.DistanceGain != Right.DistanceGain)
            return Left.DistanceGain > Right.DistanceGain;
        if (Left.bFacesProgress != Right.bFacesProgress)
            return Left.bFacesProgress > Right.bFacesProgress;
        if (Left.bDefendedWhileThreatened != Right.bDefendedWhileThreatened)
            return Left.bDefendedWhileThreatened > Right.bDefendedWhileThreatened;
        if (Left.WastedActions != Right.WastedActions)
            return Left.WastedActions < Right.WastedActions;
        if (Left.RemainingActionPoints != Right.RemainingActionPoints)
            return Left.RemainingActionPoints > Right.RemainingActionPoints;
        if (Left.CommandCount != Right.CommandCount)
            return Left.CommandCount < Right.CommandCount;
        return Left.TieBreak > Right.TieBreak;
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
        const bool bLethal = FinalState.robotHP[0] <= 0;
        const bool bPreservesPaidAction = Result.finalActionPoints[1] >= GetMinimumPositiveActionPointCost();
        if (!bLethal && !bPreservesPaidAction)
        {
            Score.OutcomeRank = 0;
        }
        else if (!Result.bMatchEnded)
        {
            Score.OutcomeRank = 3;
        }
        else if (Result.outcome == Automata::MatchOutcome::Robot1Wins)
        {
            Score.OutcomeRank = 4;
        }
        else if (Result.outcome == Automata::MatchOutcome::Draw)
        {
            Score.OutcomeRank = 1;
        }

        Score.DamageDealt = FMath::Max(0, Context.initialState.robotHP[0] - FinalState.robotHP[0]);
        for (const Automata::SimEvent &Event : Simulation.GetEvents())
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

        const int32 InitialDistance = FMath::Abs(Context.initialState.robotX[1] - Context.initialState.robotX[0]) +
                                      FMath::Abs(Context.initialState.robotY[1] - Context.initialState.robotY[0]);
        const int32 FinalDistance = FMath::Abs(FinalState.robotX[1] - FinalState.robotX[0]) +
                                    FMath::Abs(FinalState.robotY[1] - FinalState.robotY[0]);
        Score.bHasLineOfFire = HasLineOfFire(FinalState, 1, 0) ? 1 : 0;
        Score.DistanceGain = InitialDistance - FinalDistance;
        Score.bFacesProgress = FacesProgress(FinalState, 1) ? 1 : 0;

        FAWRobotEffects FinalEffects = Context.initialEffects[1];
        if (!Simulation.GetSnapshots().empty())
            FinalEffects = Simulation.GetSnapshots().back().robots[1].effects;
        Score.bDefendedWhileThreatened = HasLineOfFire(FinalState, 0, 1) && HasActiveShield(FinalEffects) ? 1 : 0;
        Score.RemainingActionPoints = Result.finalActionPoints[1];
        Score.CommandCount = Candidate.Commands.Num();
        Score.TieBreak = MakeTieBreak(Seed, Candidate.Commands);
        Candidate.Score = Score;
    }
}

TArray<EAWCommand> AutomataAI::GenerateCommandQueue(
    EAWDifficulty Difficulty, int32 Seed, const Automata::SimConfig &Config)
{
    if (!IsValidPlanningContext(Config) || Config.initialActionPoints[1] <= 0)
        return {EAWCommand::Wait};

    TArray<EAWCommand> AllowedCommands = {
        EAWCommand::Move, EAWCommand::Fire, EAWCommand::TurnLeft, EAWCommand::TurnRight};
    int32 MaxDepth = 8;
    int32 BeamWidth = 2;
    if (Difficulty == EAWDifficulty::Normal || Difficulty == EAWDifficulty::Hard)
    {
        AllowedCommands.Append({EAWCommand::TurnCannonLeft, EAWCommand::TurnCannonRight,
                                EAWCommand::ChargeShield});
        MaxDepth = 16;
        BeamWidth = 8;
    }
    if (Difficulty == EAWDifficulty::Hard)
    {
        AllowedCommands.Add(EAWCommand::Accelerate);
        MaxDepth = 32;
        BeamWidth = 8;
    }

    const int32 AvailableActionPoints = FMath::Max(0, Config.initialActionPoints[1]);
    MaxDepth = FMath::Min3(MaxDepth, Automata::MaxCommands,
                           AvailableActionPoints / GetMinimumPositiveActionPointCost());

    FPlanCandidate Best;
    EvaluateCandidate(Best, Config, Seed);
    TArray<FPlanCandidate> Beam = {Best};
    for (int32 Depth = 0; Depth < MaxDepth && !Beam.IsEmpty(); ++Depth)
    {
        TArray<FPlanCandidate> Expanded;
        Expanded.Reserve(Beam.Num() * AllowedCommands.Num());
        for (const FPlanCandidate &Candidate : Beam)
        {
            for (EAWCommand Command : AllowedCommands)
            {
                const int32 Cost = GetActionPointCost(Command);
                if (Candidate.Cost + Cost > AvailableActionPoints ||
                    Candidate.Commands.Num() >= Automata::MaxCommands)
                    continue;

                FPlanCandidate Next = Candidate;
                Next.Commands.Add(Command);
                Next.Cost += Cost;
                EvaluateCandidate(Next, Config, Seed);
                if (IsBetter(Next.Score, Best.Score))
                    Best = Next;
                Expanded.Add(MoveTemp(Next));
            }
        }

        Expanded.Sort([](const FPlanCandidate &Left, const FPlanCandidate &Right)
                      { return IsBetter(Left.Score, Right.Score); });
        if (Expanded.Num() > BeamWidth)
            Expanded.SetNum(BeamWidth);
        Beam = MoveTemp(Expanded);
    }

    return Best.Commands.IsEmpty() ? TArray<EAWCommand>{EAWCommand::Wait} : MoveTemp(Best.Commands);
}