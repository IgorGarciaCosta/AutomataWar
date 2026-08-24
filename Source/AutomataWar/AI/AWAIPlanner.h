#pragma once

/**
 * @file AWAIPlanner.h
 * @brief Stateless deterministic command planning for single-player opponents.
 */

#include "CoreMinimal.h"
#include "AutomataWar/Game/AWMatchTypes.h"

namespace Automata
{
    struct SimConfig;
}

namespace AutomataAI
{
    /**
     * Build a deterministic, non-empty command queue from the canonical match snapshot.
     * @param Difficulty Planning depth and access to advanced commands.
     * @param Seed Stable value used to resolve tactically equivalent plans.
     * @param Config Read-only arena, robot, effect, initiative, and AP state.
     */
    AUTOMATAWAR_API TArray<EAWCommand> GenerateCommandQueue(
        EAWDifficulty Difficulty, int32 Seed, const Automata::SimConfig &Config);
}