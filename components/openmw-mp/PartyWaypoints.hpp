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
    enum class WaypointCategory : std::uint8_t { General, Meeting, Travel, Supply };
    // User-authored text only. Reject control characters and malformed UTF-8.
    inline bool validWaypointText(std::string_view text, std::size_t limit)
    {
        if (text.size() > limit) return false;
        for (std::size_t i = 0; i < text.size();)
        {
            const auto c = static_cast<unsigned char>(text[i++]);
            if (c < 0x20 || c == 0x7f) return false;
            if (c < 0x80) continue;
            unsigned n = c >= 0xc2 && c <= 0xdf ? 1 : c >= 0xe0 && c <= 0xef ? 2 : c >= 0xf0 && c <= 0xf4 ? 3 : 0;
            if (!n || i + n > text.size()) return false;
            const auto first = static_cast<unsigned char>(text[i]);
            if ((c == 0xe0 && first < 0xa0) || (c == 0xed && first >= 0xa0)
                || (c == 0xf0 && first < 0x90) || (c == 0xf4 && first >= 0x90)) return false;
            for (unsigned j = 0; j < n; ++j)
                if ((static_cast<unsigned char>(text[i++]) & 0xc0) != 0x80) return false;
        }
        return true;
    }
    struct PartyWaypoint
    {
        PlayerCell cell;
        std::array<float, 3> position{};
        std::string name, description;
        WaypointCategory category = WaypointCategory::General;
        bool planar = false; // map click has no reliable Z coordinate
        bool operator==(const PartyWaypoint&) const = default;
    };
    inline bool validPartyWaypoint(const PartyWaypoint& point)
    {
        if (!validCell(point.cell) || point.cell.kind == CellKind::Unavailable) return false;
        for (auto v : point.position) if (!std::isfinite(v) || std::abs(v) > 1e8f) return false;
        return validWaypointText(point.name, 64) && validWaypointText(point.description, 128)
            && static_cast<unsigned>(point.category) <= 3;
    }
    inline bool waypointInMapScope(const PartyWaypoint& point, const PlayerCell& origin)
    {
        if (!validPartyWaypoint(point) || !validCell(origin) || point.cell.kind != origin.kind || point.cell.id != origin.id) return false;
        if (origin.kind == CellKind::Interior) return point.cell == origin;
        if (origin.kind != CellKind::Exterior) return false;
        const double x = std::floor(point.position[0] / 8192.0), y = std::floor(point.position[1] / 8192.0);
        return x == point.cell.x && y == point.cell.y
            && std::abs(static_cast<std::int64_t>(point.cell.x) - origin.x) <= 2
            && std::abs(static_cast<std::int64_t>(point.cell.y) - origin.y) <= 2;
    }
    enum class WaypointAction { Create, Move, Remove, Select, SetCategory, ToggleMemberCreate };
    struct PartyWaypointBook
    {
        std::uint32_t revision = 1;
        std::uint64_t nextId = 0, active = 0;
        std::map<std::uint64_t, PartyWaypoint> points;
        bool memberCreate = false;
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
            if (action == WaypointAction::ToggleMemberCreate)
            { if (id) return false; memberCreate = !memberCreate; }
            else if (action == WaypointAction::Create)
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
                    it->second.cell = position.cell; it->second.position = position.position; it->second.planar = position.planar;
                }
                else if (action == WaypointAction::SetCategory)
                { it->second.category = static_cast<WaypointCategory>((static_cast<unsigned>(it->second.category) + 1) % 4); }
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
