#pragma once
#include <components/openmw-mp/PlayerCell.hpp>
#include <components/openmw-mp/PlayerStatistics.hpp>
#include <array>
#include <optional>
#include <cmath>
#include <string>
#include <vector>

namespace mwmp
{
    inline bool samePartySpace(const PlayerCell& a, const PlayerCell& b)
    {
        return validCell(a) && validCell(b) && a.kind != CellKind::Unavailable
            && a.kind == b.kind && a.id == b.id;
    }
    inline std::optional<double> partyDistance(const PlayerCell& a, const std::array<float, 3>& pos,
        const PlayerCell& b, const std::array<float, 3>& other)
    {
        if (!samePartySpace(a, b)) return {};
        double squared = 0;
        for (unsigned i = 0; i < 3; ++i)
        {
            if (!std::isfinite(pos[i]) || !std::isfinite(other[i])) return {};
            const double delta = static_cast<double>(pos[i]) - other[i];
            squared += delta * delta;
        }
        const double result = std::sqrt(squared);
        return std::isfinite(result) && result <= 1e9 ? std::optional<double>(result) : std::nullopt;
    }
    inline unsigned partyBar(const DynamicValue& value)
    {
        const double cap = static_cast<double>(value.base) + value.modifier;
        if (!std::isfinite(cap) || !std::isfinite(value.current) || cap <= 0) return 0;
        return static_cast<unsigned>(std::round(std::clamp(static_cast<double>(value.current) / cap, 0., 1.) * 100.));
    }
    struct PartyHudRow
    {
        std::string label;
        std::array<unsigned, 3> bars{};
        bool hasStats = false;
        PlayerCell cell;
        std::array<float, 3> position{};
        bool hasPosition = false;
        bool operator==(const PartyHudRow&) const = default;
    };
    struct PartyHudOptions
    {
        bool panel = true, map = true, distance = true, notices = true;
        bool operator==(const PartyHudOptions&) const = default;
    };
}
