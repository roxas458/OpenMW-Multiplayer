#pragma once
#include <components/openmw-mp/PlayerCell.hpp>
#include <array>
#include <cmath>
#include <map>
#include <limits>
#include <cstdint>

namespace mwmp
{
    inline constexpr unsigned maxPartyWaypoints = 8;
    struct PartyWaypoint
    {
        PlayerCell cell;
        std::array<float, 3> position{};
        bool operator==(const PartyWaypoint&) const = default;
    };
    inline bool validPartyWaypoint(const PartyWaypoint& point)
    {
        if (!validCell(point.cell) || point.cell.kind == CellKind::Unavailable) return false;
        for (auto v : point.position) if (!std::isfinite(v) || std::abs(v) > 1e8f) return false;
        return true;
    }
    enum class WaypointAction { Create, Move, Remove, Select };
    struct PartyWaypointBook
    {
        std::uint32_t revision = 1;
        std::uint64_t nextId = 0, active = 0;
        std::map<std::uint64_t, PartyWaypoint> points;
        bool operator==(const PartyWaypointBook&) const = default;
        bool valid() const
        {
            if (!revision || points.size() > maxPartyWaypoints || (active && !points.contains(active))) return false;
            for (const auto& [id, point] : points)
                if (!id || id > nextId || !validPartyWaypoint(point)) return false;
            return true;
        }
        bool apply(WaypointAction action, std::uint64_t id, std::uint32_t expected, const PartyWaypoint& position = {})
        {
            if (expected != revision || revision == std::numeric_limits<std::uint32_t>::max()) return false;
            if (action == WaypointAction::Create)
            {
                if (id || points.size() >= maxPartyWaypoints || nextId == std::numeric_limits<std::uint64_t>::max()
                    || !validPartyWaypoint(position)) return false;
                active = ++nextId; points.emplace(active, position);
            }
            else
            {
                const auto it = points.find(id);
                if (it == points.end()) return false;
                if (action == WaypointAction::Move)
                {
                    if (!validPartyWaypoint(position)) return false;
                    it->second = position;
                }
                else if (action == WaypointAction::Remove)
                { points.erase(it); if (active == id) active = 0; }
                else if (action == WaypointAction::Select) active = id;
                else return false;
            }
            ++revision; return true;
        }
    };
    using PersistentPartyWaypoints = std::map<std::uint64_t, PartyWaypointBook>;
}
