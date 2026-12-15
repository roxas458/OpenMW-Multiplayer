#include "luabindings.hpp"

#include <components/lua/asyncpackage.hpp>
#include <components/lua/utilpackage.hpp>

#include "../mwbase/environment.hpp"
#include "../mwbase/world.hpp"
#include "../mwworld/datetimemanager.hpp"

#include "animationbindings.hpp"
#include "camerabindings.hpp"
#include "cellbindings.hpp"
#include "contentbindings.hpp"
#include "corebindings.hpp"
#include "debugbindings.hpp"
#include "inputbindings.hpp"
#include "localscripts.hpp"
#include "markupbindings.hpp"
#include "menuscripts.hpp"
#include "nearbybindings.hpp"
#include "objectbindings.hpp"
#include "postprocessingbindings.hpp"
#include "soundbindings.hpp"
#include "types/types.hpp"
#include "uibindings.hpp"
#include "vfsbindings.hpp"
#include "worldbindings.hpp"
#ifdef MT_CLIENT_INTEGRATION
#include "../mwmp/ScriptSyncBridge.hpp"
#endif

namespace MWLua
{
    std::map<std::string, sol::object> initCommonPackages(const Context& context)
    {
        sol::state_view lua = context.mLua->unsafeState();
        MWWorld::DateTimeManager* tm = MWBase::Environment::get().getWorld()->getTimeManager();
        return {
            { "openmw.async",
                LuaUtil::getAsyncPackageInitializer(
                    lua, [tm] { return tm->getSimulationTime(); }, [tm] { return tm->getGameTime(); }) },
            { "openmw.markup", initMarkupPackage(context) },
            { "openmw.util", LuaUtil::initUtilPackage(lua) },
            { "openmw.vfs", initVFSPackage(context) },
        };
    }

#ifdef MT_CLIENT_INTEGRATION
    static sol::table initMultiplayerScriptPackage(const Context& context)
    {
        sol::state_view lua = context.sol();
        sol::table api(lua, sol::create);
        api["isReady"] = [] { return mwmp::scriptSyncBridge.view().ready; };
        api["isWorldAuthority"] = [] { return mwmp::scriptSyncBridge.view().owner; };
        api["getShared"] = [](const std::string& id) -> sol::optional<double> {
            const auto view = mwmp::scriptSyncBridge.view();
            const auto found = view.checkpoint.values.find(id);
            if (!view.ready || found == view.checkpoint.values.end() || !mwmp::modSharedGlobal(id)) return sol::nullopt;
            return found->second.value;
        };
        api["getSharedSnapshot"] = [](sol::this_state state) -> sol::object {
            sol::state_view l(state);
            const auto view = mwmp::scriptSyncBridge.view();
            if (!view.ready) return sol::make_object(l, sol::nil);
            sol::table result(l, sol::create), values(l, sol::create);
            for (const auto& [id, value] : view.checkpoint.values)
                if (mwmp::modSharedGlobal(id)) values[id] = value.value;
            result["revision"] = std::to_string(view.checkpoint.revision);
            result["authority"] = view.owner;
            result["values"] = values;
            return sol::make_object(l, result);
        };
        api["getSharedRevision"] = []() -> sol::optional<std::string> {
            const auto view = mwmp::scriptSyncBridge.view();
            if (!view.ready) return sol::nullopt;
            return std::to_string(view.checkpoint.revision);
        };
        api["compareAndSetAtRevision"] = [](const std::string& id, double expected, double desired,
                                             const std::string& revision) {
            return mwmp::scriptSyncBridge.request(id, expected, desired, std::string_view(revision));
        };
        api["compareAndSet"] = [](const std::string& id, double expected, double desired) {
            return mwmp::scriptSyncBridge.request(id, expected, desired);
        };
        return LuaUtil::makeReadOnly(api);
    }
#endif

    std::map<std::string, sol::object> initGlobalPackages(const Context& context)
    {
        initObjectBindingsForGlobalScripts(context);
        initCellBindingsForGlobalScripts(context);
        return {
            { "openmw.core", initCorePackage(context) },
            { "openmw.types", initTypesPackage(context) },
            { "openmw.world", initWorldPackage(context) },
#ifdef MT_CLIENT_INTEGRATION
            { "openmw.multiplayer", initMultiplayerScriptPackage(context) },
#endif
        };
    }

    std::map<std::string, sol::object> initLocalPackages(const Context& context)
    {
        initObjectBindingsForLocalScripts(context);
        initCellBindingsForLocalScripts(context);
        LocalScripts::initializeSelfPackage(context);
        return {
            { "openmw.animation", initAnimationPackage(context) },
            { "openmw.core", initCorePackage(context) },
            { "openmw.types", initTypesPackage(context) },
            { "openmw.nearby", initNearbyPackage(context) },
        };
    }

    std::map<std::string, sol::object> initPlayerPackages(const Context& context)
    {
        return {
            { "openmw.ambient", initAmbientPackage(context) },
            { "openmw.camera", initCameraPackage(context.sol()) },
            { "openmw.debug", initDebugPackage(context) },
            { "openmw.input", initInputPackage(context) },
            { "openmw.postprocessing", initPostprocessingPackage(context) },
            { "openmw.ui", initUserInterfacePackage(context) },
        };
    }

    std::map<std::string, sol::object> initMenuPackages(const Context& context)
    {
        return {
            { "openmw.core", initCorePackage(context) },
            { "openmw.ambient", initAmbientPackage(context) },
            { "openmw.ui", initUserInterfacePackage(context) },
            { "openmw.menu", initMenuPackage(context) },
            { "openmw.input", initInputPackage(context) },
        };
    }

    std::map<std::string, sol::object> initLoadPackages(const Context& context)
    {
        return {
            { "openmw.core", initCorePackage(context) },
            { "openmw.content", initContentPackage(context) },
        };
    }
}
