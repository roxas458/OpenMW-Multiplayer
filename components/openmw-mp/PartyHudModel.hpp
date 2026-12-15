#pragma once
#include <components/openmw-mp/PlayerCell.hpp>
#include <components/openmw-mp/PlayerStatistics.hpp>
#include <array>
#include <components/openmw-mp/PlayerSnapshot.hpp>
#include <components/openmw-mp/PartyWaypoints.hpp>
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
    // Normalized top-left screen coordinates, rejecting offscreen and behind-camera points.
    inline std::optional<std::array<float, 2>> partyScreenPoint(double x, double y, double z, double w)
    {
        if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z) || !std::isfinite(w)
            || w <= 0.0001 || std::abs(x) > w || std::abs(y) > w || std::abs(z) > w) return {};
        return std::array<float, 2>{static_cast<float>((x / w + 1.) * .5), static_cast<float>((1. - y / w) * .5)};
    }
    inline std::optional<unsigned> partyDirection(const std::array<float, 3>& from, const std::array<float, 3>& to)
    {
        const double x = static_cast<double>(to[0]) - from[0], y = static_cast<double>(to[1]) - from[1];
        if (!std::isfinite(x) || !std::isfinite(y) || std::hypot(x, y) < 1.) return {};
        const double sector = std::atan2(x, y) * 4. / 3.14159265358979323846;
        return static_cast<unsigned>((static_cast<int>(std::round(sector)) + 8) % 8);
    }
    inline bool partyGlobalMapPosition(const PlayerCell& cell, const std::array<float, 3>& p)
    {
        return validCell(cell) && cell.kind == CellKind::Exterior && cell.id == "sys::default"
            && std::isfinite(p[0]) && std::isfinite(p[1]) && std::abs(p[0]) <= 1e8f && std::abs(p[1]) <= 1e8f;
    }
    struct PartyMapContext
    {
        std::uint64_t session = 0, game = 0, party = 0;
        std::uint32_t revision = 0;
        bool operator==(const PartyMapContext&) const = default;
        explicit operator bool() const { return party && revision; }
    };
    inline std::optional<double> waypointDistance(const PlayerCell& cell, const std::array<float, 3>& pos, const PartyWaypoint& point)
    {
        auto other = point.position;
        if (point.planar) other[2] = pos[2];
        return partyDistance(cell, pos, point.cell, other);
    }
    inline std::string waypointLabel(std::uint64_t id, const PartyWaypoint& point)
    {
        return point.name.empty() ? "#" + std::to_string(id) : point.name;
    }
    struct PartyNameplate
    {
        std::string name;
        std::array<float, 2> screen{};
        unsigned health = 0;
        bool hasHealth = false;
    };
    struct PartyHudRow
    {
        std::string label;
        std::array<unsigned, 3> bars{};
        bool hasStats = false;
        PlayerCell cell;
        std::array<float, 3> position{};
        bool hasPosition = false;
        bool waypoint = false, activeGoal = false;
        WaypointCategory category = WaypointCategory::General;
        bool operator==(const PartyHudRow&) const = default;
    };
    struct PartyHudOptions
    {
        bool panel = true, map = true, distance = true, notices = true;
        bool nameplates = true, direction = true;
        unsigned scale = 100, opacity = 100;
        bool dialogue = true;
        unsigned dialogueScale = 100, dialogueOpacity = 100;
        bool questGoals = true;
        bool operator==(const PartyHudOptions&) const = default;
    };
}
