#pragma once
#include <components/openmw-mp/GlobalSync.hpp>
#include "../mwbase/world.hpp"
#include "../mwworld/globalvariablename.hpp"
#include <optional>
#include <components/esm3/loadglob.hpp>
#include <components/openmw-mp/PlayerInventory.hpp>
#include "../mwbase/environment.hpp"
#include "../mwworld/esmstore.hpp"

namespace mwmp
{
    inline std::optional<SharedGlobals> captureGlobals(const MWBase::World& world)
    {
        SharedGlobals values;
        const auto& records = MWBase::Environment::get().getESMStore()->get<ESM::Global>();
        for (const auto& record : records)
        {
            if (!record.mId.is<ESM::StringRefId>() || !records.searchStatic(record.mId) || records.isDynamic(record.mId)) continue;
            const auto id = canonicalInventoryId(record.mId.getRefIdString());
            if (!sharedGlobalName(id)) continue;
            const MWWorld::GlobalVariableName name(id);
            const char type = world.getGlobalVariableType(name);
            if (type == ' ') continue;
            if (type != 's' && type != 'l' && type != 'f') return std::nullopt;
            const SharedGlobalValue value{type, type == 'f' ? static_cast<double>(world.getGlobalFloat(name))
                : static_cast<double>(world.getGlobalInt(name))};
            if (!validSharedGlobal(id, value) || values.size() >= maxSharedGlobals
                || !values.emplace(id, value).second) return std::nullopt;
        }
        return values;
    }
    inline bool applyGlobals(MWBase::World& world, const SharedGlobals& values)
    {
        if (!validSharedGlobals(values)) return false;
        const auto local = captureGlobals(world);
        if (!local || !sameGlobalSchema(*local, values)) return false;
        for (const auto& [id, value] : values)
        {
            if (local->at(id) == value) continue;
            const MWWorld::GlobalVariableName name(id);
            if (value.type == 'f') world.setGlobalFloat(name, static_cast<float>(value.value));
            else world.setGlobalInt(name, static_cast<int>(value.value));
        }
        return true;
    }
}
