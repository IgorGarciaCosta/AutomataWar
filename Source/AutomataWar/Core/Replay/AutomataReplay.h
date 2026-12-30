#pragma once

/**
 * @file AutomataReplay.h
 * @brief Compact binary replay codec for Automata War matches.
 *
 * A replay contains both command lists, their round starter, seed, version, and ruleset hash.
 * No simulation snapshots are stored; the match is re-simulated from the replay.
 * Supports base64 import/export.
 */

#include "AutomataWar/Core/AutomataRules.h"
#include "AutomataWar/Core/AutomataDomainTypes.h"
#include <string>
#include <vector>
#include <cstdint>

namespace Automata
{

    /**
     * @brief Replay payload structure.
     *
     * Binary layout (little-endian):
     *   [0..3]   magic "AWRP"
     *   [4..5]   ReplayVersion (uint16)
     *   [6..13]  RulesetHash (uint64)
     *   [14..21] seed (uint64)
     *   [22..25] player A initial AP (uint32)
     *   [26..29] player B initial AP (uint32)
     *   [30..33] player A initial effects (flags + three duration bytes)
     *   [34..37] player B initial effects (flags + three duration bytes)
     *   [38]     starting robot slot (uint8)
     *   [39..40] initial round-state length (uint16)
     *   [41..N]  initial round-state bytes
     *   [N..N+1] commandsA length (uint16)
     *   [...]     commandsA bytes
     *   [N..N+1] commandsB length (uint16)
     *   [N+2..M] commandsB bytes
     *   [M]      arena theme (v10+; v9 defaults to Industrial)
     *   [M+1..3] match rule type and extraction coordinates (v11+)
     *   [M+4]    remaining survival rounds (v12+)
     *   [...]    CRC-32 of all preceding bytes
     */
    struct ReplayData
    {
        uint16_t version = ReplayVersion;
        uint64_t rulesetHash = RulesetHash;
        uint64_t seed = 0;
        uint8_t arenaTheme = 0; // Presentation metadata.
        FAWMatchRuleConfig rules;
        int32_t initialActionPointsA = InitialActionPoints;
        int32_t initialActionPointsB = InitialActionPoints;
        int32_t startingRobot = 0;
        FAWRobotEffects initialEffectsA;
        FAWRobotEffects initialEffectsB;
        std::vector<uint8_t> initialState;
        TArray<EAWCommand> commandsA;
        TArray<EAWCommand> commandsB;
    };

    /** Error codes from replay decode. */
    enum class ReplayError : uint8_t
    {
        None,
        InvalidMagic,
        VersionMismatch,
        RulesetMismatch,
        Truncated,
        ChecksumFailed,
        InvalidStartingRobot,
        InvalidState,
        InvalidCommands,
        Base64Invalid
    };

    /** Result of a replay decode operation. */
    struct ReplayDecodeResult
    {
        ReplayData data;
        ReplayError error = ReplayError::None;

        /** True if decode succeeded. */
        bool Ok() const { return error == ReplayError::None; }
    };

    /**
     * @brief Encode a replay to compact binary.
     * @param data The replay payload.
     * @return Binary blob.
     */
    std::vector<uint8_t> EncodeReplay(const ReplayData &data);

    /**
     * @brief Decode a replay from binary.
     * @param bytes Raw binary data.
     * @return Decoded replay or error.
     */
    ReplayDecodeResult DecodeReplay(const std::vector<uint8_t> &bytes);

    /**
     * @brief Encode binary replay to base64 string.
     * @param bytes Raw binary.
     * @return Base64-encoded string.
     */
    std::string ReplayToBase64(const std::vector<uint8_t> &bytes);

    /**
     * @brief Decode base64 string to binary replay.
     * @param b64 Base64 string.
     * @param outBytes Output binary vector.
     * @return True on success.
     */
    bool ReplayFromBase64(const std::string &b64, std::vector<uint8_t> &outBytes);

} // namespace Automata
